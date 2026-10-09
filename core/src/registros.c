#include "registros.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/**
 * Tabla nombre -> offset del campo dentro de t_contexto. Usar offsetof evita
 * un switch gigante y mantiene el orden fijo de la struct en un solo lugar.
 */
typedef struct {
    const char* nombre;
    size_t offset;
} t_entrada_registro;

static const t_entrada_registro TABLA_REGISTROS[] = {
    { "PC", offsetof(t_contexto, PC) },
    { "P0", offsetof(t_contexto, P0) },
    { "P1", offsetof(t_contexto, P1) },
    { "P2", offsetof(t_contexto, P2) },
    { "P3", offsetof(t_contexto, P3) },
    { "P4", offsetof(t_contexto, P4) },
    { "P5", offsetof(t_contexto, P5) },
    { "AX", offsetof(t_contexto, AX) },
    { "BX", offsetof(t_contexto, BX) },
    { "CX", offsetof(t_contexto, CX) },
    { "DX", offsetof(t_contexto, DX) },
    { "E1", offsetof(t_contexto, E1) },
    { "E2", offsetof(t_contexto, E2) },
    { "E3", offsetof(t_contexto, E3) },
};

#define CANT_REGISTROS (sizeof(TABLA_REGISTROS) / sizeof(TABLA_REGISTROS[0]))

uint32_t* registro_por_nombre(t_contexto* ctx, const char* nombre) {
    if (ctx == NULL || nombre == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < CANT_REGISTROS; i++) {
        if (strcmp(TABLA_REGISTROS[i].nombre, nombre) == 0) {
            return (uint32_t*) ((uint8_t*) ctx + TABLA_REGISTROS[i].offset);
        }
    }
    return NULL;
}

uint32_t valor_operando(t_contexto* ctx, const char* operando) {
    uint32_t* registro = registro_por_nombre(ctx, operando);
    if (registro != NULL) {
        return *registro;
    }
    return operando != NULL ? (uint32_t) strtoul(operando, NULL, 10) : 0;
}
