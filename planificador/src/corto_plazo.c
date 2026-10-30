#include "corto_plazo.h"
#include "colas.h"
#include "cores.h"
#include "estructuras.h"

#include <utils/protocolo.h>

#include <commons/log.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/**
 * @struct t_timer_args
 * @brief Argumentos del timer RR. Lo libera el propio hilo (es detached).
 */
typedef struct {
    t_core_conectado* core;  //!< Puede estar liberado: sólo se usa tras validarlo.
    uint32_t jid;
    uint32_t nro_despacho;
} t_timer_args;

static void dormir_ms(int ms) {
    struct timespec espera = { .tv_sec = ms / 1000, .tv_nsec = (long) (ms % 1000) * 1000000L };
    nanosleep(&espera, NULL);
}

/**
 * Timer RR (detached, uno por despacho). Duerme el quantum y manda INT_QUANTUM
 * sólo si ese Core sigue ejecutando el MISMO despacho; si el Job ya salió (EXIT,
 * bloqueo, desalojo o desconexión) es un timer viejo y no hace nada. Nadie lo joinea.
 */
static void* timer_quantum(void* arg) {
    t_timer_args* a = arg;
    dormir_ms(config->rr_quantum);

    if (core_tomar_envio_si_vigente(a->core, a->nro_despacho)) {
        enviar_int_quantum(a->core->fd, a->jid);
        pthread_mutex_unlock(&a->core->mutex_envio);
    }
    free(a);
    return NULL;
}

static void lanzar_timer(t_core_conectado* core, uint32_t jid, uint32_t nro_despacho) {
    t_timer_args* args = malloc(sizeof(t_timer_args));
    args->core = core;
    args->jid = jid;
    args->nro_despacho = nro_despacho;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, timer_quantum, args) != 0) {
        log_error(logger, "No se pudo crear el timer de quantum del JID %u", jid);
        free(args);
        return;
    }
    pthread_detach(hilo);
}

/** Un despacho: Core libre + Job de READY -> EXEC -> PCB_DISPATCH (+ timer si RR). */
static void despachar(void) {
    t_despacho despacho;
    t_core_conectado* core = core_asignar_job(pcb_pop_ready_segun_algoritmo, &despacho);
    if (core == NULL) {
        log_error(logger, "Había un token en READY pero la cola estaba vacía");
        return;
    }

    // Con core->mutex_envio tomado: el log sale antes de que el Core pueda
    // responder, así el orden READY -> EXEC -> ... del log es siempre el real.
    if (strcmp(config->algoritmo, "HRRN") == 0) {
        log_info(logger, "## (%u) - Prioridad HRRN calculada: %.2f - Estimación próxima ráfaga: %.2f",
                 despacho.jid, despacho.prioridad_hrrn, despacho.estimacion_rafaga);
    }
    log_cambio_estado(despacho.jid, READY, EXEC);
    int r = enviar_pcb_dispatch(core->fd, despacho.jid, &despacho.contexto, despacho.path_script);
    pthread_mutex_unlock(&core->mutex_envio);
    free(despacho.path_script);

    if (r != 0) {
        // El hilo de ese Core detecta la desconexión y devuelve el Job a READY.
        log_error(logger, "No se pudo enviar el PCB_DISPATCH del JID %u", despacho.jid);
        return;
    }
    if (strcmp(config->algoritmo, "RR") == 0) {
        lanzar_timer(core, despacho.jid, despacho.nro_despacho);
    }
}

void* hilo_corto_plazo(void* arg) {
    (void) arg;
    while (true) {
        sem_wait(&sem_ready);
        despachar();
    }
    return NULL;
}