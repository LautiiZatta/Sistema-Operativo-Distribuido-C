#ifndef PLANIFICADOR_COMUNICACIONES_H_
#define PLANIFICADOR_COMUNICACIONES_H_

/**
 * @file comunicaciones.h
 * @brief El Planificador es cliente de Placa y Storage, y servidor de los Cores.
 *        En CC1 sÃ³lo hace los handshakes y levanta el servidor multihilo.
 */

extern int fd_placa;
extern int fd_storage;

/** Conecta a la Placa y hace el handshake como MODULO_PLANIFICADOR. Aborta si falla. */
void conectar_a_placa(void);

/** Conecta al Storage y hace el handshake como MODULO_PLANIFICADOR. Aborta si falla. */
void conectar_a_storage(void);

/** Levanta el servidor para los Cores. Bloquea aceptando conexiones. */
void iniciar_servidor_cores(void);

#endif /* PLANIFICADOR_COMUNICACIONES_H_ */