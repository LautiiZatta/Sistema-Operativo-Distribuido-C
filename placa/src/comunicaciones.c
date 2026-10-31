#include "comunicaciones.h"
#include "inicializar.h"
#include "instrucciones.h"
#include "memoria.h"

#include <utils/protocolo.h>
#include <utils/serializacion.h>
#include <utils/sockets.h>

#include <commons/string.h>

#include <pthread.h>
#include <stdlib.h>

typedef struct {
    int fd;
    t_modulo modulo;
} t_args_atencion;

// ------------------------- Respuestas -------------------------

static void responder_vacio(int fd, t_cod_op cod_op) {
    t_paquete* paquete = paquete_crear(cod_op);
    paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
}

static void responder_uint32(int fd, t_cod_op cod_op, uint32_t valor) {
    t_paquete* paquete = paquete_crear(cod_op);
    paquete_agregar_uint32(paquete, valor);
    paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
}

static void responder_ok_o_error(int fd, bool ok) {
    responder_vacio(fd, ok ? RESPUESTA_OK : RESPUESTA_ERROR);
}

// ------------------------- Handlers -------------------------

static void atender_crear_job(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    char* path_script = buffer_leer_string(buffer);

    bool ok = instrucciones_cargar(jid, path_script);
    if (ok && !memoria_crear_job(jid)) {
        instrucciones_eliminar(jid);
        ok = false;
    }
    if (ok) {
        log_info(logger, "## JID: %u - Job Creado", jid);
    }

    responder_ok_o_error(fd, ok);
    free(path_script);
}

static void atender_finalizar_job(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    memoria_finalizar_job(jid);
    instrucciones_eliminar(jid);
    log_debug(logger, "## JID: %u - Job Finalizado", jid);
    responder_vacio(fd, RESPUESTA_OK);
}

static void atender_obtener_instruccion(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t pc = buffer_leer_uint32(buffer);

    char* instruccion = instrucciones_obtener(jid, pc);
    if (instruccion != NULL) {
        log_info(logger, "## JID: %u - Obtener instrucción: %u - Instrucción: %s", jid, pc, instruccion);
    } else {
        log_warning(logger, "## JID: %u - PC %u fuera de rango o Job inexistente", jid, pc);
    }

    t_paquete* paquete = paquete_crear(INSTRUCCION);
    paquete_agregar_string(paquete, instruccion != NULL ? instruccion : "");
    paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    free(instruccion);
}

static void atender_reservar_memoria(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t tamanio = buffer_leer_uint32(buffer);

    uint32_t direccion;
    if (memoria_asignar(jid, tamanio, &direccion)) {
        responder_uint32(fd, RESPUESTA_ALLOC, direccion);
    } else {
        responder_vacio(fd, RESPUESTA_ERROR);
    }
}

static void atender_liberar_memoria(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t direccion = buffer_leer_uint32(buffer);
    responder_ok_o_error(fd, memoria_liberar(jid, direccion));
}

static void atender_obtener_marco(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t pagina = buffer_leer_uint32(buffer);

    uint32_t marco;
    switch (memoria_obtener_marco(jid, pagina, &marco)) {
    case MARCO_OK:
        responder_uint32(fd, RESPUESTA_MARCO, marco);
        break;
    case MARCO_PAGE_FAULT:
        responder_vacio(fd, RESPUESTA_PAGE_FAULT);
        break;
    case MARCO_INVALIDO:
        log_warning(logger, "## JID: %u - Pidió el marco de la página %u, que no tiene asignada", jid, pagina);
        responder_vacio(fd, RESPUESTA_ERROR);
        break;
    }
}

static void atender_cargar_pagina(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t pagina = buffer_leer_uint32(buffer);
    responder_ok_o_error(fd, memoria_cargar_pagina(jid, pagina));
}

static void atender_leer_memoria(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t direccion_fisica = buffer_leer_uint32(buffer);
    uint32_t tamanio = buffer_leer_uint32(buffer);

    void* datos = malloc(tamanio > 0 ? tamanio : 1);
    if (memoria_leer(jid, direccion_fisica, tamanio, datos)) {
        t_paquete* paquete = paquete_crear(RESPUESTA_LECTURA);
        paquete_agregar_uint32(paquete, tamanio);
        paquete_agregar(paquete, datos, tamanio);
        paquete_enviar(paquete, fd);
        paquete_destruir(paquete);
    } else {
        log_warning(logger, "## JID: %u - Lectura inválida en Dir. Física: %u - Tamaño: %u", jid, direccion_fisica, tamanio);
        responder_vacio(fd, RESPUESTA_ERROR);
    }
    free(datos);
}

static void atender_escribir_memoria(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    uint32_t direccion_fisica = buffer_leer_uint32(buffer);
    uint32_t tamanio = buffer_leer_uint32(buffer);

    if (buffer->size - buffer->offset < tamanio) {
        log_warning(logger, "## JID: %u - Escritura con menos datos que el tamaño indicado (%u)", jid, tamanio);
        responder_vacio(fd, RESPUESTA_ERROR);
        return;
    }

    void* datos = malloc(tamanio > 0 ? tamanio : 1);
    buffer_leer(buffer, datos, tamanio);

    bool ok = memoria_escribir(jid, direccion_fisica, tamanio, datos);
    if (!ok) {
        log_warning(logger, "## JID: %u - Escritura inválida en Dir. Física: %u - Tamaño: %u", jid, direccion_fisica, tamanio);
    }
    responder_ok_o_error(fd, ok);
    free(datos);
}

