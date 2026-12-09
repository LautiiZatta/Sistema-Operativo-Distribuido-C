#include "syscalls.h"
#include "colas.h"
#include "comunicaciones.h"
#include "cores.h"
#include "largo_plazo.h"
#include "servicios.h"

#include <commons/log.h>
#include <stdlib.h>

/** EXEC -> READY de un Job cuyo dueño es el caller. */
static void volver_a_ready(t_pcb* pcb) {
    t_estado anterior = pcb_mover_estado(pcb, READY);
    log_cambio_estado(pcb->jid, anterior, READY);
    pcb_push_ready(pcb);
}

/**
 * El Core informó un JID que no es el que tiene asignado. Con nuestro Core no pasa
 * (siempre devuelve el JID que se le despachó), así que es un bug de protocolo: se
 * loguea y no se toca nada.
 */
static void log_jid_desincronizado(t_core_conectado* core, uint32_t jid, char* mensaje) {
    log_error(logger, "%s del JID %u, que no ejecuta en el Core %s", mensaje, jid, core->id);
}

static t_pcb* bloquear_job_por_syscall(t_core_conectado* core, uint32_t jid,
                                       t_contexto* ctx, const char* nombre_syscall) {
    t_pcb* pcb = core_tomar_job(core, jid);
    if (pcb == NULL) {
        log_jid_desincronizado(core, jid, (char*) nombre_syscall);
        return NULL;
    }
    pcb->cant_syscalls++;
    log_info(logger, "## (%u) - Solicitó syscall: %s", jid, nombre_syscall);
    pcb->contexto = *ctx;

    t_estado anterior = pcb_mover_estado(pcb, BLOCKED);
    log_cambio_estado(pcb->jid, anterior, BLOCKED);

    core_marcar_libre(core);
    return pcb;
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

void handle_sys_alloc(t_core_conectado* core, uint32_t jid, uint32_t tamanio) {
    t_pcb* pcb = core_obtener_job_en_ejecucion(core, jid);
    if (pcb == NULL) {
        core_enviar_error(core);
        log_jid_desincronizado(core, jid, "SYS_ALLOC");
        return;
    }
    pcb->cant_syscalls++;
    log_info(logger, "## (%u) - Solicitó syscall: ALLOC", jid);

    uint32_t direccion_logica = 0;
    if (placa_reservar_memoria(jid, tamanio, &direccion_logica)) {
        pcb_registrar_alloc(pcb, direccion_logica, tamanio);
        core_enviar_alloc_ok(core, direccion_logica);
    } else {
        // Sin espacio suficiente en Offload -> se finaliza el Job y se libera el Core
        t_pcb* job_a_finalizar = core_tomar_job(core, jid);
        core_enviar_error(core);
        if (job_a_finalizar != NULL) {
            finalizar_job(job_a_finalizar, MOTIVO_FIN_SIN_MEMORIA);
        }
        core_marcar_libre(core);
    }
}

void handle_sys_free(t_core_conectado* core, uint32_t jid, uint32_t direccion_logica) {
    t_pcb* pcb = core_obtener_job_en_ejecucion(core, jid);
    if (pcb == NULL) {
        core_enviar_error(core);
        log_jid_desincronizado(core, jid, "SYS_FREE");
        return;
    }
    pcb->cant_syscalls++;
    log_info(logger, "## (%u) - Solicitó syscall: FREE", jid);

    placa_liberar_memoria(jid, direccion_logica);
    pcb_registrar_free(pcb, direccion_logica);
    core_enviar_ok(core);
}

void handle_sys_load_batch(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                           char* nombre_archivo, uint32_t tamanio_total,
                           uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_pcb* pcb = bloquear_job_por_syscall(core, jid, ctx, "LOAD_BATCH");
    if (pcb == NULL) {
        free(nombre_archivo);
        free(rangos);
        return;
    }
    servicios_encolar_loader(pcb, nombre_archivo, tamanio_total, cant_rangos, rangos);
}

void handle_sys_label(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                      uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_pcb* pcb = bloquear_job_por_syscall(core, jid, ctx, "LABEL");
    if (pcb == NULL) {
        free(rangos);
        return;
    }
    servicios_encolar_labeler(pcb, tamanio_total, cant_rangos, rangos);
}

void handle_sys_report(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                       uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_pcb* pcb = bloquear_job_por_syscall(core, jid, ctx, "REPORT");
    if (pcb == NULL) {
        free(rangos);
        return;
    }
    servicios_encolar_logger(pcb, tamanio_total, cant_rangos, rangos);
}

void handle_sys_checkpoint(t_core_conectado* core, t_sys_checkpoint* syscall) {
    const char* nombre_syscall = syscall->tipo == SYS_SAVE_CHECKPOINT ? "SAVE_CHECKPOINT"
                               : syscall->tipo == SYS_LOAD_CHECKPOINT ? "LOAD_CHECKPOINT"
                                                                      : "DELETE_CHECKPOINT";
    t_pcb* pcb = bloquear_job_por_syscall(core, syscall->jid, &syscall->ctx, nombre_syscall);
    if (pcb == NULL) {
        sys_checkpoint_destruir(syscall);
        return;
    }
    servicios_encolar_checkpoint(pcb, syscall);
}

void handle_ctx_update(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                       uint8_t motivo, uint32_t nro_pagina) {
    t_pcb* pcb = core_tomar_job(core, jid);
    if (pcb == NULL) {
        log_jid_desincronizado(core, jid, "CTX_UPDATE");
        return;
    }
    pcb->contexto = *ctx;

    if (motivo == MOTIVO_EXIT) {
        finalizar_job(pcb, MOTIVO_FIN_EXIT);
        core_marcar_libre(core);
        return;
    }

    if (motivo == MOTIVO_PAGE_FAULT) {
        pcb->cant_page_faults++;
        t_estado anterior = pcb_mover_estado(pcb, BLOCKED);
        log_cambio_estado(pcb->jid, anterior, BLOCKED);
        core_marcar_libre(core);
        servicios_encolar_page_fault(pcb, nro_pagina);
        return;
    }

    if (motivo == MOTIVO_QUANTUM) {
        log_info(logger, "## (%u) - Desalojado por fin de quantum", jid);
    } else {
        log_warning(logger, "JID %u devuelto con motivo desconocido %u. Vuelve a READY.", jid, motivo);
    }
    volver_a_ready(pcb);
    core_marcar_libre(core);
}

void handle_desconexion_core(t_core_conectado* core) {
    t_pcb* pcb = core_desconectar(core);  // cierra el fd y libera el Core
    if (pcb != NULL) {
        // Enunciado: ante la desconexión de un Core, solicitar a la Placa el
        // deslockeo de las páginas del Job y devolverlo al estado READY.
        placa_deslockear_paginas(pcb->jid);
        log_info(logger, "## (%u) - Deslockeo de páginas", pcb->jid);
        volver_a_ready(pcb);
    }
}