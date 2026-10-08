#include "largo_plazo.h"
#include "colas.h"
#include "estructuras.h"

#include <commons/log.h>
#include <semaphore.h>
#include <time.h>

void* hilo_largo_plazo(void* arg) {
    (void)arg;

    while (1) {
        sem_wait(&sem_new);

        t_pcb* pcb = pcb_pop_new();
        if (pcb == NULL) {
            continue;
        }

        // En CC2: grado de multiprogramación infinito (no hay memoria)
        // Pasar directamente a READY
        pcb->estado = READY;
        clock_gettime(CLOCK_MONOTONIC, &pcb->ts_ready_ingreso);

        log_info(logger, "## (%u) Pasa del estado NEW al estado READY", pcb->jid);

        pcb_push_ready(pcb);
    }

    return NULL;
}