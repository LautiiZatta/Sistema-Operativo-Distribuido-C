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
    case SYS_ALLOC: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        uint32_t tamanio = buffer_leer_uint32(paquete->buffer);
        handle_sys_alloc(core, jid, tamanio);
        break;
    }
    case SYS_FREE: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        uint32_t direccion_logica = buffer_leer_uint32(paquete->buffer);
        handle_sys_free(core, jid, direccion_logica);
        break;
    }
    case SYS_LOAD_BATCH: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        t_contexto ctx;
        buffer_leer_contexto(paquete->buffer, &ctx);
        char* nombre_archivo = buffer_leer_string(paquete->buffer);
        uint32_t tamanio_total = buffer_leer_uint32(paquete->buffer);
        uint32_t cant_rangos = 0;
        t_rango_fisico* rangos = buffer_leer_rangos(paquete->buffer, &cant_rangos);
        handle_sys_load_batch(core, jid, &ctx, nombre_archivo, tamanio_total, cant_rangos, rangos);
        break;
    }
    case SYS_LABEL: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        t_contexto ctx;
        buffer_leer_contexto(paquete->buffer, &ctx);
        uint32_t tamanio_total = buffer_leer_uint32(paquete->buffer);
        uint32_t cant_rangos = 0;
        t_rango_fisico* rangos = buffer_leer_rangos(paquete->buffer, &cant_rangos);
        handle_sys_label(core, jid, &ctx, tamanio_total, cant_rangos, rangos);
        break;
    }
    case SYS_REPORT: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        t_contexto ctx;
        buffer_leer_contexto(paquete->buffer, &ctx);
        uint32_t tamanio_total = buffer_leer_uint32(paquete->buffer);
        uint32_t cant_rangos = 0;
        t_rango_fisico* rangos = buffer_leer_rangos(paquete->buffer, &cant_rangos);
        handle_sys_report(core, jid, &ctx, tamanio_total, cant_rangos, rangos);
        break;
    }
    case SYS_SAVE_CHECKPOINT:
    case SYS_LOAD_CHECKPOINT:
    case SYS_DELETE_CHECKPOINT: {
        t_sys_checkpoint* syscall = recibir_sys_checkpoint(paquete);
        if (syscall != NULL) {
            handle_sys_checkpoint(core, syscall);
        }
        break;
    }
    case CTX_UPDATE: {
        uint32_t jid = buffer_leer_uint32(paquete->buffer);
        t_contexto ctx;
        buffer_leer_contexto(paquete->buffer, &ctx);
        uint8_t motivo = buffer_leer_uint8(paquete->buffer);
        uint32_t nro_pagina = 0;
        if (motivo == MOTIVO_PAGE_FAULT) {
            nro_pagina = buffer_leer_uint32(paquete->buffer);
        }
        handle_ctx_update(core, jid, &ctx, motivo, nro_pagina);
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