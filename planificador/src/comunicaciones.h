#ifndef PLANIFICADOR_COMUNICACIONES_H_
#define PLANIFICADOR_COMUNICACIONES_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @file comunicaciones.h
 * @brief El Planificador es cliente de la Placa y del Storage.
 *        Varios hilos le piden cosas a la Placa por el mismo fd, así que cada
 *        pedido (send + recv de la respuesta) va bajo mutex_placa.
 */

extern int fd_placa;
extern int fd_storage;

/** Conecta a la Placa y hace el handshake como MODULO_PLANIFICADOR. Aborta si falla. */
void conectar_a_placa(void);

/** Conecta al Storage y hace el handshake como MODULO_PLANIFICADOR. Aborta si falla. */
void conectar_a_storage(void);

/**
 * @brief CREAR_JOB { jid, path } y espera el OK.
 * @return true si la Placa confirmó; false (con log ERROR) si no respondió OK.
 */
bool placa_crear_job(uint32_t jid, char* path_script);

/** FINALIZAR_JOB { jid } y espera el OK. Loguea ERROR si la Placa no responde OK. */
void placa_finalizar_job(uint32_t jid);

void cerrar_conexiones(void);

#endif /* PLANIFICADOR_COMUNICACIONES_H_ */
