#ifndef PLANIFICADOR_SYSCALLS_H_
#define PLANIFICADOR_SYSCALLS_H_

#include "estructuras.h"
#include <utils/protocolo.h>

/**
 * @file syscalls.h
 * @brief Handlers de syscalls del Planificador (CC2: INIT_JOB, EXIT).
 */

void handle_sys_init_job(int fd_core, char* path_script);
void handle_sys_exit(int fd_core, uint32_t jid, t_contexto* ctx);
void handle_ctx_update(int fd_core, uint32_t jid, t_contexto* ctx, uint8_t motivo);

#endif /* PLANIFICADOR_SYSCALLS_H_ */