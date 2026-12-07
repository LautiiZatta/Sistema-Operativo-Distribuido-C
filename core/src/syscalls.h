#ifndef CORE_SYSCALLS_H_
#define CORE_SYSCALLS_H_

#include "ciclo_instruccion.h"
#include "instrucciones.h"

#include <utils/protocolo.h>

#include <stdbool.h>
#include <stdint.h>

/**
 * @file syscalls.h
 * @brief Syscalls que el Core le pide al Planificador.
 *
 * No bloqueantes (el ciclo espera la respuesta y sigue): INIT_JOB, ALLOC, FREE.
 * Bloqueantes (el Job deja el Core con PC++ y no hay respuesta): LOAD_BATCH,
 * LABEL, REPORT, SAVE_CHECKPOINT y LOAD_CHECKPOINT; se traduce el rango antes
 * de devolver el Job y sus páginas quedan lockeadas hasta que el Planificador
 * termine. DELETE_CHECKPOINT es bloqueante pero sólo manda el nombre.
 * EXIT: PC++ y SYS_EXIT.
 */

/** true si el tipo es una syscall que resuelve este módulo. */
bool syscall_es_soportada(t_tipo_instruccion tipo);

/**
 * @brief Ejecuta la syscall.
 * @return CICLO_CONTINUA para las no bloqueantes que terminaron bien (el ciclo
 *         aplica PC++), CICLO_JOB_SALE si el Job dejó el Core, CICLO_FATAL si
 *         se cayó una conexión.
 */
t_resultado_ciclo syscall_ejecutar(t_instruccion* instruccion, uint32_t jid, t_contexto* ctx);

#endif /* CORE_SYSCALLS_H_ */
