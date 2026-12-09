#include "comunicaciones.h"
#include "estructuras.h"

#include <utils/protocolo.h>
#include <utils/sockets.h>

#include <commons/log.h>
#include <pthread.h>
#include <stdlib.h>

#define REINTENTOS_CONEXION 5
#define ESPERA_REINTENTO_MS 1000

int fd_placa = -1;
int fd_storage = -1;

/** Serializa los pedidos a la Placa: cubre el par pedido/respuesta completo. */
static pthread_mutex_t mutex_placa = PTHREAD_MUTEX_INITIALIZER;

/** Serializa los pedidos al Storage: cubre el par pedido/respuesta completo. */
static pthread_mutex_t mutex_storage = PTHREAD_MUTEX_INITIALIZER;

/** Conecta y hace el handshake. Retorna el fd, o -1 (con log ERROR) si falla. */
static int conectar_con_handshake(char* ip, char* puerto, char* nombre_destino) {
    int fd = crear_conexion(ip, puerto, REINTENTOS_CONEXION, ESPERA_REINTENTO_MS);
    if (fd == -1) {
        log_error(logger, "No se pudo conectar a %s en %s:%s", nombre_destino, ip, puerto);
        return -1;
    }
    // El Planificador no tiene identificador -> string vacío en el handshake.
    if (enviar_handshake(fd, MODULO_PLANIFICADOR, "") != 0) {
        log_error(logger, "El handshake con %s falló", nombre_destino);
        cerrar_conexion(fd);
        return -1;
    }
    log_info(logger, "## Módulo: %s", nombre_destino);
    return fd;
}

static int conectar_a(char* ip, char* puerto, char* nombre_destino) {
    int fd = conectar_con_handshake(ip, puerto, nombre_destino);
    if (fd == -1) {
        exit(EXIT_FAILURE);
    }
    return fd;
}

void conectar_a_placa(void) {
    fd_placa = conectar_a(config->ip_placa, config->puerto_placa, "PLACA");
}

void conectar_a_storage(void) {
    fd_storage = conectar_a(config->ip_storage, config->puerto_storage, "STORAGE");
}

bool placa_crear_job(uint32_t jid, char* path_script) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_crear_job(fd_placa, jid, path_script);
    if (r == 0) {
        r = recibir_respuesta_ok(fd_placa);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa no confirmó CREAR_JOB del JID %u (%s)", jid, path_script);
    }
    return r == 0;
}

void placa_finalizar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_finalizar_job(fd_placa, jid);
    if (r == 0) {
        r = recibir_respuesta_ok(fd_placa);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa no confirmó FINALIZAR_JOB del JID %u", jid);
    }
}

bool placa_reservar_memoria(uint32_t jid, uint32_t tamanio, uint32_t* direccion_logica_out) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_reservar_memoria(fd_placa, jid, tamanio);
    if (r == 0) {
        r = recibir_respuesta_alloc(fd_placa, direccion_logica_out);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r == -2) {
        log_warning(logger, "La Placa rechazó RESERVAR_MEMORIA del JID %u (%u bytes): sin espacio en Offload", jid, tamanio);
    } else if (r != 0) {
        log_error(logger, "Fallo en RESERVAR_MEMORIA del JID %u (%u bytes)", jid, tamanio);
    }
    return r == 0;
}

bool placa_liberar_memoria(uint32_t jid, uint32_t direccion_logica) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_liberar_memoria(fd_placa, jid, direccion_logica);
    if (r == 0) {
        r = recibir_respuesta_ok(fd_placa);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa no confirmó LIBERAR_MEMORIA del JID %u (dir %u)", jid, direccion_logica);
    }
    return r == 0;
}

bool placa_cargar_pagina(uint32_t jid, uint32_t nro_pagina) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_cargar_pagina(fd_placa, jid, nro_pagina);
    if (r == 0) {
        r = recibir_respuesta_ok(fd_placa);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa no confirmó CARGAR_PAGINA del JID %u (página %u)", jid, nro_pagina);
    }
    return r == 0;
}

bool placa_escribir_memoria(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, const void* bytes) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_escribir_memoria(fd_placa, jid, dir_fisica, tamanio, bytes);
    if (r == 0) {
        r = recibir_respuesta_ok(fd_placa);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa no confirmó ESCRIBIR_MEMORIA del JID %u (DF %u, tam %u)", jid, dir_fisica, tamanio);
    }
    return r == 0;
}

bool placa_leer_memoria(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_leer_memoria(fd_placa, jid, dir_fisica, tamanio);
    if (r == 0) {
        r = recibir_respuesta_lectura(fd_placa, destino, tamanio);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa falló en LEER_MEMORIA del JID %u (DF %u, tam %u)", jid, dir_fisica, tamanio);
    }
    return r == 0;
}

bool placa_deslockear_paginas(uint32_t jid) {
    pthread_mutex_lock(&mutex_placa);
    int r = enviar_deslockear_paginas(fd_placa, jid);
    if (r == 0) {
        r = recibir_respuesta_ok(fd_placa);
    }
    pthread_mutex_unlock(&mutex_placa);

    if (r != 0) {
        log_error(logger, "La Placa no confirmó DESLOCKEAR_PAGINAS del JID %u", jid);
    }
    return r == 0;
}

// ------------------------- Storage -------------------------

/**
 * Envía un pedido al Storage y espera su respuesta, todo bajo mutex_storage.
 * Si la conexión se cayó (por ejemplo, el Storage se reinició), reconecta y
 * reintenta una vez: repetir el pedido es seguro porque SAVE reescribe el mismo
 * contenido, y un DELETE repetido a lo sumo responde STORAGE_INEXISTENTE.
 */
static int storage_pedido(t_cod_op tipo, char* nombre, uint32_t tamanio, const void* contenido,
                          uint32_t* tamanio_out, void** contenido_out) {
    pthread_mutex_lock(&mutex_storage);
    int respuesta = -1;
    for (int intento = 0; intento < 2 && respuesta == -1; intento++) {
        if (fd_storage == -1) {
            fd_storage = conectar_con_handshake(config->ip_storage, config->puerto_storage, "STORAGE");
            if (fd_storage == -1) {
                break;
            }
        }

        int enviado;
        switch (tipo) {
        case STORAGE_SAVE: enviado = enviar_storage_save(fd_storage, nombre, tamanio, contenido); break;
        case STORAGE_LOAD: enviado = enviar_storage_load(fd_storage, nombre); break;
        default: enviado = enviar_storage_delete(fd_storage, nombre); break;
        }
        if (enviado == 0) {
            respuesta = recibir_respuesta_storage(fd_storage, tamanio_out, contenido_out);
        }
        if (respuesta == -1) {
            log_error(logger, "Se perdió la conexión con el Storage durante el pedido del Checkpoint \"%s\"",
                      nombre);
            cerrar_conexion(fd_storage);
            fd_storage = -1;
        }
    }
    pthread_mutex_unlock(&mutex_storage);
    return respuesta;
}

int storage_guardar(char* nombre, uint32_t tamanio, const void* contenido) {
    return storage_pedido(STORAGE_SAVE, nombre, tamanio, contenido, NULL, NULL);
}

int storage_cargar(char* nombre, uint32_t* tamanio_out, void** contenido_out) {
    return storage_pedido(STORAGE_LOAD, nombre, 0, NULL, tamanio_out, contenido_out);
}

int storage_eliminar(char* nombre) {
    return storage_pedido(STORAGE_DELETE, nombre, 0, NULL, NULL, NULL);
}

void cerrar_conexiones(void) {
    cerrar_conexion(fd_placa);
    cerrar_conexion(fd_storage);
}