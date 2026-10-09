#include "comunicaciones.h"
#include "inicializar.h"
#include "colas.h"
#include "syscalls.h"
#include "corto_plazo.h"
#include "utils/protocolo.h"
#include "utils/sockets.h"

#include <commons/log.h>
#include <commons/collections/queue.h>
#include <pthread.h>
#include <stdlib.h>
#include <stdint.h>
#include <semaphore.h>
#include <stdbool.h>

#define REINTENTOS_CONEXION 5
#define ESPERA_REINTENTO_MS 1000

int fd_placa = -1;
int fd_storage = -1;
int fd_server = -1;

static int conectar_a(char* ip, char* puerto, char* nombre_destino) {
    int fd = crear_conexion(ip, puerto, REINTENTOS_CONEXION, ESPERA_REINTENTO_MS);
    if (fd == -1) {
        log_error(logger, "No se pudo conectar a %s en %s:%s", nombre_destino, ip, puerto);
        exit(EXIT_FAILURE);
    }
    // El Planificador no tiene identificador -> string vacío en el handshake.
    if (enviar_handshake(fd, MODULO_PLANIFICADOR, "") != 0) {
        log_error(logger, "El handshake con %s falló", nombre_destino);
        cerrar_conexion(fd);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "## Módulo: %s", nombre_destino);
    return fd;
}

void conectar_a_placa(void) {
    fd_placa = conectar_a(config->ip_placa, config->puerto_placa, "PLACA");
}

void conectar_a_storage(void) {
    fd_storage = conectar_a(config->ip_storage, config->puerto_storage, "STORAGE");
}

// ------------------------- Atención de Cores -------------------------

typedef struct {
    int fd_core;
} t_args_core;

static void* atender_core(void* ptr) {
    t_args_core* args = ptr;
    int fd_core = args->fd_core;
    free(args);

    // Handshake
    t_handshake* handshake = recibir_handshake(fd_core);
    if (handshake == NULL) {
        log_warning(logger, "Conexión entrante cerrada o inválida antes del handshake");
        cerrar_conexion(fd_core);
        return NULL;
    }

    if (handshake->modulo != MODULO_CORE) {
        log_warning(logger, "Conexión rechazada: no es un Core (modulo=%d)", handshake->modulo);
        handshake_destruir(handshake);
        cerrar_conexion(fd_core);
        return NULL;
    }

    // Log obligatorio: "## Módulo: CORE"
    log_info(logger, "## Módulo: CORE");
    responder_handshake_ok(fd_core);
    handshake_destruir(handshake);

    // Loop principal: recibir opcodes y despachar
    bool activa = true;
    while (activa) {
        t_paquete* paquete = NULL;
        t_resultado_recepcion resultado = paquete_recibir(fd_core, &paquete);

        switch (resultado) {
        case RECEPCION_OK:
            switch (paquete->codigo_operacion) {
            case SYS_INIT_JOB: {
                char* path_script = buffer_leer_string(paquete->buffer);
                paquete_destruir(paquete);
                handle_sys_init_job(fd_core, path_script);
                break;
            }
            case SYS_EXIT: {
                uint32_t jid = buffer_leer_uint32(paquete->buffer);
                t_contexto ctx;
                buffer_leer_contexto(paquete->buffer, &ctx);
                paquete_destruir(paquete);
                handle_sys_exit(fd_core, jid, &ctx);
                break;
            }
            case CTX_UPDATE: {
                uint32_t jid = buffer_leer_uint32(paquete->buffer);
                t_contexto ctx;
                buffer_leer_contexto(paquete->buffer, &ctx);
                uint8_t motivo = buffer_leer_uint8(paquete->buffer);
                paquete_destruir(paquete);
                handle_ctx_update(fd_core, jid, &ctx, motivo);
                break;
            }
            default:
                log_warning(logger, "Código de operación no esperado: %u", paquete->codigo_operacion);
                paquete_destruir(paquete);
                break;
            }
            break;

        case RECEPCION_DESCONEXION:
            log_info(logger, "## CORE se desconectó");
            activa = false;
            break;

        case RECEPCION_ERROR:
            log_error(logger, "Error en la conexión con CORE (recv devolvió -1)");
            activa = false;
            break;
        }
    }

    // Si había un job ejecutándose en este Core, volver a READY
    // (En CC2 no hay page locking, solo mover a READY)
    log_warning(logger, "Core desconectado en FD %d", fd_core);
    // Nota: Para manejar correctamente la reconexión del job, se necesitaría
    // guardar fd_core en el PCB. En CC2 se asume que no hay desconexiones
    // durante ejecución activa o se maneja en checkpoints posteriores.

    cerrar_conexion(fd_core);
    return NULL;
}

void iniciar_servidor_cores(void) {
    fd_server = iniciar_servidor(config->puerto_escucha);
    if (fd_server == -1) {
        log_error(logger, "No se pudo iniciar el servidor de Cores en el puerto %s", config->puerto_escucha);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Servidor de Cores escuchando en el puerto %s", config->puerto_escucha);

    while (true) {
        int fd_core = esperar_cliente(fd_server);
        if (fd_core == -1) {
            log_error(logger, "Falló accept() en el servidor de Cores");
            continue;
        }

        t_args_core* args = malloc(sizeof(t_args_core));
        args->fd_core = fd_core;

        pthread_t hilo;
        if (pthread_create(&hilo, NULL, atender_core, args) != 0) {
            log_error(logger, "No se pudo crear el hilo de atención de Core");
            cerrar_conexion(fd_core);
            free(args);
            continue;
        }
        pthread_detach(hilo);
    }
}