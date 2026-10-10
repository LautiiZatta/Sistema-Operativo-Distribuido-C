#include "corto_plazo.h"
#include "colas.h"
#include "estructuras.h"
#include "utils/protocolo.h"

#include <commons/log.h>
#include <commons/string.h>
#include <pthread.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <semaphore.h>
#include <stdbool.h>

/** Secuencia global de despachos. Protegida por mutex_exec. */
static uint32_t contador_despachos = 0;

static void dormir_ms(int ms) {
    struct timespec espera = { .tv_sec = ms / 1000, .tv_nsec = (long) (ms % 1000) * 1000000L };
    nanosleep(&espera, NULL);
}

/**
 * Hilo timer (detached). Duerme el quantum y manda INT_QUANTUM sólo si el Job
 * sigue en EXEC con el MISMO número de despacho; si no, es un timer viejo y no
 * hace nada (P6). Nadie lo joinea (P3) y libera sus propios argumentos.
 * Orden de locks: mutex_exec -> core->mutex_envio (se suelta exec antes del send).
 */
static void* timer_quantum(void* arg) {
    t_timer_args* a = arg;
    dormir_ms(a->quantum_ms);

    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = pcb_buscar_en_exec_sin_lock(a->jid);
    t_core_conectado* core = NULL;
    if (pcb != NULL && pcb->nro_despacho == a->nro_despacho && pcb->core != NULL) {
        core = pcb->core;
        pthread_mutex_lock(&core->mutex_envio);
    }
    pthread_mutex_unlock(&mutex_exec);

    if (core != NULL) {
        enviar_int_quantum(core->fd, a->jid);
        pthread_mutex_unlock(&core->mutex_envio);
    }
    free(a);
    return NULL;
}

static void lanzar_timer(uint32_t jid, uint32_t nro_despacho) {
    t_timer_args* args = malloc(sizeof(t_timer_args));
    args->jid = jid;
    args->nro_despacho = nro_despacho;
    args->quantum_ms = config->rr_quantum;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, timer_quantum, args) != 0) {
        log_error(logger, "No se pudo crear hilo timer para JID %u", jid);
        free(args);
        return;
    }
    pthread_detach(hilo);
}

int enviar_ok_a_core(t_core_conectado* core) {
    pthread_mutex_lock(&core->mutex_envio);
    int r = enviar_respuesta_ok(core->fd);
    pthread_mutex_unlock(&core->mutex_envio);
    return r;
}

void dispatcher(t_core_conectado* core) {
    sem_wait(&sem_ready);
    t_pcb* pcb = pcb_pop_ready();
    if (pcb == NULL) {
        return;
    }

    pcb_mover_estado(pcb, EXEC);
    log_info(logger, "## (%u) Pasa del estado READY al estado EXEC", pcb->jid);

    uint32_t jid = pcb->jid;
    t_contexto contexto = pcb->contexto;
    char* path_script = string_duplicate(pcb->path_script);

    pthread_mutex_lock(&mutex_exec);
    uint32_t nro_despacho = ++contador_despachos;
    pcb->nro_despacho = nro_despacho;
    pcb->core = core;
    queue_push(cola_exec, pcb);
    pthread_mutex_unlock(&mutex_exec);

    pthread_mutex_lock(&core->mutex_envio);
    int r = enviar_pcb_dispatch(core->fd, jid, &contexto, path_script);
    pthread_mutex_unlock(&core->mutex_envio);
    free(path_script);

    if (r != 0) {
        log_error(logger, "Error enviando PCB_DISPATCH a Core para JID %u", jid);
        return;  // el hilo del Core detecta la desconexión
    }
    if (strcmp(config->algoritmo, "RR") == 0) {
        lanzar_timer(jid, nro_despacho);
    }
}
