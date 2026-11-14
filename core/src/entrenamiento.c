#include "entrenamiento.h"
#include "desalojo.h"
#include "inicializar.h"
#include "mmu.h"
#include "registros.h"

#include <stdbool.h>

#define CANT_OPERANDOS 3
#define TAM_OPERANDO ((uint32_t) sizeof(uint32_t))

/** Qué operandos (E1, E2, E3) lee y escribe cada instrucción. */
typedef struct {
    bool lee[CANT_OPERANDOS];
    bool escribe[CANT_OPERANDOS];
    int cant_params;  //!< 4 para FORWARD/BACKWARD (con acumulador), 3 para UPDATE.
} t_uso_operandos;

static t_uso_operandos uso_operandos(t_tipo_instruccion tipo) {
    if (tipo == UPDATE) {
        return (t_uso_operandos) {
            .lee = { true, true, true }, .escribe = { false, true, true }, .cant_params = 3,
        };
    }
    return (t_uso_operandos) {
        .lee = { true, true, false }, .escribe = { false, false, true }, .cant_params = 4,
    };
}

static void liberar_traducciones(t_traduccion* traducciones) {
    for (int i = 0; i < CANT_OPERANDOS; i++) {
        mmu_traduccion_liberar(&traducciones[i]);
    }
}

/** Aplica la operación aritmética sobre E1..E3 (y el acumulador). */
static void calcular(t_tipo_instruccion tipo, t_contexto* ctx, uint32_t* acumulador) {
    switch (tipo) {
    case FORWARD:
        *acumulador = *acumulador + ctx->E1 * ctx->E2;
        ctx->E3 = *acumulador;
        break;
    case BACKWARD:
        *acumulador = *acumulador - ctx->E1 * ctx->E2;
        ctx->E3 = *acumulador;
        break;
    case UPDATE:
        ctx->E2 = (ctx->E2 + ctx->E1) / 2;
        ctx->E3 = ctx->E3 - ctx->E2;
        break;
    default:
        break;
    }
}

t_resultado_ciclo entrenamiento_ejecutar(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx) {
    t_uso_operandos uso = uso_operandos(instruccion->tipo);
    if (instruccion->cant_params < uso.cant_params) {
        log_error(logger, "JID %u - %s con parámetros insuficientes. Se trata como NOOP.",
                  jid, instruccion->nombre);
        return CICLO_CONTINUA;
    }
    uint32_t* acumulador = NULL;
    if (uso.cant_params == 4) {
        acumulador = registro_por_nombre(ctx, instruccion->params[3]);
        if (acumulador == NULL) {
            log_error(logger, "JID %u - Registro acumulador desconocido '%s'. Se trata como NOOP.",
                      jid, instruccion->params[3]);
            return CICLO_CONTINUA;
        }
    }

    // 1) Todas las traducciones antes de modificar memoria o registros.
    t_traduccion traducciones[CANT_OPERANDOS] = { 0 };
    for (int i = 0; i < CANT_OPERANDOS; i++) {
        uint32_t dl = valor_operando(ctx, instruccion->params[i]);
        uint32_t pagina = 0;
        t_resultado_mmu resultado = mmu_traducir(jid, dl, TAM_OPERANDO, &traducciones[i], &pagina);
        if (resultado != MMU_OK) {
            liberar_traducciones(traducciones);
            return desalojo_por_fallo_mmu(resultado, jid, ctx, pagina);
        }
    }

    // 2) Carga de los registros que la instrucción lee.
    uint32_t* operandos[CANT_OPERANDOS] = { &ctx->E1, &ctx->E2, &ctx->E3 };
    t_resultado_mmu resultado = MMU_OK;
    for (int i = 0; i < CANT_OPERANDOS && resultado == MMU_OK; i++) {
        if (uso.lee[i]) {
            resultado = mmu_leer(jid, &traducciones[i], operandos[i]);
        }
    }

    // 3) Ejecución y escritura de los registros modificados.
    if (resultado == MMU_OK) {
        calcular(instruccion->tipo, ctx, acumulador);
        for (int i = 0; i < CANT_OPERANDOS && resultado == MMU_OK; i++) {
            if (uso.escribe[i]) {
                resultado = mmu_escribir(jid, &traducciones[i], operandos[i]);
            }
        }
    }
    liberar_traducciones(traducciones);

    if (resultado != MMU_OK) {
        return desalojo_por_fallo_mmu(resultado, jid, ctx, 0);
    }
    // 4) Fin de la instrucción: se liberan las páginas lockeadas.
    return mmu_deslockear_paginas(jid) ? CICLO_CONTINUA : CICLO_FATAL;
}
