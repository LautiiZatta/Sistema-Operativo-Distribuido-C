#include "largo_plazo.h"
#include "colas.h"
#include "comunicaciones.h"

#include <commons/log.h>
#include <semaphore.h>
#include <time.h>

static void terminar_job(t_pcb* pcb, char* motivo, bool registrado_en_placa);

/** Lugares libres en la Placa: arranca en GRADO_MULTIPROGRAMACION. */
static sem_t sem_grado_multiprogramacion;

void largo_plazo_inicializar(void) {
    sem_init(&sem_grado_multiprogramacion, 0, (unsigned int) config->grado_multiprogramacion);
}

void largo_plazo_finalizar(void) {
    sem_destroy(&sem_grado_multiprogramacion);
}

void crear_job(char* path_script) {
    t_pcb* pcb = pcb_crear(proximo_jid(), path_script);
    log_info(logger, "## (%u) Se crea el Job - Estado: NEW", pcb->jid);
    pcb_push_new(pcb);
}

void* hilo_largo_plazo(void* arg) {
    (void) arg;
    while (true) {
        sem_wait(&sem_new);
        sem_wait(&sem_grado_multiprogramacion);  // espera que se libere un lugar

        t_pcb* pcb = pcb_pop_new();
        if (pcb == NULL) {
            sem_post(&sem_grado_multiprogramacion);
            continue;
        }

        // La Placa asocia el archivo al JID antes de que algún Core lo pida. Sin eso
        // ningún Core podría buscar sus instrucciones: el Job no se admite.
        if (!placa_crear_job(pcb->jid, pcb->path_script)) {
            terminar_job(pcb, MOTIVO_FIN_ERROR_CREACION, false);  // la Placa no lo tiene
            continue;
        }

        t_estado anterior = pcb_mover_estado(pcb, READY);
        log_cambio_estado(pcb->jid, anterior, READY);
        pcb_push_ready(pcb);
    }
    return NULL;
}

void finalizar_job(t_pcb* pcb, char* motivo) {
    terminar_job(pcb, motivo, true);
}

static void terminar_job(t_pcb* pcb, char* motivo, bool registrado_en_placa) {
    t_estado anterior = pcb_mover_estado(pcb, EXIT);
    log_cambio_estado(pcb->jid, anterior, EXIT);

    if (registrado_en_placa) {
        placa_finalizar_job(pcb->jid);
    }

    struct timespec ahora;
    clock_gettime(CLOCK_MONOTONIC, &ahora);
    log_info(logger, "## (%u) finalizó su ejecución con motivo de %s. Estadísticas: "
             "Tiempo total de ejecución: %" PRIu64 " ms - Tiempo de espera en READY: %" PRIu64 " ms"
             " - Tiempo para ingresar (NEW): %" PRIu64 " ms - Memoria dinámica máxima: %u bytes"
             " - Syscalls: %u - Page faults: %u - Transiciones READY->EXEC: %u",
             pcb->jid, motivo, diff_ms(pcb->ts_creacion, ahora), pcb->tiempo_acum_ready_ms,
             pcb->tiempo_acum_new_ms, pcb->max_mem_dinamica, pcb->cant_syscalls,
             pcb->cant_page_faults, pcb->cant_transiciones_re);

    pcb_destruir(pcb);
    sem_post(&sem_grado_multiprogramacion);
}
