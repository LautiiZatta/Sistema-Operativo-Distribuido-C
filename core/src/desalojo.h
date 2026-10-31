#ifndef CORE_DESALOJO_H_
#define CORE_DESALOJO_H_

#include "ciclo_instruccion.h"
#include "estado_core.h"
#include "mmu.h"

#include <utils/protocolo.h>

#include <stdbool.h>
#include <stdint.h>

/**
 * @file desalojo.h
 * @brief Formas en que un Job deja el Core y espera de respuestas de syscalls.
 *        Siempre se libera el slot (job_liberar) ANTES de mandar el contexto, así
 *        una INT_QUANTUM tardía se descarta y un dispatch nuevo no se pisa.
 */

/**
 * @brief Espera la respuesta de la syscall marcada con syscall_marcar_pendiente().
 * @return false si el Core se detuvo mientras tanto.
 */
bool esperar_respuesta_syscall(t_respuesta_syscall* respuesta);

/** Libera el slot, manda SYS_EXIT con el contexto tal cual y espera el OK. */
t_resultado_ciclo desalojo_por_exit(uint32_t jid, t_contexto* ctx);

/**
 * @brief Resuelve un fallo de la MMU (resultado != MMU_OK):
 *  - MMU_PAGE_FAULT: log obligatorio, deslockea las páginas que ya se habían
 *    obtenido y devuelve el contexto con motivo Page Fault SIN PC++.
 *  - MMU_DIRECCION_INVALIDA: el Job accedió fuera de su espacio (no debería pasar
 *    en las pruebas); deslockea y lo finaliza con CTX_UPDATE motivo EXIT.
 *  - MMU_ERROR_CONEXION: CICLO_FATAL.
 */
t_resultado_ciclo desalojo_por_fallo_mmu(t_resultado_mmu resultado, uint32_t jid,
                                         t_contexto* ctx, uint32_t pagina);

#endif /* CORE_DESALOJO_H_ */
