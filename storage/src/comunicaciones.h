#ifndef STORAGE_COMUNICACIONES_H_
#define STORAGE_COMUNICACIONES_H_

/**
 * @file comunicaciones.h
 * @brief El Storage es servidor: sólo lo consulta el Planificador.
 *        En CC1 sólo handshake + prueba de serialización.
 */

/** Levanta el servidor multihilo. Bloquea aceptando conexiones. */
void iniciar_servidor_storage(void);

#endif /* STORAGE_COMUNICACIONES_H_ */
