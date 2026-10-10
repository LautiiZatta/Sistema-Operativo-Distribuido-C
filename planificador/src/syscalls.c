#include "syscalls.h"
#include "colas.h"
#include "estructuras.h"
#include "corto_plazo.h"
#include "utils/protocolo.h"

#include <commons/log.h>
#include <pthread.h>
#include <stdlib.h>
#include <inttypes.h>

/** Saca el JID de EXEC (bajo mutex_exec) y lo desliga del Core. NULL si no estaba. */
static t_pcb* sacar_de_exec(uint32_t jid) {
    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = pcb_buscar_en_exec_sin_lock(jid);
    if (pcb != NULL) {
        pcb_remover_de_exec_sin_lock(jid);
        pcb->core = NULL;  // un timer viejo ya no lo encuentra (P6)
    }
    pthread_mutex_unlock(&mutex_exec);
    return pcb;
}

static void finalizar_job(t_pcb* pcb) {
    pcb_mover_estado(pcb, EXIT);
    log_info(logger, "## (%u) Pasa del estado EXEC al estado EXIT", pcb->jid);
    log_info(logger, "## (%u) finalizó su ejecución con motivo de EXIT. Estadísticas: Tiempo total: %" PRIu64 " ms",
             pcb->jid, pcb->tiempo_total_exec_ms);
    pcb_destruir(pcb);
}

void handle_sys_init_job(t_core_conectado* core, char* path_script) {
    uint32_t jid = proximo_jid();
    t_pcb* pcb = pcb_crear(jid, path_script);
    log_info(logger, "## (%u) Se crea el Job - Estado: NEW", jid);
    pcb_push_new(pcb);  // ya hace el sem_post (P5)

    // INIT_JOB no bloquea: responder OK al Core para que continúe
    enviar_ok_a_core(core);
    free(path_script);
}

void handle_sys_exit(t_core_conectado* core, uint32_t jid, t_contexto* ctx) {
    t_pcb* pcb = sacar_de_exec(jid);
    if (pcb == NULL) {
        log_warning(logger, "EXIT: JID %u no encontrado en EXEC", jid);
    } else {
        pcb->contexto = *ctx;
        finalizar_job(pcb);
    }

    // Responder OK al Core (ACK igual si no estaba) y despachar siguiente
    enviar_ok_a_core(core);
    dispatcher(core);
}

void handle_ctx_update(t_core_conectado* core, uint32_t jid, t_contexto* ctx, uint8_t motivo) {
    t_pcb* pcb = sacar_de_exec(jid);
    if (pcb == NULL) {
        log_warning(logger, "CTX_UPDATE: JID %u no encontrado en EXEC", jid);
    } else {
        pcb->contexto = *ctx;
        if (motivo == MOTIVO_QUANTUM) {
            log_info(logger, "## (%u) - Desalojado por fin de quantum", jid);
            pcb_mover_estado(pcb, READY);
            log_info(logger, "## (%u) Pasa del estado EXEC al estado READY", jid);
            pcb_push_ready(pcb);
        } else {
            finalizar_job(pcb);
        }
    }
    dispatcher(core);
}
