#include "servidor_cores.h"
#include "cores.h"
#include "syscalls.h"
#include "estructuras.h"

#include <utils/protocolo.h>
#include <utils/sockets.h>

#include <commons/log.h>
#include <pthread.h>
#include <stdlib.h>

/** Handshake: sólo acepta Cores. Retorna el Core registrado o NULL (fd cerrado). */
static t_core_conectado* aceptar_core(int fd) {
    t_handshake* handshake = recibir_handshake(fd);
    if (handshake == NULL) {
        log_warning(logger, "Conexión entrante cerrada o inválida antes del handshake");
        cerrar_conexion(fd);
        return NULL;
    }
    if (handshake->modulo != MODULO_CORE) {
        log_warning(logger, "Conexión rechazada: no es un Core (%s)", modulo_a_string(handshake->modulo));
        handshake_destruir(handshake);
        cerrar_conexion(fd);
        return NULL;
    }

    log_info(logger, "## Módulo: CORE");
    // El OK sale antes de registrar: así ningún PCB_DISPATCH le gana al HANDSHAKE_OK.
    if (responder_handshake_ok(fd) != 0) {
        handshake_destruir(handshake);
        cerrar_conexion(fd);
        return NULL;
    }
    t_core_conectado* core = core_registrar(fd, handshake->identificador);
    handshake_destruir(handshake);
    return core;
}

/** Demultiplexa un paquete del Core por opcode. */
static void atender_paquete(t_core_conectado* core, t_paquete* paquete) {
    switch (paquete->codigo_operacion) {
    case SYS_INIT_JOB: {
        char* path_script = buffer_leer_string(paquete->buffer);
        handle_sys_init_job(core, path_script);
        free(path_script);
        break;
    }
    case SYS_EXIT: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        t_contexto ctx;
        buffer_leer_contexto(paquete->buffer, &ctx);
        handle_sys_exit(core, jid, &ctx);
        break;
    }
    case CTX_UPDATE: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        t_contexto ctx;
        buffer_leer_contexto(paquete->buffer, &ctx);
        uint8_t motivo = buffer_leer_uint8(paquete->buffer);
        handle_ctx_update(core, jid, &ctx, motivo);
        break;
    }
    default:
        log_warning(logger, "Código de operación no esperado del Core %s: %u",
                    core->id, paquete->codigo_operacion);
        break;
    }
}

static void* atender_core(void* ptr) {
    int fd = *(int*) ptr;
    free(ptr);

    t_core_conectado* core = aceptar_core(fd);
    if (core == NULL) {
        return NULL;
    }

    bool activa = true;
    while (activa) {
        t_paquete* paquete = NULL;
        switch (paquete_recibir(fd, &paquete)) {
        case RECEPCION_OK:
            atender_paquete(core, paquete);
            paquete_destruir(paquete);
            break;
        case RECEPCION_DESCONEXION:
            log_info(logger, "## CORE %s se desconectó", core->id);
            activa = false;
            break;
        case RECEPCION_ERROR:
            log_error(logger, "Error en la conexión con el CORE %s (recv devolvió -1)", core->id);
            activa = false;
            break;
        }
    }
    handle_desconexion_core(core);  // no se toca `core` después de esto
    return NULL;
}

void iniciar_servidor_cores(void) {
    int fd_server = iniciar_servidor(config->puerto_escucha);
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

        int* args = malloc(sizeof(int));
        *args = fd_core;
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
