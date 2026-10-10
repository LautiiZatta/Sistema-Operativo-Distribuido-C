#include <utils/protocolo.h>
#include <utils/serializacion.h>

#include <stdlib.h>
#include <string.h>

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

// ------------------------- Serialización t_contexto -------------------------

void paquete_agregar_contexto(t_paquete* paquete, t_contexto* ctx) {
    if (ctx == NULL) {
        return;
    }
    paquete_agregar_uint32(paquete, ctx->PC);
    paquete_agregar_uint32(paquete, ctx->P0);
    paquete_agregar_uint32(paquete, ctx->P1);
    paquete_agregar_uint32(paquete, ctx->P2);
    paquete_agregar_uint32(paquete, ctx->P3);
    paquete_agregar_uint32(paquete, ctx->P4);
    paquete_agregar_uint32(paquete, ctx->P5);
    paquete_agregar_uint32(paquete, ctx->AX);
    paquete_agregar_uint32(paquete, ctx->BX);
    paquete_agregar_uint32(paquete, ctx->CX);
    paquete_agregar_uint32(paquete, ctx->DX);
    paquete_agregar_uint32(paquete, ctx->E1);
    paquete_agregar_uint32(paquete, ctx->E2);
    paquete_agregar_uint32(paquete, ctx->E3);
}

void buffer_leer_contexto(t_buffer* buffer, t_contexto* ctx) {
    if (ctx == NULL) {
        return;
    }
    ctx->PC = buffer_leer_uint32(buffer);
    ctx->P0 = buffer_leer_uint32(buffer);
    ctx->P1 = buffer_leer_uint32(buffer);
    ctx->P2 = buffer_leer_uint32(buffer);
    ctx->P3 = buffer_leer_uint32(buffer);
    ctx->P4 = buffer_leer_uint32(buffer);
    ctx->P5 = buffer_leer_uint32(buffer);
    ctx->AX = buffer_leer_uint32(buffer);
    ctx->BX = buffer_leer_uint32(buffer);
    ctx->CX = buffer_leer_uint32(buffer);
    ctx->DX = buffer_leer_uint32(buffer);
    ctx->E1 = buffer_leer_uint32(buffer);
    ctx->E2 = buffer_leer_uint32(buffer);
    ctx->E3 = buffer_leer_uint32(buffer);
}

// ------------------------- Helpers envío/recv CC2 -------------------------

int enviar_pcb_dispatch(int fd, uint32_t jid, t_contexto* ctx, char* path_script) {
    t_paquete* paquete = paquete_crear(PCB_DISPATCH);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_string(paquete, path_script != NULL ? path_script : "");
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_int_quantum(int fd, uint32_t jid) {
    t_paquete* paquete = paquete_crear(INT_QUANTUM);
    paquete_agregar_uint32(paquete, jid);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_respuesta_ok(int fd) {
    t_paquete* paquete = paquete_crear(RESPUESTA_OK);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int recibir_respuesta_ok(int fd) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    int ok = paquete->codigo_operacion == RESPUESTA_OK ? 0 : -1;
    paquete_destruir(paquete);
    return ok;
}

char* recibir_sys_init_job(int fd) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return NULL;
    }
    if (paquete->codigo_operacion != SYS_INIT_JOB) {
        paquete_destruir(paquete);
        return NULL;
    }
    char* path = buffer_leer_string(paquete->buffer);
    paquete_destruir(paquete);
    return path;
}

int recibir_sys_exit(int fd, uint32_t* jid, t_contexto* ctx) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    if (paquete->codigo_operacion != SYS_EXIT) {
        paquete_destruir(paquete);
        return -1;
    }
    *jid = buffer_leer_uint32(paquete->buffer);
    buffer_leer_contexto(paquete->buffer, ctx);
    paquete_destruir(paquete);
    return 0;
}

int recibir_ctx_update(int fd, uint32_t* jid, t_contexto* ctx, uint8_t* motivo) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    if (paquete->codigo_operacion != CTX_UPDATE) {
        paquete_destruir(paquete);
        return -1;
    }
    *jid = buffer_leer_uint32(paquete->buffer);
    buffer_leer_contexto(paquete->buffer, ctx);
    *motivo = buffer_leer_uint8(paquete->buffer);
    paquete_destruir(paquete);
    return 0;
}

int recibir_pcb_dispatch(int fd, uint32_t* jid, t_contexto* ctx, char** path_script) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    if (paquete->codigo_operacion != PCB_DISPATCH) {
        paquete_destruir(paquete);
        return -1;
    }
    *jid = buffer_leer_uint32(paquete->buffer);
    buffer_leer_contexto(paquete->buffer, ctx);
    *path_script = buffer_leer_string(paquete->buffer);
    paquete_destruir(paquete);
    return 0;
}

int recibir_int_quantum(int fd, uint32_t* jid) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    if (paquete->codigo_operacion != INT_QUANTUM) {
        paquete_destruir(paquete);
        return -1;
    }
    *jid = buffer_leer_uint32(paquete->buffer);
    paquete_destruir(paquete);
    return 0;
}

// ------------------------- Helpers lado Core (CC2) -------------------------

int enviar_obtener_instruccion(int fd, uint32_t jid, uint32_t pc) {
    t_paquete* paquete = paquete_crear(OBTENER_INSTRUCCION);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, pc);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

char* recibir_instruccion(int fd) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return NULL;
    }
    if (paquete->codigo_operacion != INSTRUCCION) {
        paquete_destruir(paquete);
        return NULL;
    }
    char* instruccion = buffer_leer_string(paquete->buffer);
    paquete_destruir(paquete);
    return instruccion;
}

int enviar_sys_init_job(int fd, char* path_script) {
    t_paquete* paquete = paquete_crear(SYS_INIT_JOB);
    paquete_agregar_string(paquete, path_script != NULL ? path_script : "");
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_exit(int fd, uint32_t jid, t_contexto* ctx) {
    t_paquete* paquete = paquete_crear(SYS_EXIT);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_ctx_update(int fd, uint32_t jid, t_contexto* ctx, t_motivo_interrupcion motivo) {
    t_paquete* paquete = paquete_crear(CTX_UPDATE);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_uint8(paquete, (uint8_t) motivo);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

// ------------------------- Helpers Planificador -> Placa (CC2) -------------------------

int enviar_crear_job(int fd, uint32_t jid, char* path_script) {
    t_paquete* paquete = paquete_crear(CREAR_JOB);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_string(paquete, path_script != NULL ? path_script : "");
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_finalizar_job(int fd, uint32_t jid) {
    t_paquete* paquete = paquete_crear(FINALIZAR_JOB);
    paquete_agregar_uint32(paquete, jid);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}
