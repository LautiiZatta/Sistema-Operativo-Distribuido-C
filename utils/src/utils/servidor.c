#include <utils/servidor.h>
#include <utils/sockets.h>
#include <utils/serializacion.h>
#include <utils/protocolo.h>

#include <commons/collections/list.h>
#include <commons/string.h>

#include <pthread.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>

/**
 * Estructura administrativa: NO se guarda en ninguna memoria de datos, sólo
 * lleva registro de quién está conectado. Compartida entre todos los hilos de
 * atención -> es sección crítica -> mutex (preguntas_coloquio.md Q5).
 */
typedef struct {
    int fd;
    t_modulo modulo;
    char* identificador;
} t_conexion_cliente;

typedef struct {
    int fd_cliente;
    t_handshake* handshake;
    t_log* logger;
} t_args_atencion;

static t_list* clientes_conectados = NULL;
static pthread_mutex_t mutex_clientes = PTHREAD_MUTEX_INITIALIZER;

static t_conexion_cliente* conexion_cliente_crear(int fd, t_modulo modulo, char* identificador) {
    t_conexion_cliente* cliente = malloc(sizeof(t_conexion_cliente));
    cliente->fd = fd;
    cliente->modulo = modulo;
    cliente->identificador = string_duplicate(identificador);
    return cliente;
}

static void conexion_cliente_destruir(t_conexion_cliente* cliente) {
    free(cliente->identificador);
    free(cliente);
}

// -- Sección crítica: sólo el list_add / list_remove van bajo el lock. Nunca un
//    recv() ni un log_* adentro (design.md D3).
static void registrar_cliente(t_conexion_cliente* cliente) {
    pthread_mutex_lock(&mutex_clientes);
    list_add(clientes_conectados, cliente);
    pthread_mutex_unlock(&mutex_clientes);
}

static void desregistrar_cliente(t_conexion_cliente* cliente) {
    pthread_mutex_lock(&mutex_clientes);
    list_remove_element(clientes_conectados, cliente);
    pthread_mutex_unlock(&mutex_clientes);
}

static void responder_paquete_prueba(t_log* logger, t_conexion_cliente* cliente, t_paquete* paquete) {
    uint32_t entero = buffer_leer_uint32(paquete->buffer);
    char* mensaje = buffer_leer_string(paquete->buffer);

    log_info(logger, "## Paquete de prueba de %s%s%s - entero: %u - mensaje: \"%s\"",
             modulo_a_string(cliente->modulo),
             string_is_empty(cliente->identificador) ? "" : " ",
             cliente->identificador, entero, mensaje);

    // Eco: le devolvemos el mismo contenido para que el cliente valide el ida y vuelta.
    t_paquete* eco = paquete_crear(PAQUETE_PRUEBA);
    paquete_agregar_uint32(eco, entero);
    paquete_agregar_string(eco, mensaje);
    paquete_enviar(eco, cliente->fd);
    paquete_destruir(eco);

    free(mensaje);
}

static void* atender_cliente(void* ptr) {
    t_args_atencion* args = ptr;
    int fd = args->fd_cliente;
    t_handshake* handshake = args->handshake;
    t_log* logger = args->logger;
    free(args);

    log_info(logger, "## Módulo: %s", modulo_a_string(handshake->modulo));

    t_conexion_cliente* cliente = conexion_cliente_crear(fd, handshake->modulo, handshake->identificador);
    handshake_destruir(handshake);
    registrar_cliente(cliente);

    bool activa = true;
    while (activa) {
        t_paquete* paquete = NULL;
        switch (paquete_recibir(fd, &paquete)) {
        case RECEPCION_OK:
            if (paquete->codigo_operacion == PAQUETE_PRUEBA) {
                responder_paquete_prueba(logger, cliente, paquete);
            } else {
                log_warning(logger, "Código de operación no esperado en CC1: %u",
                            paquete->codigo_operacion);
            }
            paquete_destruir(paquete);
            break;
        case RECEPCION_DESCONEXION:
            log_info(logger, "## %s se desconectó", modulo_a_string(cliente->modulo));
            activa = false;
            break;
        case RECEPCION_ERROR:
            log_error(logger, "Error en la conexión con %s (recv devolvió -1)",
                      modulo_a_string(cliente->modulo));
            activa = false;
            break;
        }
    }

    desregistrar_cliente(cliente);
    conexion_cliente_destruir(cliente);
    cerrar_conexion(fd);
    return NULL;
}

void servidor_multihilo_cc1(char* puerto, char* nombre_servidor, t_log* logger) {
    pthread_mutex_lock(&mutex_clientes);
    if (clientes_conectados == NULL) {
        clientes_conectados = list_create();
    }
    pthread_mutex_unlock(&mutex_clientes);

    int fd_servidor = iniciar_servidor(puerto);
    if (fd_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor de %s en el puerto %s", nombre_servidor, puerto);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Servidor de %s escuchando en el puerto %s", nombre_servidor, puerto);

    while (true) {
        int fd_cliente = esperar_cliente(fd_servidor);
        if (fd_cliente == -1) {
            log_error(logger, "Falló accept() en el servidor de %s", nombre_servidor);
            continue;
        }

        t_handshake* handshake = recibir_handshake(fd_cliente);
        if (handshake == NULL) {
            log_warning(logger, "Conexión entrante cerrada o inválida antes del handshake");
            cerrar_conexion(fd_cliente);
            continue;
        }
        responder_handshake_ok(fd_cliente);

        t_args_atencion* args = malloc(sizeof(t_args_atencion));
        args->fd_cliente = fd_cliente;
        args->handshake = handshake;
        args->logger = logger;

        pthread_t hilo;
        if (pthread_create(&hilo, NULL, atender_cliente, args) != 0) {
            log_error(logger, "No se pudo crear el hilo de atención de %s", nombre_servidor);
            cerrar_conexion(fd_cliente);
            handshake_destruir(handshake);
            free(args);
            continue;
        }
        pthread_detach(hilo);
    }
}
