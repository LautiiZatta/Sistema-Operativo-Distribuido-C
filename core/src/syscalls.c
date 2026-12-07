#include "syscalls.h"
#include "comunicaciones.h"
#include "desalojo.h"
#include "estado_core.h"
#include "inicializar.h"
#include "mmu.h"
#include "registros.h"

/** Cantidad mínima de parámetros de cada syscall (enunciado, Core > Syscalls). */
static int params_requeridos(t_tipo_instruccion tipo) {
    switch (tipo) {
    case INIT_JOB:   return 1;  // archivo
    case ALLOC:      return 2;  // registro DL, tamaño
    case FREE:       return 1;  // registro DL
    case LOAD_BATCH: return 3;  // archivo, registro DL, registro tamaño
    case LABEL:
    case REPORT:     return 2;  // registro DL, registro tamaño
    case SAVE_CHECKPOINT:
    case LOAD_CHECKPOINT: return 3;  // nombre, registro DL, registro tamaño
    case DELETE_CHECKPOINT: return 1;  // nombre
    default:         return 0;
    }
}

bool syscall_es_soportada(t_tipo_instruccion tipo) {
    return tipo == INIT_JOB || tipo == ALLOC || tipo == FREE || tipo == LOAD_BATCH
        || tipo == LABEL || tipo == REPORT || tipo == SAVE_CHECKPOINT
        || tipo == LOAD_CHECKPOINT || tipo == DELETE_CHECKPOINT || tipo == EXIT;
}

/**
 * Espera la respuesta de una syscall no bloqueante. Con RESPUESTA_ERROR el
 * Planificador ya sacó al Job (el receptor liberó el slot): no se devuelve contexto.
 */
static t_resultado_ciclo esperar_no_bloqueante(uint32_t jid, const char* nombre,
                                               t_respuesta_syscall* respuesta) {
    if (!esperar_respuesta_syscall(respuesta)) {
        return CICLO_FATAL;
    }
    if (respuesta->cod_op == RESPUESTA_ERROR) {
        log_warning(logger, "JID %u - El Planificador rechazó %s. El Job sale del Core.", jid, nombre);
        return CICLO_JOB_SALE;
    }
    return CICLO_CONTINUA;
}

static t_resultado_ciclo ejecutar_init_job(t_instruccion* instruccion, uint32_t jid) {
    t_respuesta_syscall respuesta;
    syscall_marcar_pendiente();
    if (enviar_sys_init_job(fd_planificador, instruccion->params[0]) != 0) {
        log_error(logger, "No se pudo enviar SYS_INIT_JOB del JID %u", jid);
        return CICLO_FATAL;
    }
    return esperar_no_bloqueante(jid, "INIT_JOB", &respuesta);
}

static t_resultado_ciclo ejecutar_alloc(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx) {
    uint32_t* registro = registro_por_nombre(ctx, instruccion->params[0]);
    if (registro == NULL) {
        log_error(logger, "JID %u - ALLOC sobre un registro desconocido '%s'. Se trata como NOOP.",
                  jid, instruccion->params[0]);
        return CICLO_CONTINUA;
    }
    uint32_t tamanio = valor_operando(ctx, instruccion->params[1]);

    t_respuesta_syscall respuesta;
    syscall_marcar_pendiente();
    if (enviar_sys_alloc(fd_planificador, jid, tamanio) != 0) {
        log_error(logger, "No se pudo enviar SYS_ALLOC del JID %u", jid);
        return CICLO_FATAL;
    }
    t_resultado_ciclo resultado = esperar_no_bloqueante(jid, "ALLOC", &respuesta);
    if (resultado != CICLO_CONTINUA) {
        return resultado;
    }
    if (respuesta.cod_op != RESPUESTA_ALLOC) {
        log_error(logger, "JID %u - Respuesta inesperada a ALLOC: %u", jid, respuesta.cod_op);
        return CICLO_FATAL;
    }
    *registro = respuesta.valor;
    log_debug(logger, "JID %u - ALLOC de %u bytes -> DL %u en %s", jid, tamanio, respuesta.valor,
              instruccion->params[0]);
    return CICLO_CONTINUA;
}

static t_resultado_ciclo ejecutar_free(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx) {
    uint32_t direccion_logica = valor_operando(ctx, instruccion->params[0]);

    t_respuesta_syscall respuesta;
    syscall_marcar_pendiente();
    if (enviar_sys_free(fd_planificador, jid, direccion_logica) != 0) {
        log_error(logger, "No se pudo enviar SYS_FREE del JID %u", jid);
        return CICLO_FATAL;
    }
    return esperar_no_bloqueante(jid, "FREE", &respuesta);
}

