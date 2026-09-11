#include "comunicaciones.h"
#include "inicializar.h"

#include <utils/sockets.h>
#include <utils/protocolo.h>
#include <utils/servidor.h>

#include <stdlib.h>

#define REINTENTOS_CONEXION 5
#define ESPERA_REINTENTO_MS 1000

int fd_placa = -1;
int fd_storage = -1;

static int conectar_a(char* ip, char* puerto, char* nombre_destino) {
    int fd = crear_conexion(ip, puerto, REINTENTOS_CONEXION, ESPERA_REINTENTO_MS);
    if (fd == -1) {
        log_error(logger, "No se pudo conectar a %s en %s:%s", nombre_destino, ip, puerto);
        finalizar();
        exit(EXIT_FAILURE);
    }
    // El Planificador no tiene identificador -> string vacío en el handshake.
    if (enviar_handshake(fd, MODULO_PLANIFICADOR, "") != 0) {
        log_error(logger, "El handshake con %s falló", nombre_destino);
        cerrar_conexion(fd);
        finalizar();
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conectado a %s (%s:%s)", nombre_destino, ip, puerto);
    return fd;
}

void conectar_a_placa(void) {
    fd_placa = conectar_a(config->ip_placa, config->puerto_placa, "Placa");
}

void conectar_a_storage(void) {
    fd_storage = conectar_a(config->ip_storage, config->puerto_storage, "Storage");
}

void iniciar_servidor_cores(void) {
    log_debug(logger, "Conexiones salientes activas: Placa fd=%d, Storage fd=%d", fd_placa, fd_storage);
    servidor_multihilo_cc1(config->puerto_escucha, "Planificador", logger);
}