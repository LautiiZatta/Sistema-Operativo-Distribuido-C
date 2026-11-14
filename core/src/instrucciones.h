#ifndef CORE_INSTRUCCIONES_H_
#define CORE_INSTRUCCIONES_H_

#include <utils/protocolo.h>

#include <stdbool.h>

/**
 * @file instrucciones.h
 * @brief Decode (string -> t_instruccion) y Execute de las instrucciones
 *        básicas del Core (D-CC2-3). Syscalls (syscalls.c) e instrucciones de entrenamiento (entrenamiento.c) van aparte.
 */

/**
 * @enum t_tipo_instruccion
 * @brief Todas las instrucciones del enunciado + UNKNOWN para lo no reconocido.
 */
typedef enum {
    NOOP,
    SET,
    SUM,
    SUB,
    JNZ,
    FORWARD,
    BACKWARD,
    UPDATE,
    INIT_JOB,
    ALLOC,
    FREE,
    LOAD_BATCH,
    LABEL,
    REPORT,
    SAVE_CHECKPOINT,
    LOAD_CHECKPOINT,
    DELETE_CHECKPOINT,
    EXIT,
    UNKNOWN,
} t_tipo_instruccion;

/**
 * @struct t_instruccion
 * @brief Instrucción decodificada. `params` es un array NULL-terminated de
 *        strings malloc'eados (sin el nombre de la instrucción).
 */
typedef struct {
    t_tipo_instruccion tipo;
    char* nombre;        //!< Nombre tal como vino (ej. "SET"), malloc.
    char** params;
    int cant_params;
} t_instruccion;

/**
 * @brief Decodifica una línea cruda (ej. "SET AX 6").
 * @return Instrucción recién creada (tipo UNKNOWN si no se reconoce). Liberar con
 *         instruccion_destruir().
 */
t_instruccion* instruccion_decodificar(const char* linea);

void instruccion_destruir(t_instruccion* instruccion);

/** Nombre en MAYÚSCULAS del tipo (ej. "SET"). */
const char* instruccion_tipo_a_string(t_tipo_instruccion tipo);

/** Parámetros unidos por espacio, para el log "Ejecutando". Caller hace free. */
char* instruccion_parametros_a_string(t_instruccion* instruccion);

/** true si la instrucción es una de las básicas que resuelve el propio Core. */
bool instruccion_es_basica(t_tipo_instruccion tipo);

/**
 * @brief Ejecuta NOOP/SET/SUM/SUB/JNZ sobre `ctx` (aritmética uint32_t).
 * @return true si la instrucción modificó el PC (no hay que sumarle 1).
 */
bool instruccion_ejecutar_basica(t_instruccion* instruccion, t_contexto* ctx);

#endif /* CORE_INSTRUCCIONES_H_ */
