#include "directory.h"
#include "superbloque.h"
#include "blocks.h"
#include "inicializar.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>

_Static_assert(sizeof(t_entrada_directorio) == 32, "La entrada de directorio debe ocupar 32 bytes");

uint32_t fs_dir_cant_entradas = 0;

static uint8_t* dir_region = NULL;
static t_entrada_directorio* entradas = NULL;

static uint32_t entradas_por_bloque(void) {
    return (uint32_t) config->tam_bloque / (uint32_t) sizeof(t_entrada_directorio);
}

static void reservar_memoria(void) {
    if (dir_region != NULL) return;
    dir_region = calloc(fs_dir_cant_bloques, config->tam_bloque);
    entradas = (t_entrada_directorio*) dir_region;
}

static void persistir_bloque_de(int idx) {
    uint32_t epb = entradas_por_bloque();
    uint32_t bloque_rel = (uint32_t) idx / epb;
    uint32_t bloque_abs = fs_dir_inicio + bloque_rel;
    escribir_bloque_raw((int) bloque_abs, dir_region + bloque_rel * (uint32_t) config->tam_bloque);
}

void directorio_calcular(void) {
    fs_dir_cant_entradas =
        (fs_dir_cant_bloques * (uint32_t) config->tam_bloque) / (uint32_t) sizeof(t_entrada_directorio);
}

void directorio_formatear(void) {
    reservar_memoria();
    memset(dir_region, 0, (size_t) fs_dir_cant_bloques * config->tam_bloque);
    for (uint32_t b = 0; b < fs_dir_cant_bloques; b++) {
        escribir_bloque_raw((int) (fs_dir_inicio + b), dir_region + b * (uint32_t) config->tam_bloque);
    }
    log_info(logger, "Directorio formateado: %u entradas libres", (unsigned) fs_dir_cant_entradas);
}

void directorio_cargar(void) {
    reservar_memoria();
    for (uint32_t b = 0; b < fs_dir_cant_bloques; b++) {
        leer_bloque_raw((int) (fs_dir_inicio + b), dir_region + b * (uint32_t) config->tam_bloque);
    }
}

int directorio_buscar(const char* nombre) {
    for (uint32_t i = 0; i < fs_dir_cant_entradas; i++) {
        if (entradas[i].estado == 1 && strncmp(entradas[i].nombre, nombre, DIR_NOMBRE_LEN - 1) == 0) {
            return (int) i;
        }
    }
    return -1;
}

int directorio_entrada_libre(void) {
    for (uint32_t i = 0; i < fs_dir_cant_entradas; i++) {
        if (entradas[i].estado == 0) {
            return (int) i;
        }
    }
    return -1;
}

t_entrada_directorio directorio_get(int idx) {
    return entradas[idx];
}

void directorio_set(int idx, t_entrada_directorio entrada) {
    usleep(config->retardo_acceso_bloque * 1000);
    entradas[idx] = entrada;
    persistir_bloque_de(idx);
}

void directorio_listar(void) {
    printf("== Directorio (%u entradas) ==\n", (unsigned) fs_dir_cant_entradas);
    printf("  %-4s %-23s %-10s %-12s\n", "IDX", "NOMBRE", "TAMANIO", "BLOQUE_INI");
    uint32_t ocupadas = 0;
    for (uint32_t i = 0; i < fs_dir_cant_entradas; i++) {
        if (entradas[i].estado == 1) {
            printf("  %-4u %-23s %-10u 0x%08X\n",
                   (unsigned) i, entradas[i].nombre,
                   (unsigned) entradas[i].tamanio, (unsigned) entradas[i].bloque_inicial);
            ocupadas++;
        }
    }
    if (ocupadas == 0) printf("  (sin checkpoints)\n");
}

void directorio_finalizar(void) {
    if (dir_region != NULL) {
        free(dir_region);
        dir_region = NULL;
        entradas = NULL;
    }
}
