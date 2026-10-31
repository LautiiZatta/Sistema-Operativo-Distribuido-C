#include "cores.h"

#include <commons/collections/list.h>
#include <commons/string.h>
#include <utils/sockets.h>

#include <pthread.h>
#include <stdlib.h>

// Todo lo de este archivo (listas, core->job, core->nro_despacho, contador) se
// protege con mutex_cores. Ver el orden global de locks en estructuras.h.
static t_list* cores_conectados = NULL;
static t_list* cores_libres = NULL;
static pthread_mutex_t mutex_cores = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond_core_libre = PTHREAD_COND_INITIALIZER;
static uint32_t contador_despachos = 0;  //!< Global: nunca se repite entre Cores.

void cores_inicializar(void) {
    cores_conectados = list_create();
    cores_libres = list_create();
}

void cores_finalizar(void) {
    list_destroy(cores_libres);
    list_destroy(cores_conectados);
}

/** true si `core` sigue registrado (comparación por puntero). Con mutex_cores tomado. */
static bool esta_conectado(t_core_conectado* core) {
    for (int i = 0; i < list_size(cores_conectados); i++) {
        if (list_get(cores_conectados, i) == core) {
            return true;
        }
    }
    return false;
}

t_core_conectado* core_registrar(int fd, char* id) {
    t_core_conectado* core = malloc(sizeof(t_core_conectado));
    core->fd = fd;
    core->id = string_duplicate(id);
    pthread_mutex_init(&core->mutex_envio, NULL);
    core->job = NULL;
    core->nro_despacho = 0;

    pthread_mutex_lock(&mutex_cores);
    list_add(cores_conectados, core);
    list_add(cores_libres, core);
    pthread_cond_signal(&cond_core_libre);
    pthread_mutex_unlock(&mutex_cores);
    return core;
}

t_pcb* core_desconectar(t_core_conectado* core) {
    pthread_mutex_lock(&mutex_cores);
    list_remove_element(cores_conectados, core);
    list_remove_element(cores_libres, core);
    t_pcb* job = core->job;
    core->job = NULL;
    pthread_mutex_unlock(&mutex_cores);

    // Quien tomó mutex_envio lo hizo con el Core todavía registrado: esperamos
    // que termine. Después nadie más puede encontrarlo, así que es seguro liberar.
    pthread_mutex_lock(&core->mutex_envio);
    pthread_mutex_unlock(&core->mutex_envio);

    cerrar_conexion(core->fd);
    pthread_mutex_destroy(&core->mutex_envio);
    free(core->id);
    free(core);
    return job;
}

t_core_conectado* core_asignar_job(t_pcb* (*sacar_de_ready)(void), t_despacho* despacho) {
    pthread_mutex_lock(&mutex_cores);
    while (list_is_empty(cores_libres)) {
        pthread_cond_wait(&cond_core_libre, &mutex_cores);
    }
    t_core_conectado* core = list_remove(cores_libres, 0);

    t_pcb* pcb = sacar_de_ready();  // anida mutex_ready (orden 1)
    if (pcb == NULL) {              // no debería pasar: el caller consumió sem_ready
        list_add(cores_libres, core);
        pthread_mutex_unlock(&mutex_cores);
        return NULL;
    }
    pcb_mover_estado(pcb, EXEC);
    core->job = pcb;
    core->nro_despacho = ++contador_despachos;

    despacho->jid = pcb->jid;
    despacho->contexto = pcb->contexto;
    despacho->path_script = string_duplicate(pcb->path_script);
    despacho->nro_despacho = core->nro_despacho;
    despacho->prioridad_hrrn = pcb->ultima_prioridad_hrrn;
    despacho->estimacion_rafaga = pcb->estimacion_proxima_rafaga;

    pthread_mutex_lock(&core->mutex_envio);  // traspaso (orden 2)
    pthread_mutex_unlock(&mutex_cores);
    return core;
}

bool core_tomar_envio_si_vigente(t_core_conectado* core, uint32_t nro_despacho) {
    pthread_mutex_lock(&mutex_cores);
    bool vigente = esta_conectado(core) && core->job != NULL && core->nro_despacho == nro_despacho;
    if (vigente) {
        pthread_mutex_lock(&core->mutex_envio);
    }
    pthread_mutex_unlock(&mutex_cores);
    return vigente;
}

t_pcb* core_tomar_job(t_core_conectado* core, uint32_t jid) {
    pthread_mutex_lock(&mutex_cores);
    t_pcb* job = core->job;
    if (job != NULL && job->jid == jid) {
        core->job = NULL;  // un timer viejo ya no lo encuentra vigente
    } else {
        job = NULL;
    }
    pthread_mutex_unlock(&mutex_cores);
    return job;
}

t_pcb* core_obtener_job_en_ejecucion(t_core_conectado* core, uint32_t jid) {
    pthread_mutex_lock(&mutex_cores);
    t_pcb* job = (core->job != NULL && core->job->jid == jid) ? core->job : NULL;
    pthread_mutex_unlock(&mutex_cores);
    return job;
}

bool core_contar_syscall(t_core_conectado* core, uint32_t* jid) {
    pthread_mutex_lock(&mutex_cores);
    bool tiene_job = core->job != NULL;
    if (tiene_job) {
        core->job->cant_syscalls++;
        *jid = core->job->jid;
    }
    pthread_mutex_unlock(&mutex_cores);
    return tiene_job;
}

void core_marcar_libre(t_core_conectado* core) {
    pthread_mutex_lock(&mutex_cores);
    list_add(cores_libres, core);
    pthread_cond_signal(&cond_core_libre);
    pthread_mutex_unlock(&mutex_cores);
}

int core_enviar_ok(t_core_conectado* core) {
    pthread_mutex_lock(&core->mutex_envio);
    int r = enviar_respuesta_ok(core->fd);
    pthread_mutex_unlock(&core->mutex_envio);
    return r;
}

int core_enviar_alloc_ok(t_core_conectado* core, uint32_t direccion_logica) {
    pthread_mutex_lock(&core->mutex_envio);
    int r = enviar_respuesta_alloc(core->fd, direccion_logica);
    pthread_mutex_unlock(&core->mutex_envio);
    return r;
}

int core_enviar_error(t_core_conectado* core) {
    pthread_mutex_lock(&core->mutex_envio);
    int r = enviar_respuesta_error(core->fd);
    pthread_mutex_unlock(&core->mutex_envio);
    return r;
}