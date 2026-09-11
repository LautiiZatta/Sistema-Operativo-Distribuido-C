#ifndef UTILS_SOCKETS_H_
#define UTILS_SOCKETS_H_

#include <stdint.h>

/**
 * @file sockets.h
 * @brief Primitivas de conexión TCP compartidas por todos los módulos del TP.
 *
 * Esta capa NO conoce el logger de ningún módulo: devuelve códigos de retorno y
 * el que llama decide qué loguear. Así se mantiene reutilizable entre procesos.
 */

/**
 * @brief Abre un socket cliente TCP conectado a ip:puerto.
 *
 * Reintenta hasta `intentos` veces, esperando `espera_ms` milisegundos entre
 * intento e intento. Esto vuelve el arranque tolerante al orden en que se
 * levantan los procesos (ver design.md D10).
 *
 * @param ip        Dirección del servidor (ej. "127.0.0.1").
 * @param puerto    Puerto como string (ej. "8002"); se toma del config.
 * @param intentos  Cantidad máxima de intentos (>= 1).
 * @param espera_ms Espera entre intentos, en milisegundos.
 * @return fd conectado (>= 0), o -1 si agotó todos los intentos.
 */
int crear_conexion(char* ip, char* puerto, int intentos, int espera_ms);

/**
 * @brief Crea un socket servidor TCP escuchando en `puerto` (todas las interfaces).
 *
 * Aplica SO_REUSEADDR para poder reiniciar el proceso sin esperar el TIME_WAIT.
 *
 * @return fd de escucha (>= 0), o -1 ante error.
 */
int iniciar_servidor(char* puerto);

/**
 * @brief Bloquea hasta aceptar un cliente sobre `fd_servidor`.
 * @return fd del cliente aceptado (>= 0), o -1 ante error.
 */
int esperar_cliente(int fd_servidor);

/**
 * @brief Cierra el fd si es >= 0. Seguro de llamar con -1.
 */
void cerrar_conexion(int fd);

/**
 * @brief Envía exactamente `tam` bytes por `fd`.
 *
 * Usa MSG_NOSIGNAL en cada send() para que un socket roto devuelva EPIPE en
 * lugar de matar el proceso con SIGPIPE (ver design.md D7). Reintenta ante EINTR
 * y ante envíos parciales.
 *
 * @return `tam` si envió todo, o -1 ante error/desconexión.
 */
int enviar_bytes(int fd, void* datos, uint32_t tam);

/**
 * @brief Recibe exactamente `tam` bytes por `fd` (evita las short reads de TCP).
 *
 * Reintenta ante EINTR y ante recepciones parciales hasta juntar `tam` bytes.
 *
 * @return `tam` si recibió todo, 0 si el par cerró la conexión, -1 ante error.
 */
int recibir_bytes(int fd, void* destino, uint32_t tam);

#endif /* UTILS_SOCKETS_H_ */
