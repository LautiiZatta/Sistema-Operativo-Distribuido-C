#include "syscalls.h"
#include "colas.h"
#include "cores.h"
#include "largo_plazo.h"

#include <commons/log.h>

/** EXEC -> READY de un Job cuyo dueño es el caller. */
static void volver_a_ready(t_pcb* pcb) {
    t_estado anterior = pcb_mover_estado(pcb, READY);
    log_cambio_estado(pcb->jid, anterior, READY);
    pcb_push_ready(pcb);
}

/**
 * El Core informó un JID que no es el que tiene asignado. Con nuestro Core no pasa
 * (siempre devuelve el JID que se le despachó), así que es un bug de protocolo: se
 * loguea y no se toca nada. "Recuperar" sacando el Job asignado y liberando el Core
 * puede despachar dos Jobs al mismo Core si el mensaje era viejo o el Core ya estaba
 * libre; un Core trabado es visible y no corrompe el estado.
 */
static void log_jid_desincronizado(t_core_conectado* core, uint32_t jid, char* mensaje) {
    log_error(logger, "%s del JID %u, que no ejecuta en el Core %s", mensaje, jid, core->id);
}

void handle_sys_init_job(t_core_conectado* core, char* path_script) {
    uint32_t jid_solicitante;
    if (core_contar_syscall(core, &jid_solicitante)) {
        log_info(logger, "## (%u) - Solicitó syscall: INIT_JOB", jid_solicitante);
    } else {
        log_warning(logger, "INIT_JOB del Core %s sin Job en ejecución", core->id);
    }
    crear_job(path_script);
    core_enviar_ok(core);  // INIT_JOB no bloquea: el Core sigue ejecutando
}

void handle_sys_exit(t_core_conectado* core, uint32_t jid, t_contexto* ctx) {
    t_pcb* pcb = core_tomar_job(core, jid);
    if (pcb == NULL) {
        core_enviar_ok(core);  // no dejar al Core esperando
        log_jid_desincronizado(core, jid, "SYS_EXIT");
        return;
    }
    pcb->cant_syscalls++;
    log_info(logger, "## (%u) - Solicitó syscall: EXIT", jid);
    pcb->contexto = *ctx;
    finalizar_job(pcb, MOTIVO_FIN_EXIT);

    // Primero el OK y después libre: el próximo PCB_DISPATCH llega detrás del OK.
    core_enviar_ok(core);
    core_marcar_libre(core);
}

void handle_ctx_update(t_core_conectado* core, uint32_t jid, t_contexto* ctx, uint8_t motivo) {
    t_pcb* pcb = core_tomar_job(core, jid);
    if (pcb == NULL) {
        log_jid_desincronizado(core, jid, "CTX_UPDATE");
        return;
    }
    pcb->contexto = *ctx;
    if (motivo == MOTIVO_EXIT) {
        // Fin del Job informado como devolución de contexto (no es un pedido de
        // syscall, así que no cuenta syscall ni lleva OK: el Core ya quedó libre).
        finalizar_job(pcb, MOTIVO_FIN_EXIT);
    } else {
        if (motivo == MOTIVO_QUANTUM) {
            log_info(logger, "## (%u) - Desalojado por fin de quantum", jid);
        } else {
            log_warning(logger, "JID %u devuelto con motivo %u, no soportado en CC2. Vuelve a READY.", jid, motivo);
        }
        volver_a_ready(pcb);
    }
    core_marcar_libre(core);
}

void handle_desconexion_core(t_core_conectado* core) {
    t_pcb* pcb = core_desconectar(core);  // cierra el fd y libera el Core
    if (pcb != NULL) {
        // Enunciado: el Job que estaba en el Core vuelve a READY (sin páginas en CC2).
        volver_a_ready(pcb);
    }
}
