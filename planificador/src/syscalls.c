#include "syscalls.h"
#include "colas.h"
#include "estructuras.h"
#include "corto_plazo.h"
#include "utils/protocolo.h"

#include <commons/log.h>
#include <commons/string.h>
#include <pthread.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>

extern t_log* logger;

// Diferencia en milisegundos entre dos timespec
static uint64_t diff_ms(struct timespec inicio, struct timespec fin) {
    return (uint64_t)(fin.tv_sec - inicio.tv_sec) * 1000 +
           (fin.tv_nsec - inicio.tv_nsec) / 1000000;
}

void handle_sys_init_job(int fd_core, char* path_script) {
    uint32_t jid = proximo_jid();
    t_pcb* pcb = pcb_crear(jid, path_script);

    log_info(logger, "## (%u) Se crea el Job - Estado: NEW", jid);

    pcb_push_new(pcb);
    sem_post(&sem_new);

    // INIT_JOB no bloquea: responder OK al Core para que continúe
    enviar_respuesta_ok(fd_core);

    free(path_script);
}

void handle_sys_exit(int fd_core, uint32_t jid, t_contexto* ctx) {
    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = pcb_buscar_en_exec(jid);

    if (pcb == NULL) {
        pthread_mutex_unlock(&mutex_exec);
        log_warning(logger, "EXIT: JID %u no encontrado en EXEC", jid);
        enviar_respuesta_ok(fd_core);  // ACK igual para no bloquear Core
        return;
    }

    // Actualizar contexto y métricas
    pcb->contexto = *ctx;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    uint64_t delta = diff_ms(pcb->ts_exec_ingreso, now);
    pcb->tiempo_total_exec_ms += delta;

    // Cancelar timer RR si existe
    if (pcb->timer_activo) {
        pthread_cancel(pcb->timer_thread);
        pthread_join(pcb->timer_thread, NULL);
        pcb->timer_activo = false;
    }

    // Mover a EXIT
    pcb->estado = EXIT;
    log_info(logger, "## (%u) Pasa del estado EXEC al estado EXIT", jid);
    log_info(logger, "## (%u) finalizó su ejecución con motivo de EXIT. Estadísticas: Tiempo total: %lu ms",
             jid, pcb->tiempo_total_exec_ms);

    pcb_remover_de_exec(jid);
    // Opcional: pcb_push_exit(pcb);
    pcb_destruir(pcb);

    pthread_mutex_unlock(&mutex_exec);

    // Responder OK al Core y despachar siguiente
    enviar_respuesta_ok(fd_core);
    dispatcher(fd_core);
}

void handle_ctx_update(int fd_core, uint32_t jid, t_contexto* ctx, uint8_t motivo) {
    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = pcb_buscar_en_exec(jid);

    if (pcb == NULL) {
        pthread_mutex_unlock(&mutex_exec);
        log_warning(logger, "CTX_UPDATE: JID %u no encontrado en EXEC", jid);
        dispatcher(fd_core);
        return;
    }

    // Actualizar contexto y acumular tiempo de ejecución
    pcb->contexto = *ctx;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    uint64_t delta = diff_ms(pcb->ts_exec_ingreso, now);
    pcb->tiempo_total_exec_ms += delta;

    if (motivo == MOTIVO_QUANTUM) {
        // Quantum agotado: volver a READY
        pcb->estado = READY;
        clock_gettime(CLOCK_MONOTONIC, &pcb->ts_ready_ingreso);

        log_info(logger, "## (%u) Pasa del estado EXEC al estado READY", jid);

        // Timer se cancela y se recreará en próximo dispatch
        if (pcb->timer_activo) {
            pcb->timer_activo = false;
        }

        pcb_remover_de_exec(jid);
        pcb_push_ready(pcb);

    } else if (motivo == MOTIVO_EXIT) {
        // EXIT ya se maneja en handle_sys_exit, pero por si llega por CTX_UPDATE
        pcb->estado = EXIT;
        log_info(logger, "## (%u) Pasa del estado EXEC al estado EXIT", jid);
        log_info(logger, "## (%u) finalizó su ejecución con motivo de EXIT. Estadísticas: Tiempo total: %lu ms",
                 jid, pcb->tiempo_total_exec_ms);

        if (pcb->timer_activo) {
            pthread_cancel(pcb->timer_thread);
            pthread_join(pcb->timer_thread, NULL);
            pcb->timer_activo = false;
        }

        pcb_remover_de_exec(jid);
        pcb_destruir(pcb);
    }
    // MOTIVO_PAGE_FAULT se manejará en CC3+

    pthread_mutex_unlock(&mutex_exec);

    // Despachar siguiente job al Core libre
    dispatcher(fd_core);
}