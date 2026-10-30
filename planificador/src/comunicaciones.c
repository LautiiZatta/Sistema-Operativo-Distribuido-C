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

void cerrar_conexiones(void) {
    cerrar_conexion(fd_placa);
    cerrar_conexion(fd_storage);
}