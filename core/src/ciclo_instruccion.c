#include "ciclo_instruccion.h"
#include "comunicaciones.h"
#include "desalojo.h"
#include "entrenamiento.h"
#include "estado_core.h"
#include "inicializar.h"
#include "instrucciones.h"
#include "syscalls.h"

#include <utils/protocolo.h>

#include <stdlib.h>
#include <stdbool.h>

/** Execute: devuelve el resultado y, por `pc_modificado`, si se omite el PC++. */
static t_resultado_ciclo ejecutar(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx,
                                  bool* pc_modificado) {
    *pc_modificado = false;

    if (instruccion_es_basica(instruccion->tipo)) {
        *pc_modificado = instruccion_ejecutar_basica(instruccion, ctx);
        return CICLO_CONTINUA;
    }
    if (syscall_es_soportada(instruccion->tipo)) {
        return syscall_ejecutar(instruccion, jid, ctx);
    }

    switch (instruccion->tipo) {
    case FORWARD:
    case BACKWARD:
    case UPDATE:
        return entrenamiento_ejecutar(instruccion, jid, ctx);
    case UNKNOWN:
        log_warning(logger, "JID %u - Instrucción desconocida '%s'. Se trata como NOOP.",
                    jid, instruccion->nombre);
        return CICLO_CONTINUA;
    default:
        log_warning(logger, "JID %u - %s todavía no está implementada (Checkpoints, CP4). Se trata como NOOP.",
                    jid, instruccion->nombre);
        return CICLO_CONTINUA;
    }
}

/** Check Interrupt: si hay una interrupción para este JID, devuelve el contexto. */
static t_resultado_ciclo chequear_interrupcion(uint32_t jid, t_contexto* ctx) {
    pthread_mutex_lock(&mutex_interrupcion);
    bool interrumpido = hay_interrupcion && jid_interrupcion == jid;
    pthread_mutex_unlock(&mutex_interrupcion);

    if (!interrumpido) {
        return CICLO_CONTINUA;
    }
    job_liberar();
    if (enviar_ctx_update(fd_planificador, jid, ctx, MOTIVO_QUANTUM) != 0) {
        log_error(logger, "No se pudo devolver el contexto del JID %u", jid);
        return CICLO_FATAL;
    }
    log_debug(logger, "JID %u desalojado por fin de quantum (PC %u)", jid, ctx->PC);
    return CICLO_JOB_SALE;
}

/**
 * Un ciclo completo: Fetch -> Decode -> Execute -> PC++ -> Check Interrupt.
 * Si el Job sale del Core en el Execute (EXIT, syscall bloqueante, Page Fault) no
 * se hace ni PC++ acá ni Check Interrupt: el contexto ya se devolvió una vez y
 * job_liberar() descartó cualquier INT_QUANTUM pendiente.
 */
static t_resultado_ciclo ejecutar_ciclo(uint32_t jid, t_contexto* ctx) {
    // Fetch
    log_info(logger, "## JID: %u - FETCH - Program Counter: %u", jid, ctx->PC);
    char* linea = pedir_instruccion(jid, ctx->PC);
    if (linea == NULL) {
        return CICLO_FATAL;  // la Placa se cayó: ya se logueó en pedir_instruccion
    }
    if (linea[0] == '\0') {
        // PC fuera de rango: termina sólo este Job, el Core sigue atendiendo.
        log_warning(logger, "JID %u - No hay instrucción para el PC %u. Se finaliza el Job.", jid, ctx->PC);
        free(linea);
        return desalojo_por_exit(jid, ctx);
    }

    // Decode
    t_instruccion* instruccion = instruccion_decodificar(linea);
    free(linea);

    // Execute
    char* parametros = instruccion_parametros_a_string(instruccion);
    log_info(logger, "## JID: %u - Ejecutando: %s - %s", jid, instruccion->nombre, parametros);
    free(parametros);

    bool pc_modificado = false;
    t_resultado_ciclo resultado = ejecutar(instruccion, jid, ctx, &pc_modificado);
    instruccion_destruir(instruccion);
    if (resultado != CICLO_CONTINUA) {
        return resultado;
    }
    if (!pc_modificado) {
        ctx->PC++;  // nota 5 del enunciado
    }

    return chequear_interrupcion(jid, ctx);
}

/** Toma el Job del slot (copia de JID y contexto). */
static void tomar_job(uint32_t* jid, t_contexto* ctx) {
    pthread_mutex_lock(&mutex_job);
    *jid = job_actual.jid;
    *ctx = job_actual.contexto;
    pthread_mutex_unlock(&mutex_job);
}

void ciclo_instruccion_ejecutar(void) {
    while (true) {
        sem_wait(&sem_dispatch);
        if (!core_esta_activo()) {
            break;
        }

        uint32_t jid;
        t_contexto ctx;
        tomar_job(&jid, &ctx);

        t_resultado_ciclo resultado = CICLO_CONTINUA;
        while (resultado == CICLO_CONTINUA && core_esta_activo()) {
            resultado = ejecutar_ciclo(jid, &ctx);
        }

        if (resultado == CICLO_FATAL || !core_esta_activo()) {
            core_detener();
            break;
        }
    }
}
