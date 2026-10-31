#include "desalojo.h"
#include "comunicaciones.h"
#include "inicializar.h"

bool esperar_respuesta_syscall(t_respuesta_syscall* respuesta) {
    sem_wait(&sem_respuesta_syscall);
    if (!core_esta_activo()) {
        return false;
    }
    *respuesta = syscall_obtener_respuesta();
    return true;
}

t_resultado_ciclo desalojo_por_exit(uint32_t jid, t_contexto* ctx) {
    job_liberar();
    syscall_marcar_pendiente();
    if (enviar_sys_exit(fd_planificador, jid, ctx) != 0) {
        log_error(logger, "No se pudo enviar SYS_EXIT del JID %u", jid);
        return CICLO_FATAL;
    }
    t_respuesta_syscall respuesta;
    return esperar_respuesta_syscall(&respuesta) ? CICLO_JOB_SALE : CICLO_FATAL;
}

/** Libera el slot y devuelve el contexto con el motivo dado. */
static t_resultado_ciclo devolver_contexto(uint32_t jid, t_contexto* ctx,
                                           t_motivo_interrupcion motivo, uint32_t pagina) {
    job_liberar();
    int enviado = motivo == MOTIVO_PAGE_FAULT
                  ? enviar_ctx_update_pf(fd_planificador, jid, ctx, pagina)
                  : enviar_ctx_update(fd_planificador, jid, ctx, motivo);
    if (enviado != 0) {
        log_error(logger, "No se pudo devolver el contexto del JID %u", jid);
        return CICLO_FATAL;
    }
    return CICLO_JOB_SALE;
}

t_resultado_ciclo desalojo_por_fallo_mmu(t_resultado_mmu resultado, uint32_t jid,
                                         t_contexto* ctx, uint32_t pagina) {
    switch (resultado) {
    case MMU_PAGE_FAULT:
        log_info(logger, "## JID: %u - Page Fault - Página: %u", jid, pagina);
        // El PF lo atiende otro hilo del Planificador que no deslockea: las páginas
        // que esta instrucción ya había obtenido se liberan acá, antes de devolver.
        if (!mmu_deslockear_paginas(jid)) {
            return CICLO_FATAL;
        }
        return devolver_contexto(jid, ctx, MOTIVO_PAGE_FAULT, pagina);
    case MMU_DIRECCION_INVALIDA:
        log_error(logger, "JID %u - Acceso a una dirección inválida (PC %u). Se finaliza el Job.",
                  jid, ctx->PC);
        if (!mmu_deslockear_paginas(jid)) {
            return CICLO_FATAL;
        }
        return devolver_contexto(jid, ctx, MOTIVO_EXIT, 0);
    case MMU_OK:
    case MMU_ERROR_CONEXION:
    default:
        return CICLO_FATAL;
    }
}
