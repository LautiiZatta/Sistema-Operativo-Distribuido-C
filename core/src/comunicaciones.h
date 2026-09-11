#ifndef CORE_COMUNICACIONES_H_
#define CORE_COMUNICACIONES_H_

/**
 * @file comunicaciones.h
 * @brief El Core es cliente: se conecta al Planificador y a la Placa.
 *        En CC1 sólo hace el handshake y una prueba de serialización.
 */

extern int fd_planificador;
extern int fd_placa;

/** Conecta al Planificador, hace el handshake como MODULO_CORE. Aborta si falla. */
void conectar_a_planificador(void);

/** Conecta a la Placa, hace el handshake como MODULO_CORE. Aborta si falla. */
void conectar_a_placa(void);

/** Envía un PAQUETE_PRUEBA por `fd` y espera el eco (prueba de serialización CC1). */
void enviar_paquete_prueba(int fd, char* nombre_destino);

/** Bucle: escucha al Planificador hasta que cierre la conexión. En CC1 no llega
 *  ningún JID todavía, así que sólo mantiene viva la conexión. */
void escuchar_planificador(void);

void cerrar_conexiones(void);

#endif /* CORE_COMUNICACIONES_H_ */
