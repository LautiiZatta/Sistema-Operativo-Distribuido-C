#ifndef CORE_ENTRENAMIENTO_H_
#define CORE_ENTRENAMIENTO_H_

#include "ciclo_instruccion.h"
#include "instrucciones.h"

#include <utils/protocolo.h>

#include <stdint.h>

/**
 * @file entrenamiento.h
 * @brief Instrucciones de entrenamiento (FORWARD, BACKWARD, UPDATE).
 *
 * Los 3 primeros parámetros son registros con direcciones lógicas; E1, E2 y E3
 * se corresponden con ellos (4 bytes cada uno). Se traducen las 3 direcciones
 * antes de tocar memoria o registros, se cargan sólo los Ex que la instrucción
 * lee y se escriben en memoria sólo los que modifica:
 *   FORWARD  P E S ACC: lee E1,E2; ACC = ACC + E1*E2; E3 = ACC; escribe E3.
 *   BACKWARD P A G ACC: lee E1,E2; ACC = ACC - E1*E2; E3 = ACC; escribe E3.
 *   UPDATE   G S P    : lee E1,E2,E3; E2 = (E2+E1)/2; E3 = E3-E2; escribe E2,E3.
 * Al terminar bien se deslockean las páginas del Job.
 */

/**
 * @brief Ejecuta FORWARD/BACKWARD/UPDATE sobre `ctx`.
 * @return CICLO_CONTINUA si terminó bien (el ciclo aplica PC++), CICLO_JOB_SALE
 *         si hubo Page Fault o dirección inválida, CICLO_FATAL si se cayó la Placa.
 */
t_resultado_ciclo entrenamiento_ejecutar(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx);

#endif /* CORE_ENTRENAMIENTO_H_ */
