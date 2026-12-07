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

// ------------------------- Serialización t_contexto y rangos -------------------------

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

void paquete_agregar_rangos(t_paquete* paquete, uint32_t cant_rangos, t_rango_fisico* rangos) {
    paquete_agregar_uint32(paquete, cant_rangos);
    for (uint32_t i = 0; i < cant_rangos; i++) {
        paquete_agregar_uint32(paquete, rangos[i].dir_fisica);
        paquete_agregar_uint32(paquete, rangos[i].tamanio);
    }
}

t_rango_fisico* buffer_leer_rangos(t_buffer* buffer, uint32_t* cant_rangos_out) {
    uint32_t cant = buffer_leer_uint32(buffer);
    *cant_rangos_out = cant;
    if (cant == 0) {
        return NULL;
    }
    t_rango_fisico* rangos = malloc(cant * sizeof(t_rango_fisico));
    for (uint32_t i = 0; i < cant; i++) {
        rangos[i].dir_fisica = buffer_leer_uint32(buffer);
        rangos[i].tamanio = buffer_leer_uint32(buffer);
    }
    return rangos;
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

int enviar_respuesta_error(int fd) {
    t_paquete* paquete = paquete_crear(RESPUESTA_ERROR);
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

// ------------------------- Helpers lado Core (CC2 y CC3) -------------------------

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

int enviar_ctx_update_pf(int fd, uint32_t jid, t_contexto* ctx, uint32_t nro_pagina) {
    t_paquete* paquete = paquete_crear(CTX_UPDATE);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_uint8(paquete, (uint8_t) MOTIVO_PAGE_FAULT);
    paquete_agregar_uint32(paquete, nro_pagina);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_alloc(int fd, uint32_t jid, uint32_t tamanio) {
    t_paquete* paquete = paquete_crear(SYS_ALLOC);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, tamanio);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_free(int fd, uint32_t jid, uint32_t direccion_logica) {
    t_paquete* paquete = paquete_crear(SYS_FREE);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, direccion_logica);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_load_batch(int fd, uint32_t jid, t_contexto* ctx, char* nombre_archivo,
                          uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_paquete* paquete = paquete_crear(SYS_LOAD_BATCH);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_string(paquete, nombre_archivo != NULL ? nombre_archivo : "");
    paquete_agregar_uint32(paquete, tamanio_total);
    paquete_agregar_rangos(paquete, cant_rangos, rangos);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_label(int fd, uint32_t jid, t_contexto* ctx, uint32_t tamanio_total,
                     uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_paquete* paquete = paquete_crear(SYS_LABEL);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_uint32(paquete, tamanio_total);
    paquete_agregar_rangos(paquete, cant_rangos, rangos);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_report(int fd, uint32_t jid, t_contexto* ctx, uint32_t tamanio_total,
                      uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_paquete* paquete = paquete_crear(SYS_REPORT);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_uint32(paquete, tamanio_total);
    paquete_agregar_rangos(paquete, cant_rangos, rangos);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

// ------------------------- Helpers Planificador <-> Placa (CC2 y CC3) -------------------------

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

int enviar_reservar_memoria(int fd, uint32_t jid, uint32_t tamanio) {
    t_paquete* paquete = paquete_crear(RESERVAR_MEMORIA);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, tamanio);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_respuesta_alloc(int fd, uint32_t direccion_logica) {
    t_paquete* paquete = paquete_crear(RESPUESTA_ALLOC);
    paquete_agregar_uint32(paquete, direccion_logica);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int recibir_respuesta_alloc(int fd, uint32_t* direccion_logica_out) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    int resultado = -1;
    if (paquete->codigo_operacion == RESPUESTA_ALLOC) {
        *direccion_logica_out = buffer_leer_uint32(paquete->buffer);
        resultado = 0;
    } else if (paquete->codigo_operacion == RESPUESTA_ERROR) {
        resultado = -2;
    }
    paquete_destruir(paquete);
    return resultado;
}

int enviar_liberar_memoria(int fd, uint32_t jid, uint32_t direccion_logica) {
    t_paquete* paquete = paquete_crear(LIBERAR_MEMORIA);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, direccion_logica);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_cargar_pagina(int fd, uint32_t jid, uint32_t nro_pagina) {
    t_paquete* paquete = paquete_crear(CARGAR_PAGINA);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, nro_pagina);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_escribir_memoria(int fd, uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, const void* bytes) {
    t_paquete* paquete = paquete_crear(ESCRIBIR_MEMORIA);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, dir_fisica);
    paquete_agregar_uint32(paquete, tamanio);
    if (tamanio > 0 && bytes != NULL) {
        paquete_agregar(paquete, (void*) bytes, tamanio);
    }
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_leer_memoria(int fd, uint32_t jid, uint32_t dir_fisica, uint32_t tamanio) {
    t_paquete* paquete = paquete_crear(LEER_MEMORIA);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_uint32(paquete, dir_fisica);
    paquete_agregar_uint32(paquete, tamanio);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int recibir_respuesta_lectura(int fd, void* destino, uint32_t tamanio_esperado) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    if (paquete->codigo_operacion != RESPUESTA_LECTURA) {
        paquete_destruir(paquete);
        return -1;
    }
    uint32_t tam = buffer_leer_uint32(paquete->buffer);
    if (tam != tamanio_esperado) {
        paquete_destruir(paquete);
        return -1;
    }
    if (tam > 0 && destino != NULL) {
        buffer_leer(paquete->buffer, destino, tam);
    }
    paquete_destruir(paquete);
    return 0;
}

int enviar_deslockear_paginas(int fd, uint32_t jid) {
    t_paquete* paquete = paquete_crear(DESLOCKEAR_PAGINAS);
    paquete_agregar_uint32(paquete, jid);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}
// ------------------------- Checkpoints: Core -> Planificador -------------------------

static int enviar_sys_checkpoint_con_rangos(int fd, t_cod_op tipo, uint32_t jid, t_contexto* ctx,
                                            char* nombre, uint32_t tamanio_total,
                                            uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_paquete* paquete = paquete_crear(tipo);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_string(paquete, nombre != NULL ? nombre : "");
    paquete_agregar_uint32(paquete, tamanio_total);
    paquete_agregar_rangos(paquete, cant_rangos, rangos);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_sys_save_checkpoint(int fd, uint32_t jid, t_contexto* ctx, char* nombre,
                               uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos) {
    return enviar_sys_checkpoint_con_rangos(fd, SYS_SAVE_CHECKPOINT, jid, ctx, nombre,
                                            tamanio_total, cant_rangos, rangos);
}

int enviar_sys_load_checkpoint(int fd, uint32_t jid, t_contexto* ctx, char* nombre,
                               uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos) {
    return enviar_sys_checkpoint_con_rangos(fd, SYS_LOAD_CHECKPOINT, jid, ctx, nombre,
                                            tamanio_total, cant_rangos, rangos);
}

int enviar_sys_delete_checkpoint(int fd, uint32_t jid, t_contexto* ctx, char* nombre) {
    t_paquete* paquete = paquete_crear(SYS_DELETE_CHECKPOINT);
    paquete_agregar_uint32(paquete, jid);
    paquete_agregar_contexto(paquete, ctx);
    paquete_agregar_string(paquete, nombre != NULL ? nombre : "");
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

t_sys_checkpoint* recibir_sys_checkpoint(t_paquete* paquete) {
    t_cod_op tipo = paquete->codigo_operacion;
    if (tipo != SYS_SAVE_CHECKPOINT && tipo != SYS_LOAD_CHECKPOINT && tipo != SYS_DELETE_CHECKPOINT) {
        return NULL;
    }
    t_sys_checkpoint* syscall = calloc(1, sizeof(t_sys_checkpoint));
    syscall->tipo = tipo;
    syscall->jid = buffer_leer_uint32(paquete->buffer);
    buffer_leer_contexto(paquete->buffer, &syscall->ctx);
    syscall->nombre = buffer_leer_string(paquete->buffer);
    if (tipo != SYS_DELETE_CHECKPOINT) {
        syscall->tamanio_total = buffer_leer_uint32(paquete->buffer);
        syscall->rangos = buffer_leer_rangos(paquete->buffer, &syscall->cant_rangos);
    }
    return syscall;
}

void sys_checkpoint_destruir(t_sys_checkpoint* syscall) {
    if (syscall == NULL) {
        return;
    }
    free(syscall->nombre);
    free(syscall->rangos);
    free(syscall);
}

// ------------------------- Checkpoints: Planificador <-> Storage -------------------------

static int enviar_solo_nombre(int fd, t_cod_op tipo, char* nombre) {
    t_paquete* paquete = paquete_crear(tipo);
    paquete_agregar_string(paquete, nombre != NULL ? nombre : "");
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_storage_save(int fd, char* nombre, uint32_t tamanio, const void* contenido) {
    t_paquete* paquete = paquete_crear(STORAGE_SAVE);
    paquete_agregar_string(paquete, nombre != NULL ? nombre : "");
    paquete_agregar_uint32(paquete, tamanio);
    if (tamanio > 0 && contenido != NULL) {
        paquete_agregar(paquete, (void*) contenido, tamanio);
    }
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_storage_load(int fd, char* nombre) {
    return enviar_solo_nombre(fd, STORAGE_LOAD, nombre);
}

int enviar_storage_delete(int fd, char* nombre) {
    return enviar_solo_nombre(fd, STORAGE_DELETE, nombre);
}

t_pedido_storage* recibir_pedido_storage(t_paquete* paquete) {
    t_cod_op tipo = paquete->codigo_operacion;
    if (tipo != STORAGE_SAVE && tipo != STORAGE_LOAD && tipo != STORAGE_DELETE) {
        return NULL;
    }
    t_pedido_storage* pedido = calloc(1, sizeof(t_pedido_storage));
    pedido->tipo = tipo;
    pedido->nombre = buffer_leer_string(paquete->buffer);
    if (tipo == STORAGE_SAVE) {
        pedido->tamanio = buffer_leer_uint32(paquete->buffer);
        if (pedido->tamanio > 0) {
            pedido->contenido = malloc(pedido->tamanio);
            buffer_leer(paquete->buffer, pedido->contenido, pedido->tamanio);
        }
    }
    return pedido;
}

void pedido_storage_destruir(t_pedido_storage* pedido) {
    if (pedido == NULL) {
        return;
    }
    free(pedido->nombre);
    free(pedido->contenido);
    free(pedido);
}

int enviar_storage_contenido(int fd, uint32_t tamanio, const void* contenido) {
    t_paquete* paquete = paquete_crear(STORAGE_CONTENIDO);
    paquete_agregar_uint32(paquete, tamanio);
    if (tamanio > 0 && contenido != NULL) {
        paquete_agregar(paquete, (void*) contenido, tamanio);
    }
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int enviar_respuesta_storage(int fd, t_cod_op respuesta) {
    t_paquete* paquete = paquete_crear(respuesta);
    int r = paquete_enviar(paquete, fd);
    paquete_destruir(paquete);
    return r;
}

int recibir_respuesta_storage(int fd, uint32_t* tamanio_out, void** contenido_out) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd, &paquete) != RECEPCION_OK) {
        return -1;
    }
    int cod_op = (int) paquete->codigo_operacion;
    switch (cod_op) {
    case STORAGE_CONTENIDO: {
        uint32_t tamanio = buffer_leer_uint32(paquete->buffer);
        void* contenido = NULL;
        if (tamanio > 0) {
            contenido = malloc(tamanio);
            buffer_leer(paquete->buffer, contenido, tamanio);
        }
        if (tamanio_out != NULL) {
            *tamanio_out = tamanio;
        }
        if (contenido_out != NULL) {
            *contenido_out = contenido;
        } else {
            free(contenido);
        }
        break;
    }
    case RESPUESTA_OK:
    case STORAGE_SIN_ESPACIO:
    case STORAGE_DIRECTORIO_LLENO:
    case STORAGE_INEXISTENTE:
        break;
    default:
        cod_op = -1;
        break;
    }
    paquete_destruir(paquete);
    return cod_op;
}
