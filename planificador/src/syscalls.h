#ifndef PLANIFICADOR_SYSCALLS_H_
#define PLANIFICADOR_SYSCALLS_H_

#include "estructuras.h"

/**
 * @file syscalls.h
 * @brief Lo que pide un Core por su socket (CC2: INIT_JOB, EXIT, devolución por
 *        quantum) y su desconexión. Corre en el hilo de atención de ese Core.
 */

/** INIT_JOB: crea el Job en NEW y responde OK (no bloquea al solicitante). */
void handle_sys_init_job(t_core_conectado* core, char* path_script);

/** EXIT: guarda el contexto, EXEC -> EXIT, responde OK y libera el Core. */
void handle_sys_exit(t_core_conectado* core, uint32_t jid, t_contexto* ctx);

/** CTX_UPDATE: guarda el contexto, EXEC -> READY y libera el Core. */
void handle_ctx_update(t_core_conectado* core, uint32_t jid, t_contexto* ctx, uint8_t motivo);

/** Desconexión: saca al Core del registro y su Job (si tenía) vuelve a READY. */
void handle_desconexion_core(t_core_conectado* core);

#endif /* PLANIFICADOR_SYSCALLS_H_ */
