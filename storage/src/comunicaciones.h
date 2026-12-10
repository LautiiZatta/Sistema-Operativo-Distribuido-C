#ifndef STORAGE_COMUNICACIONES_H_
#define STORAGE_COMUNICACIONES_H_

/**
 * @file comunicaciones.h
 * @brief El Storage es servidor: sólo lo consulta el Planificador.
 *        Atiende STORAGE_SAVE / STORAGE_LOAD / STORAGE_DELETE (utils/protocolo.h).
 */

/** Levanta el servidor multihilo. Bloquea aceptando conexiones. */
void iniciar_servidor_storage(void);

#endif /* STORAGE_COMUNICACIONES_H_ */
