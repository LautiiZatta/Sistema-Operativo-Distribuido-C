#include <utils/serializacion.h>
#include <utils/sockets.h>

#include <stdlib.h>
#include <string.h>

// ------------------------- t_buffer -------------------------

t_buffer* buffer_crear(void) {
    t_buffer* buffer = malloc(sizeof(t_buffer));
    buffer->size = 0;
    buffer->offset = 0;
    buffer->stream = NULL;
    return buffer;
}

void buffer_destruir(t_buffer* buffer) {
    if (buffer == NULL) {
        return;
    }
    free(buffer->stream);
    free(buffer);
}

void buffer_agregar(t_buffer* buffer, void* datos, uint32_t tam) {
    if (tam == 0) {
        return;
    }
    buffer->stream = realloc(buffer->stream, buffer->size + tam);
    memcpy((uint8_t*) buffer->stream + buffer->size, datos, tam);
    buffer->size += tam;
}

void buffer_agregar_uint32(t_buffer* buffer, uint32_t valor) {
    buffer_agregar(buffer, &valor, sizeof(uint32_t));
}

void buffer_agregar_uint8(t_buffer* buffer, uint8_t valor) {
    buffer_agregar(buffer, &valor, sizeof(uint8_t));
}

void buffer_agregar_string(t_buffer* buffer, char* str) {
    uint32_t largo = (uint32_t) strlen(str) + 1;  // incluye el '\0' (DA1)
    buffer_agregar_uint32(buffer, largo);
    buffer_agregar(buffer, str, largo);
}

void buffer_leer(t_buffer* buffer, void* destino, uint32_t tam) {
    if (tam == 0) {
        return;
    }
    memcpy(destino, (uint8_t*) buffer->stream + buffer->offset, tam);
    buffer->offset += tam;
}

uint32_t buffer_leer_uint32(t_buffer* buffer) {
    uint32_t valor;
    buffer_leer(buffer, &valor, sizeof(uint32_t));
    return valor;
}

uint8_t buffer_leer_uint8(t_buffer* buffer) {
    uint8_t valor;
    buffer_leer(buffer, &valor, sizeof(uint8_t));
    return valor;
}

char* buffer_leer_string(t_buffer* buffer) {
    uint32_t largo = buffer_leer_uint32(buffer);
    char* str = malloc(largo);
    buffer_leer(buffer, str, largo);
    return str;
}

// ------------------------- t_paquete -------------------------

t_paquete* paquete_crear(uint32_t codigo_operacion) {
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = codigo_operacion;
    paquete->buffer = buffer_crear();
    return paquete;
}

void paquete_destruir(t_paquete* paquete) {
    if (paquete == NULL) {
        return;
    }
    buffer_destruir(paquete->buffer);
    free(paquete);
}

void paquete_agregar(t_paquete* paquete, void* datos, uint32_t tam) {
    buffer_agregar(paquete->buffer, datos, tam);
}

void paquete_agregar_uint32(t_paquete* paquete, uint32_t valor) {
    buffer_agregar_uint32(paquete->buffer, valor);
}

void paquete_agregar_uint8(t_paquete* paquete, uint8_t valor) {
    buffer_agregar_uint8(paquete->buffer, valor);
}

void paquete_agregar_string(t_paquete* paquete, char* str) {
    buffer_agregar_string(paquete->buffer, str);
}

int paquete_enviar(t_paquete* paquete, int fd) {
    uint32_t size = paquete->buffer->size;
    uint32_t total = (uint32_t) (2 * sizeof(uint32_t)) + size;

    uint8_t* a_enviar = malloc(total);
    uint32_t desplazamiento = 0;

    memcpy(a_enviar + desplazamiento, &paquete->codigo_operacion, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);

    memcpy(a_enviar + desplazamiento, &size, sizeof(uint32_t));
    desplazamiento += sizeof(uint32_t);

    if (size > 0) {
        memcpy(a_enviar + desplazamiento, paquete->buffer->stream, size);
    }

    int resultado = enviar_bytes(fd, a_enviar, total);
    free(a_enviar);
    return resultado > 0 ? 0 : -1;
}

t_resultado_recepcion paquete_recibir(int fd, t_paquete** paquete_out) {
    *paquete_out = NULL;

    uint32_t codigo_operacion;
    int r = recibir_bytes(fd, &codigo_operacion, sizeof(uint32_t));
    if (r == 0) {
        return RECEPCION_DESCONEXION;
    }
    if (r < 0) {
        return RECEPCION_ERROR;
    }

    uint32_t size;
    r = recibir_bytes(fd, &size, sizeof(uint32_t));
    if (r == 0) {
        return RECEPCION_DESCONEXION;
    }
    if (r < 0) {
        return RECEPCION_ERROR;
    }

    t_buffer* buffer = buffer_crear();
    buffer->size = size;

    if (size > 0) {
        buffer->stream = malloc(size);
        r = recibir_bytes(fd, buffer->stream, size);
        if (r <= 0) {
            buffer_destruir(buffer);
            return r == 0 ? RECEPCION_DESCONEXION : RECEPCION_ERROR;
        }
    }

    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = codigo_operacion;
    paquete->buffer = buffer;

    *paquete_out = paquete;
    return RECEPCION_OK;
}