static void atender_deslockear(int fd, t_buffer* buffer) {
    uint32_t jid = buffer_leer_uint32(buffer);
    memoria_deslockear(jid);
    responder_vacio(fd, RESPUESTA_OK);
}

// ------------------------- Hilo por conexión -------------------------

/** Bytes fijos que tiene que traer cada pedido (los uint32_t del payload). */
static uint32_t tam_minimo_payload(uint32_t cod_op) {
    switch (cod_op) {
    case FINALIZAR_JOB:
    case DESLOCKEAR_PAGINAS:
        return 4;
    case CREAR_JOB:            // jid + largo del string
    case OBTENER_INSTRUCCION:
    case RESERVAR_MEMORIA:
    case LIBERAR_MEMORIA:
    case OBTENER_MARCO:
    case CARGAR_PAGINA:
        return 8;
    case LEER_MEMORIA:
    case ESCRIBIR_MEMORIA:
        return 12;
    default:
        return 0;
    }
}

static void atender_paquete(int fd, t_paquete* paquete) {
    t_buffer* buffer = paquete->buffer;
    if (buffer->size < tam_minimo_payload(paquete->codigo_operacion)) {
        log_warning(logger, "Paquete incompleto (cod_op %u, %u bytes)", paquete->codigo_operacion, buffer->size);
        responder_vacio(fd, RESPUESTA_ERROR);
        return;
    }

    switch (paquete->codigo_operacion) {
    case CREAR_JOB:           atender_crear_job(fd, buffer); break;
    case FINALIZAR_JOB:       atender_finalizar_job(fd, buffer); break;
    case OBTENER_INSTRUCCION: atender_obtener_instruccion(fd, buffer); break;
    case OBTENER_TAM_PAGINA:  responder_uint32(fd, RESPUESTA_TAM_PAGINA, config->tam_pagina); break;
    case RESERVAR_MEMORIA:    atender_reservar_memoria(fd, buffer); break;
    case LIBERAR_MEMORIA:     atender_liberar_memoria(fd, buffer); break;
    case OBTENER_MARCO:       atender_obtener_marco(fd, buffer); break;
    case CARGAR_PAGINA:       atender_cargar_pagina(fd, buffer); break;
    case LEER_MEMORIA:        atender_leer_memoria(fd, buffer); break;
    case ESCRIBIR_MEMORIA:    atender_escribir_memoria(fd, buffer); break;
    case DESLOCKEAR_PAGINAS:  atender_deslockear(fd, buffer); break;
    default:
        log_warning(logger, "Código de operación no esperado en la Placa: %u", paquete->codigo_operacion);
        responder_vacio(fd, RESPUESTA_ERROR);
        break;
    }
}

static void* atender_conexion(void* ptr) {
    t_args_atencion* args = ptr;
    int fd = args->fd;
    t_modulo modulo = args->modulo;
    free(args);

    bool activa = true;
    while (activa) {
        t_paquete* paquete = NULL;
        switch (paquete_recibir(fd, &paquete)) {
        case RECEPCION_OK:
            atender_paquete(fd, paquete);
            paquete_destruir(paquete);
            break;
        case RECEPCION_DESCONEXION:
            log_info(logger, "## %s se desconectó", modulo_a_string(modulo));
            activa = false;
            break;
        case RECEPCION_ERROR:
            log_error(logger, "Error en la conexión con %s (recv devolvió -1)", modulo_a_string(modulo));
            activa = false;
            break;
        }
    }

    cerrar_conexion(fd);
    return NULL;
}

void iniciar_servidor_placa(void) {
    int fd_servidor = iniciar_servidor(config->puerto_escucha);
    if (fd_servidor == -1) {
        log_error(logger, "No se pudo iniciar el servidor de la Placa en el puerto %s", config->puerto_escucha);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Servidor de la Placa escuchando en el puerto %s", config->puerto_escucha);

    while (true) {
        int fd_cliente = esperar_cliente(fd_servidor);
        if (fd_cliente == -1) {
            log_error(logger, "Falló accept() en el servidor de la Placa");
            continue;
        }

        t_handshake* handshake = recibir_handshake(fd_cliente);
        if (handshake == NULL) {
            log_warning(logger, "Conexión entrante cerrada o inválida antes del handshake");
            cerrar_conexion(fd_cliente);
            continue;
        }
        log_info(logger, "## Módulo: %s", modulo_a_string(handshake->modulo));
        responder_handshake_ok(fd_cliente);

        t_args_atencion* args = malloc(sizeof(t_args_atencion));
        args->fd = fd_cliente;
        args->modulo = handshake->modulo;
        handshake_destruir(handshake);

        pthread_t hilo;
        if (pthread_create(&hilo, NULL, atender_conexion, args) != 0) {
            log_error(logger, "No se pudo crear el hilo de atención");
            cerrar_conexion(fd_cliente);
            free(args);
            continue;
        }
        pthread_detach(hilo);
    }
}
