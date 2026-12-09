#ifndef PLANIFICADOR_COMUNICACIONES_H_
#define PLANIFICADOR_COMUNICACIONES_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @file comunicaciones.h
 * @brief El Planificador es cliente de la Placa y del Storage.
 *        Varios hilos le piden cosas a la Placa por el mismo fd, así que cada
 *        pedido (send + recv de la respuesta) va bajo mutex_placa. Los pedidos
 *        al Storage van bajo su propio mutex.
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

/**
 * @brief STORAGE_SAVE { nombre, tamanio, bytes } y espera la respuesta.
 * @return RESPUESTA_OK, STORAGE_SIN_ESPACIO o STORAGE_DIRECTORIO_LLENO; -1 si el Storage no respondió.
 */
int storage_guardar(char* nombre, uint32_t tamanio, const void* contenido);

/**
 * @brief STORAGE_LOAD { nombre } y espera la respuesta.
 * @param contenido_out Si retorna STORAGE_CONTENIDO, buffer malloc'eado (NULL si tamaño 0). El caller hace free.
 * @return STORAGE_CONTENIDO o STORAGE_INEXISTENTE; -1 si el Storage no respondió.
 */
int storage_cargar(char* nombre, uint32_t* tamanio_out, void** contenido_out);

/**
 * @brief STORAGE_DELETE { nombre } y espera la respuesta.
 * @return RESPUESTA_OK o STORAGE_INEXISTENTE; -1 si el Storage no respondió.
 */
int storage_eliminar(char* nombre);

void cerrar_conexiones(void);

#endif /* PLANIFICADOR_COMUNICACIONES_H_ */