#ifndef UTILS_PROTOCOLO_H_
#define UTILS_PROTOCOLO_H_

#include <utils/serializacion.h>

/**
 * @file protocolo.h
 * @brief Semántica de mensajes del TP: identidades de módulo, códigos de
 *        operación y handshake inicial de identificación (CC1).
 */

/**
 * @enum t_modulo
 * @brief Identidad del proceso que abre una conexión. Viaja en el handshake.
 */
typedef enum {
    MODULO_PLANIFICADOR,
    MODULO_CORE,
    MODULO_PLACA,
    MODULO_STORAGE,
} t_modulo;

/**
 * @enum t_cod_op
 * @brief Códigos de operación del protocolo. Se serializan como uint32_t.
 */
typedef enum {
    HANDSHAKE = 1,   //!< Cliente -> Servidor: { uint32 t_modulo, string identificador }
    HANDSHAKE_OK,    //!< Servidor -> Cliente: sin payload
    PAQUETE_PRUEBA,  //!< Prueba de serialización CC1: { uint32 entero, string mensaje }
} t_cod_op;

/**
 * @struct t_handshake
 * @brief Datos deserializados de un HANDSHAKE entrante.
 */
typedef struct {
    t_modulo modulo;
    char* identificador;  //!< malloc; liberar con handshake_destruir(). "" si no aplica.
} t_handshake;

/** Nombre en MAYÚSCULAS del módulo, para el log "## Módulo: <NOMBRE>". */
char* modulo_a_string(t_modulo modulo);

/**
 * @brief Envía un HANDSHAKE y espera el HANDSHAKE_OK.
 * @param identificador Identificador del Core; puede ser NULL o "" para los demás.
 * @return 0 si recibió HANDSHAKE_OK, -1 en cualquier otro caso.
 */
int enviar_handshake(int fd, t_modulo modulo, char* identificador);

/**
 * @brief Lee un HANDSHAKE entrante. NO responde el HANDSHAKE_OK (lo hace el
 *        caller, después de loguear "## Módulo: <NOMBRE>").
 * @return t_handshake recién creado, o NULL ante error/desconexión/paquete inesperado.
 */
t_handshake* recibir_handshake(int fd);

void handshake_destruir(t_handshake* handshake);

/**
 * @brief Responde un HANDSHAKE_OK (sin payload).
 * @return 0 si envió, -1 ante error.
 */
int responder_handshake_ok(int fd);

#endif /* UTILS_PROTOCOLO_H_ */
