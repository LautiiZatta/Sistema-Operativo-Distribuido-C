#ifndef PLANIFICADOR_SYSCALLS_H_
#define PLANIFICADOR_SYSCALLS_H_

#include "estructuras.h"

/**
 * @file syscalls.h
 * @brief Lo que pide un Core por su socket (INIT_JOB, EXIT, ALLOC, FREE,
 *        LOAD_BATCH, LABEL, REPORT, Checkpoints, devolución por quantum o Page Fault)
 *        y su desconexión. Corre en el hilo de atención de ese Core.
 */

/** INIT_JOB: crea el Job en NEW y responde OK (no bloquea al solicitante). */
void handle_sys_init_job(t_core_conectado* core, char* path_script);

/** EXIT: guarda el contexto, EXEC -> EXIT, responde OK y libera el Core. */
void handle_sys_exit(t_core_conectado* core, uint32_t jid, t_contexto* ctx);

/** ALLOC: pide RESERVAR_MEMORIA a Placa; responde dir lógica o finaliza el Job si no hay espacio. */
void handle_sys_alloc(t_core_conectado* core, uint32_t jid, uint32_t tamanio);

/** FREE: pide LIBERAR_MEMORIA a Placa, actualiza memoria dinámica y responde OK. */
void handle_sys_free(t_core_conectado* core, uint32_t jid, uint32_t direccion_logica);

/** LOAD_BATCH: guarda contexto, EXEC -> BLOCKED, libera el Core y encola en Loader. */
void handle_sys_load_batch(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                           char* nombre_archivo, uint32_t tamanio_total,
                           uint32_t cant_rangos, t_rango_fisico* rangos);

/** LABEL: guarda contexto, EXEC -> BLOCKED, libera el Core y encola en Labeler. */
void handle_sys_label(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                      uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

/** REPORT: guarda contexto, EXEC -> BLOCKED, libera el Core y encola en Logger. */
void handle_sys_report(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                       uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

/**
 * SAVE_CHECKPOINT / LOAD_CHECKPOINT / DELETE_CHECKPOINT: guarda contexto, EXEC -> BLOCKED,
 * libera el Core y encola el pedido al Storage. Transfiere la propiedad de `syscall`.
 */
void handle_sys_checkpoint(t_core_conectado* core, t_sys_checkpoint* syscall);

/** CTX_UPDATE: guarda el contexto, atiende EXIT / QUANTUM / PAGE_FAULT y libera el Core. */
void handle_ctx_update(t_core_conectado* core, uint32_t jid, t_contexto* ctx,
                       uint8_t motivo, uint32_t nro_pagina);

/** Desconexión: saca al Core del registro, deslockea páginas y su Job vuelve a READY. */
void handle_desconexion_core(t_core_conectado* core);

#endif /* PLANIFICADOR_SYSCALLS_H_ */