#include <utils/protocolo.h>
#include <utils/serializacion.h>

#include <stdlib.h>

char* modulo_a_string(t_modulo modulo) {
    switch (modulo) {
    case MODULO_PLANIFICADOR:
        return "PLANIFICADOR";
    case MODULO_CORE:
        return "CORE";
    case MODULO_PLACA:
        return "PLACA";
    case MODULO_STORAGE:
        return "STORAGE";
    default:
        return "DESCONOCIDO";
    }
}

int enviar_handshake(int fd, t_modulo modulo, char* identificador) {
    t_paquete* paquete = paquete_crear(HANDSHAKE);
    paquete_agregar_uint32(paquete, (uint32_t) modulo);
    paquete_agregar_string(paquete, identificador != NULL ? identificador : "");

    int enviado = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    if (enviado != 0) {
        return -1;
    }

    t_paquete* respuesta = NULL;
    t_resultado_recepcion resultado = paquete_recibir(fd, &respuesta);
    int ok = (resultado == RECEPCION_OK && respuesta->codigo_operacion == HANDSHAKE_OK) ? 0 : -1;
    paquete_destruir(respuesta);
    return ok;
}

t_handshake* recibir_handshake(int fd) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return NULL;
    }

    if (paquete->codigo_operacion != HANDSHAKE) {
        paquete_destruir(paquete);
        return NULL;
    }

    t_handshake* handshake = malloc(sizeof(t_handshake));
    handshake->modulo = (t_modulo) buffer_leer_uint32(paquete->buffer);
    handshake->identificador = buffer_leer_string(paquete->buffer);

    paquete_destruir(paquete);
    return handshake;
}

void handshake_destruir(t_handshake* handshake) {
    if (handshake == NULL) {
        return;
    }
    free(handshake->identificador);
    free(handshake);
}

int responder_handshake_ok(int fd) {
    t_paquete* paquete = paquete_crear(HANDSHAKE_OK);
    int enviado = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return enviado;
}
