#include "corto_plazo.h"
#include "colas.h"
#include "estructuras.h"
#include "utils/protocolo.h"

#include <commons/log.h>
#include <commons/string.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

extern t_log* logger;
extern t_planif_config* config;

// Diferencia en milisegundos entre dos timespec
static uint64_t diff_ms(struct timespec inicio, struct timespec fin) {
    return (uint64_t)(fin.tv_sec - inicio.tv_sec) * 1000 +
           (fin.tv_nsec - inicio.tv_nsec) / 1000000;
}

void dispatcher(int fd_core_libre) {
    // Esperar un job en READY
    sem_wait(&sem_ready);

    t_pcb* pcb = pcb_pop_ready();
    if (pcb == NULL) {
        return;
    }

    // Mover a EXEC
    pcb->estado = EXEC;
    clock_gettime(CLOCK_MONOTONIC, &pcb->ts_exec_ingreso);

    log_info(logger, "## (%u) Pasa del estado READY al estado EXEC", pcb->jid);

    pcb_push_exec(pcb);

    // Enviar PCB_DISPATCH al Core
    int r = enviar_pcb_dispatch(fd_core_libre, pcb->jid, &pcb->contexto, pcb->path_script);
    if (r != 0) {
        log_error(logger, "Error enviando PCB_DISPATCH a Core para JID %u", pcb->jid);
        // Si falló el envío, el job vuelve a READY
        pcb_remover_de_exec(pcb->jid);
        pcb->estado = READY;
        clock_gettime(CLOCK_MONOTONIC, &pcb->ts_ready_ingreso);
        pcb_push_ready(pcb);
        return;
    }

    // Si es RR, crear hilo timer
    if (strcmp(config->algoritmo, "RR") == 0) {
        t_timer_args* args = malloc(sizeof(t_timer_args));
        args->jid = pcb->jid;
        args->fd_core = fd_core_libre;
        args->quantum_ms = config->rr_quantum;

        if (pthread_create(&pcb->timer_thread, NULL, timer_quantum, args) != 0) {
            log_error(logger, "No se pudo crear hilo timer para JID %u", pcb->jid);
            free(args);
        } else {
            pcb->timer_activo = true;
        }
    }
}

void* timer_quantum(void* arg) {
    t_timer_args* a = arg;
    usleep(a->quantum_ms * 1000);

    // Verificar si el PCB sigue en EXEC (no hizo EXIT ni fue desalojado por otra causa)
    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = pcb_buscar_en_exec(a->jid);

    if (pcb != NULL && pcb->estado == EXEC && pcb->timer_activo) {
        log_info(logger, "## (%u) - Desalojado por fin de quantum", pcb->jid);

        // Enviar INT_QUANTUM al Core
        enviar_int_quantum(a->fd_core, a->jid);
        // El Core responderá con CTX_UPDATE (motivo QUANTUM) que se maneja en syscalls.c
    }

    pthread_mutex_unlock(&mutex_exec);
    free(a);
    return NULL;
}

void cancelar_timer_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = pcb_buscar_en_exec(jid);
    if (pcb != NULL && pcb->timer_activo) {
        pthread_cancel(pcb->timer_thread);
        pthread_join(pcb->timer_thread, NULL);
        pcb->timer_activo = false;
    }
    pthread_mutex_unlock(&mutex_exec);
}