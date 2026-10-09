#ifndef CORE_REGISTROS_H_
#define CORE_REGISTROS_H_

#include <utils/protocolo.h>

#include <stdint.h>

/**
 * @file registros.h
 * @brief Acceso por nombre a los registros del t_contexto (D-CC2-2).
 *        Permite que SET/SUM/SUB/JNZ sean genéricas sobre cualquier registro.
 */

/**
 * @brief Busca el registro por nombre (PC, P0..P5, AX..DX, E1..E3).
 * @return Puntero al campo dentro de `ctx`, o NULL si el nombre no es un registro.
 */
uint32_t* registro_por_nombre(t_contexto* ctx, const char* nombre);

/**
 * @brief Resuelve un operando: si es un registro devuelve su contenido; si no,
 *        lo interpreta como número decimal sin signo (strtoul).
 */
uint32_t valor_operando(t_contexto* ctx, const char* operando);

#endif /* CORE_REGISTROS_H_ */
