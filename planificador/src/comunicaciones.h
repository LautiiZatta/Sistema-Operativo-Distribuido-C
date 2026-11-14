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

/**
 * @brief RESERVAR_MEMORIA { jid, tamanio } y espera RESPUESTA_ALLOC o RESPUESTA_ERROR.
 * @param direccion_logica_out Se setea a la dirección lógica asignada si retorna true.
 * @return true si la Placa asignó espacio; false si no hay espacio en Offload o hubo error.
 */
bool placa_reservar_memoria(uint32_t jid, uint32_t tamanio, uint32_t* direccion_logica_out);

/** LIBERAR_MEMORIA { jid, direccion_logica } y espera RESPUESTA_OK. */
bool placa_liberar_memoria(uint32_t jid, uint32_t direccion_logica);

/** CARGAR_PAGINA { jid, nro_pagina } y espera RESPUESTA_OK. */
bool placa_cargar_pagina(uint32_t jid, uint32_t nro_pagina);

/** ESCRIBIR_MEMORIA { jid, dir_fisica, tamanio, bytes } y espera RESPUESTA_OK. */
bool placa_escribir_memoria(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, const void* bytes);

/** LEER_MEMORIA { jid, dir_fisica, tamanio } y copia los bytes leídos en `destino`. */
bool placa_leer_memoria(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino);

/** DESLOCKEAR_PAGINAS { jid } y espera RESPUESTA_OK. */
bool placa_deslockear_paginas(uint32_t jid);

void cerrar_conexiones(void);

#endif /* PLANIFICADOR_COMUNICACIONES_H_ */