#ifndef UTILS_SERIALIZACION_H_
#define UTILS_SERIALIZACION_H_

#include <stdint.h>
#include <stdbool.h>

/**
 * @file serializacion.h
 * @brief Protocolo propio [ cod_op | size | payload ] sobre TCP.
 *
 * TCP es un stream de bytes sin límites de mensaje: un send() puede llegar
 * partido en varios recv(), o dos mensajes pueden llegar juntos. El campo
 * `size` resuelve el framing (dónde termina cada mensaje) y `codigo_operacion`
 * es el discriminador de qué hay en el payload (ver design.md D5).
 *
 * Serialización manual con memcpy + cursor. No se usa htonl/ntohl porque todos
 * los módulos corren little-endian (Mac ARM + VM x86-64). Ver design.md D6 y
 * preguntas_coloquio.md Q3.
 */

/**
 * @struct t_buffer
 * @brief Bloque contiguo de bytes con cursor de lectura.
 */
typedef struct {
    uint32_t size;    //!< Bytes válidos en `stream`.
    uint32_t offset;  //!< Cursor de lectura (avanza con cada buffer_leer_*).
    void* stream;     //!< Datos serializados (NULL si size == 0).
} t_buffer;

/**
 * @struct t_paquete
 * @brief Código de operación + buffer con el payload.
 */
typedef struct {
    uint32_t codigo_operacion;
    t_buffer* buffer;
} t_paquete;

/**
 * @enum t_resultado_recepcion
 * @brief Distingue "el par cerró" de "hubo un error" (lo pide la convención del
 *        grupo: verificar retorno de recv y loguear 0 vs -1 por separado).
 */
typedef enum {
    RECEPCION_OK,
    RECEPCION_DESCONEXION,
    RECEPCION_ERROR,
} t_resultado_recepcion;

// ------------------------- t_buffer -------------------------

t_buffer* buffer_crear(void);
void      buffer_destruir(t_buffer* buffer);

void buffer_agregar(t_buffer* buffer, void* datos, uint32_t tam);
void buffer_agregar_uint32(t_buffer* buffer, uint32_t valor);
void buffer_agregar_uint8(t_buffer* buffer, uint8_t valor);
/** Serializa el string como | uint32_t largo (incluye '\0') | bytes |. (DA1) */
void buffer_agregar_string(t_buffer* buffer, char* str);

void     buffer_leer(t_buffer* buffer, void* destino, uint32_t tam);
uint32_t buffer_leer_uint32(t_buffer* buffer);
uint8_t  buffer_leer_uint8(t_buffer* buffer);
/** Devuelve un string recién malloc'eado (ya viene con '\0'). El caller hace free. */
char*    buffer_leer_string(t_buffer* buffer);

// ------------------------- t_paquete -------------------------

t_paquete* paquete_crear(uint32_t codigo_operacion);
void       paquete_destruir(t_paquete* paquete);

void paquete_agregar(t_paquete* paquete, void* datos, uint32_t tam);
void paquete_agregar_uint32(t_paquete* paquete, uint32_t valor);
void paquete_agregar_uint8(t_paquete* paquete, uint8_t valor);
void paquete_agregar_string(t_paquete* paquete, char* str);

/**
 * @brief Serializa [ cod_op | size | payload ] y lo manda en un solo send().
 * @return 0 si envió todo, -1 ante error/desconexión.
 */
int paquete_enviar(t_paquete* paquete, int fd);

/**
 * @brief Recibe un paquete completo: cod_op, size y payload.
 * @param paquete_out Se setea al paquete recién creado (o NULL si no es OK).
 *                    El caller lo libera con paquete_destruir().
 * @return RECEPCION_OK / RECEPCION_DESCONEXION / RECEPCION_ERROR.
 */
t_resultado_recepcion paquete_recibir(int fd, t_paquete** paquete_out);

#endif /* UTILS_SERIALIZACION_H_ */
