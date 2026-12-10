#include "comunicaciones.h"
#include "inicializar.h"
#include "filesystem.h"

#include <utils/sockets.h>
#include <utils/serializacion.h>
#include <utils/protocolo.h>
#include <pthread.h>
#include <stdlib.h>

/*
 * Protocolo Planificador -> Storage (utils/protocolo.h):
 *   STORAGE_SAVE   { string nombre, uint32 tamanio, void* bytes } -> RESPUESTA_OK | STORAGE_SIN_ESPACIO | STORAGE_DIRECTORIO_LLENO
 *   STORAGE_LOAD   { string nombre }                              -> STORAGE_CONTENIDO { uint32 tamanio, void* bytes } | STORAGE_INEXISTENTE
 *   STORAGE_DELETE { string nombre }                              -> RESPUESTA_OK | STORAGE_INEXISTENTE
 */

static void atender_save(int fd, t_pedido_storage* pedido) {
    t_resultado_fs r = filesystem_guardar(pedido->nombre, pedido->contenido, pedido->tamanio);

    t_cod_op respuesta = RESPUESTA_OK;
    if (r == FS_SIN_ESPACIO) {
        respuesta = STORAGE_SIN_ESPACIO;
    } else if (r == FS_DIR_LLENO) {
        respuesta = STORAGE_DIRECTORIO_LLENO;
    }
    enviar_respuesta_storage(fd, respuesta);
}

static void atender_load(int fd, t_pedido_storage* pedido) {
    void* contenido = NULL;
    uint32_t tam = 0;

    if (filesystem_cargar(pedido->nombre, &contenido, &tam) == FS_OK) {
        enviar_storage_contenido(fd, tam, contenido);
        free(contenido);
    } else {
        enviar_respuesta_storage(fd, STORAGE_INEXISTENTE);
    }
}

static void atender_delete(int fd, t_pedido_storage* pedido) {
    if (filesystem_eliminar(pedido->nombre) == FS_OK) {
        enviar_respuesta_storage(fd, RESPUESTA_OK);
    } else {
        enviar_respuesta_storage(fd, STORAGE_INEXISTENTE);
    }
}

static void* atender_cliente(void* void_args) {
    int cliente_fd = *(int*) void_args;
    free(void_args);

    t_handshake* handshake = recibir_handshake(cliente_fd);
    if (handshake == NULL) {
        log_warning(logger, "Conexión entrante cerrada o inválida antes del handshake");
        cerrar_conexion(cliente_fd);
        return NULL;
    }
    log_info(logger, "## Módulo: %s", modulo_a_string(handshake->modulo));
    handshake_destruir(handshake);
    if (responder_handshake_ok(cliente_fd) != 0) {
        cerrar_conexion(cliente_fd);
        return NULL;
    }

    t_paquete* paquete = NULL;
    while (paquete_recibir(cliente_fd, &paquete) == RECEPCION_OK) {
        t_pedido_storage* pedido = recibir_pedido_storage(paquete);
        if (pedido == NULL) {
            log_warning(logger, "Operación desconocida recibida por socket: %u",
                        (unsigned) paquete->codigo_operacion);
        } else {
            switch (pedido->tipo) {
                case STORAGE_SAVE:
                    atender_save(cliente_fd, pedido);
                    break;
                case STORAGE_LOAD:
                    atender_load(cliente_fd, pedido);
                    break;
                case STORAGE_DELETE:
                    atender_delete(cliente_fd, pedido);
                    break;
                default:
                    break;
            }
            pedido_storage_destruir(pedido);
        }
        paquete_destruir(paquete);
        paquete = NULL;
    }

    cerrar_conexion(cliente_fd);
    return NULL;
}

void iniciar_servidor_storage(void) {
    int servidor_fd = iniciar_servidor(config->puerto_escucha);
    if (servidor_fd < 0) {
        log_error(logger, "No se pudo levantar el servidor del Storage");
        return;
    }
    log_info(logger, "Servidor de Storage escuchando en el puerto %s", config->puerto_escucha);

    while (1) {
        int* cliente_fd = malloc(sizeof(int));
        *cliente_fd = esperar_cliente(servidor_fd);
        if (*cliente_fd < 0) {
            free(cliente_fd);
            continue;
        }
        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, cliente_fd);
        pthread_detach(hilo);
    }
}
