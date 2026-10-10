#include "instrucciones.h"
#include "registros.h"
#include "inicializar.h"

#include <commons/string.h>

#include <stdlib.h>
#include <string.h>

static const char* NOMBRES_INSTRUCCION[] = {
    [NOOP] = "NOOP", [SET] = "SET", [SUM] = "SUM", [SUB] = "SUB", [JNZ] = "JNZ",
    [FORWARD] = "FORWARD", [BACKWARD] = "BACKWARD", [UPDATE] = "UPDATE",
    [INIT_JOB] = "INIT_JOB", [ALLOC] = "ALLOC", [FREE] = "FREE",
    [LOAD_BATCH] = "LOAD_BATCH", [LABEL] = "LABEL", [REPORT] = "REPORT",
    [SAVE_CHECKPOINT] = "SAVE_CHECKPOINT", [LOAD_CHECKPOINT] = "LOAD_CHECKPOINT",
    [DELETE_CHECKPOINT] = "DELETE_CHECKPOINT", [EXIT] = "EXIT", [UNKNOWN] = "UNKNOWN",
};

const char* instruccion_tipo_a_string(t_tipo_instruccion tipo) {
    return ((int) tipo >= (int) NOOP && (int) tipo <= (int) UNKNOWN) ? NOMBRES_INSTRUCCION[tipo] : "UNKNOWN";
}

static t_tipo_instruccion tipo_desde_string(const char* nombre) {
    for (int t = NOOP; t < UNKNOWN; t++) {
        if (strcmp(NOMBRES_INSTRUCCION[t], nombre) == 0) {
            return (t_tipo_instruccion) t;
        }
    }
    return UNKNOWN;
}

t_instruccion* instruccion_decodificar(const char* linea) {
    char* copia = string_duplicate((char*) (linea != NULL ? linea : ""));
    string_trim(&copia);  // saca '\n', '\r' y espacios de los bordes

    char** tokens = string_split(copia, " ");
    free(copia);

    int cant_tokens = string_array_size(tokens);
    t_instruccion* instruccion = malloc(sizeof(t_instruccion));
    instruccion->nombre = string_duplicate(cant_tokens > 0 ? tokens[0] : "");
    instruccion->tipo = tipo_desde_string(instruccion->nombre);

    // params = tokens[1..n], NULL-terminated, para poder usar string_array_destroy.
    instruccion->cant_params = cant_tokens > 0 ? cant_tokens - 1 : 0;
    instruccion->params = malloc(sizeof(char*) * (instruccion->cant_params + 1));
    for (int i = 0; i < instruccion->cant_params; i++) {
        instruccion->params[i] = tokens[i + 1];
        tokens[i + 1] = NULL;  // la propiedad pasa a params
    }
    instruccion->params[instruccion->cant_params] = NULL;

    if (cant_tokens > 0) {
        free(tokens[0]);
    }
    free(tokens);
    return instruccion;
}

void instruccion_destruir(t_instruccion* instruccion) {
    if (instruccion == NULL) {
        return;
    }
    string_array_destroy(instruccion->params);
    free(instruccion->nombre);
    free(instruccion);
}

char* instruccion_parametros_a_string(t_instruccion* instruccion) {
    char* resultado = string_new();
    for (int i = 0; i < instruccion->cant_params; i++) {
        if (i > 0) {
            string_append(&resultado, " ");
        }
        string_append(&resultado, instruccion->params[i]);
    }
    return resultado;
}

bool instruccion_es_basica(t_tipo_instruccion tipo) {
    return tipo == NOOP || tipo == SET || tipo == SUM || tipo == SUB || tipo == JNZ;
}

bool instruccion_ejecutar_basica(t_instruccion* instruccion, t_contexto* ctx) {
    if (instruccion->tipo == NOOP) {
        return false;
    }
    if (instruccion->cant_params < 2) {
        log_error(logger, "Instrucción %s con parámetros insuficientes", instruccion->nombre);
        return false;
    }

    uint32_t* registro = registro_por_nombre(ctx, instruccion->params[0]);
    if (registro == NULL) {
        log_error(logger, "Registro desconocido '%s' en %s", instruccion->params[0], instruccion->nombre);
        return false;
    }
    uint32_t valor = valor_operando(ctx, instruccion->params[1]);

    switch (instruccion->tipo) {
    case SET:
        *registro = valor;
        break;
    case SUM:
        *registro += valor;  // uint32_t: el overflow da la vuelta (definido en C)
        break;
    case SUB:
        *registro -= valor;
        break;
    case JNZ:
        if (*registro != 0) {
            ctx->PC = valor;
            return true;
        }
        return false;
    default:
        return false;
    }
    // Si el destino era el propio PC, también cuenta como modificado (nota 5).
    return registro == &ctx->PC;
}
