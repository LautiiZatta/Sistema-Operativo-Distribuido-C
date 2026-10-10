#ifndef PLANIFICADOR_SERVIDOR_CORES_H_
#define PLANIFICADOR_SERVIDOR_CORES_H_

/**
 * @file servidor_cores.h
 * @brief Servidor multihilo para los Cores: un hilo detached por Core que hace
 *        el handshake, lo registra como libre y atiende sus paquetes. Los Cores
 *        pueden conectarse y desconectarse en cualquier momento.
 */

/** Levanta el servidor de Cores. Bloquea aceptando conexiones para siempre. */
void iniciar_servidor_cores(void);

#endif /* PLANIFICADOR_SERVIDOR_CORES_H_ */