/** LOAD_BATCH y los CHECKPOINT traen primero el archivo / nombre, después DL y tamaño. */
static bool lleva_nombre(t_tipo_instruccion tipo) {
    return tipo == LOAD_BATCH || tipo == SAVE_CHECKPOINT || tipo == LOAD_CHECKPOINT;
}

/**
 * LOAD_BATCH / LABEL / REPORT / SAVE_CHECKPOINT / LOAD_CHECKPOINT: traduce [DL, DL + tamaño) (Page Fault -> se
 * devuelve el Job sin PC++), aplica PC++ y manda la syscall con el contexto y
 * las direcciones físicas. No se deslockea: lo hace el Planificador al terminar.
 */
static t_resultado_ciclo ejecutar_bloqueante(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx) {
    int base = lleva_nombre(instruccion->tipo) ? 1 : 0;
    uint32_t direccion_logica = valor_operando(ctx, instruccion->params[base]);
    uint32_t tamanio = valor_operando(ctx, instruccion->params[base + 1]);

    t_traduccion traduccion;
    uint32_t pagina = 0;
    t_resultado_mmu resultado = mmu_traducir(jid, direccion_logica, tamanio, &traduccion, &pagina);
    if (resultado != MMU_OK) {
        return desalojo_por_fallo_mmu(resultado, jid, ctx, pagina);
    }

    ctx->PC++;  // la syscall quedó pedida: al volver sigue con la próxima instrucción
    job_liberar();

    int enviado;
    switch (instruccion->tipo) {
    case LOAD_BATCH:
        enviado = enviar_sys_load_batch(fd_planificador, jid, ctx, instruccion->params[0], tamanio,
                                        traduccion.cant_rangos, traduccion.rangos);
        break;
    case SAVE_CHECKPOINT:
        enviado = enviar_sys_save_checkpoint(fd_planificador, jid, ctx, instruccion->params[0], tamanio,
                                             traduccion.cant_rangos, traduccion.rangos);
        break;
    case LOAD_CHECKPOINT:
        enviado = enviar_sys_load_checkpoint(fd_planificador, jid, ctx, instruccion->params[0], tamanio,
                                             traduccion.cant_rangos, traduccion.rangos);
        break;
    case LABEL:
        enviado = enviar_sys_label(fd_planificador, jid, ctx, tamanio,
                                   traduccion.cant_rangos, traduccion.rangos);
        break;
    default:
        enviado = enviar_sys_report(fd_planificador, jid, ctx, tamanio,
                                    traduccion.cant_rangos, traduccion.rangos);
        break;
    }
    mmu_traduccion_liberar(&traduccion);

    if (enviado != 0) {
        log_error(logger, "No se pudo enviar %s del JID %u", instruccion->nombre, jid);
        return CICLO_FATAL;
    }
    return CICLO_JOB_SALE;
}

/** DELETE_CHECKPOINT: no toca memoria. PC++ y se devuelve el Job con el nombre. */
static t_resultado_ciclo ejecutar_delete_checkpoint(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx) {
    ctx->PC++;
    job_liberar();
    if (enviar_sys_delete_checkpoint(fd_planificador, jid, ctx, instruccion->params[0]) != 0) {
        log_error(logger, "No se pudo enviar DELETE_CHECKPOINT del JID %u", jid);
        return CICLO_FATAL;
    }
    return CICLO_JOB_SALE;
}

t_resultado_ciclo syscall_ejecutar(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx) {
    if (instruccion->cant_params < params_requeridos(instruccion->tipo)) {
        log_error(logger, "JID %u - %s con parámetros insuficientes. Se trata como NOOP.",
                  jid, instruccion->nombre);
        return CICLO_CONTINUA;
    }

    switch (instruccion->tipo) {
    case INIT_JOB:
        return ejecutar_init_job(instruccion, jid);
    case ALLOC:
        return ejecutar_alloc(instruccion, jid, ctx);
    case FREE:
        return ejecutar_free(instruccion, jid, ctx);
    case LOAD_BATCH:
    case LABEL:
    case REPORT:
    case SAVE_CHECKPOINT:
    case LOAD_CHECKPOINT:
        return ejecutar_bloqueante(instruccion, jid, ctx);
    case DELETE_CHECKPOINT:
        return ejecutar_delete_checkpoint(instruccion, jid, ctx);
    case EXIT:
        ctx->PC++;  // la instrucción terminó
        return desalojo_por_exit(jid, ctx);
    default:
        return CICLO_CONTINUA;
    }
}
