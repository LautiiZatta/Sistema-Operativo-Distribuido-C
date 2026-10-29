#ifndef PLACA_COMUNICACIONES_H_
#define PLACA_COMUNICACIONES_H_

/**
 * @brief Servidor multihilo de la Placa: un hilo por conexión (Planificador y
 *        cada Core), que atiende pedidos según el código de operación.
 *        Bloquea aceptando conexiones.
 */
void iniciar_servidor_placa(void);

#endif /* PLACA_COMUNICACIONES_H_ */
