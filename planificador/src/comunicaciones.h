#ifndef PLANIFICADOR_COMUNICACIONES_H_
#define PLANIFICADOR_COMUNICACIONES_H_

#include "estructuras.h"

/**
 * @file comunicaciones.h
 * @brief El Planificador es cliente de Placa y Storage, y servidor de los Cores.
 *        CC2: Handshakes + lógica de negocio (dispatch, syscalls, interrupciones).
 */

extern int fd_placa;
extern int fd_storage;
extern int fd_server;

/** Conecta a la Placa y hace el handshake como MODULO_PLANIFICADOR. Aborta si falla. */
void conectar_a_placa(void);

/** Conecta al Storage y hace el handshake como MODULO_PLANIFICADOR. Aborta si falla. */
void conectar_a_storage(void);

/** Levanta el servidor para los Cores. Bloquea aceptando conexiones para siempre. */
void iniciar_servidor_cores(void);

#endif /* PLANIFICADOR_COMUNICACIONES_H_ */