#include "comunicaciones.h"
#include "inicializar.h"

#include <utils/sockets.h>
#include <utils/serializacion.h>
#include <utils/protocolo.h>

#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>

// Reintento de conexión acotado: tolera que el Planificador/Placa todavía no
// estén levantados, sin colgarse para siempre (design.md D10 / DA2).
#define REINTENTOS_CONEXION 5
#define ESPERA_REINTENTO_MS 1000

int fd_planificador = -1;
int fd_placa = -1;

static int conectar_a(char* ip, char* puerto, char* nombre_destino) {
    int fd = crear_conexion(ip, puerto, REINTENTOS_CONEXION, ESPERA_REINTENTO_MS);
    if (fd == -1) {
        log_error(logger, "No se pudo conectar a %s en %s:%s", nombre_destino, ip, puerto);
        finalizar();
        exit(EXIT_FAILURE);
    }
    if (enviar_handshake(fd, MODULO_CORE, config->identificador) != 0) {
        log_error(logger, "El handshake con %s falló", nombre_destino);
        cerrar_conexion(fd);
        finalizar();
        exit(EXIT_FAILURE);
    }
    log_info(logger, "## Conectado a %s exitosamente", nombre_destino);
    return fd;
}

void conectar_a_planificador(void) {
    fd_planificador = conectar_a(config->ip_planificador, config->puerto_planificador, "Planificador");
}

void conectar_a_placa(void) {
    fd_placa = conectar_a(config->ip_placa, config->puerto_placa, "Placa");
}

void enviar_paquete_prueba(int fd, char* nombre_destino) {
    t_paquete* paquete = paquete_crear(PAQUETE_PRUEBA);
    paquete_agregar_uint32(paquete, 404);
    paquete_agregar_string(paquete, "core vivo - prueba de serializacion CC1");
    int enviado = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);

    if (enviado != 0) {
        log_error(logger, "No se pudo enviar el paquete de prueba a %s", nombre_destino);
        return;
    }

    t_paquete* respuesta = NULL;
    t_resultado_recepcion resultado = paquete_recibir(fd, &respuesta);
    if (resultado == RECEPCION_OK && respuesta->codigo_operacion == PAQUETE_PRUEBA) {
        uint32_t entero = buffer_leer_uint32(respuesta->buffer);
        char* mensaje = buffer_leer_string(respuesta->buffer);
        log_info(logger, "## Paquete de prueba con %s OK - eco: entero %u - mensaje \"%s\"",
                 nombre_destino, entero, mensaje);
        free(mensaje);
    } else {
        log_error(logger, "No llegó el eco del paquete de prueba de %s", nombre_destino);
    }
    paquete_destruir(respuesta);
}

void escuchar_planificador(void) {
    bool activa = true;
    while (activa) {
        t_paquete* paquete = NULL;
        switch (paquete_recibir(fd_planificador, &paquete)) {
        case RECEPCION_OK:
            log_debug(logger, "Paquete del Planificador (cod_op %u). CC1: se ignora.",
                      paquete->codigo_operacion);
            paquete_destruir(paquete);
            break;
        case RECEPCION_DESCONEXION:
            log_info(logger, "El Planificador cerró la conexión. El Core finaliza.");
            activa = false;
            break;
        case RECEPCION_ERROR:
            log_error(logger, "Error en la conexión con el Planificador. El Core finaliza.");
            activa = false;
            break;
        }
    }
}

void cerrar_conexiones(void) {
    cerrar_conexion(fd_planificador);
    cerrar_conexion(fd_placa);
}
