#include "fat.h"
#include "superbloque.h"
#include "blocks.h"
#include "inicializar.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/*
 * La FAT se mantiene en memoria como la region completa del volumen
 * (fs_fat_cant_bloques * tam_bloque), de modo que persistir bloque a bloque
 * nunca lea fuera del buffer. Las primeras `cant_bloques` entradas son validas.
 */
static uint8_t* fat_region = NULL;
static uint32_t* fat = NULL;
static uint32_t cant_entradas = 0;

static uint32_t entradas_por_bloque(void) {
    return (uint32_t) config->tam_bloque / (uint32_t) sizeof(uint32_t);
}

static void persistir_bloque_de(uint32_t entrada) {
    uint32_t epb = entradas_por_bloque();
    uint32_t bloque_rel = entrada / epb;
    uint32_t bloque_abs = fs_fat_inicio + bloque_rel;
    escribir_bloque_raw((int) bloque_abs, fat_region + bloque_rel * (uint32_t) config->tam_bloque);
}

static void reservar_memoria(void) {
    if (fat_region != NULL) return;
    cant_entradas = (uint32_t) config->cant_bloques;
    fat_region = calloc(fs_fat_cant_bloques, config->tam_bloque);
    fat = (uint32_t*) fat_region;
}

void fat_formatear(void) {
    reservar_memoria();

    for (uint32_t i = 0; i < cant_entradas; i++) {
        if (i < fs_datos_inicio) {
            fat[i] = FAT_RESERVADO;
        } else {
            fat[i] = FAT_LIBRE;
        }
    }

    for (uint32_t b = 0; b < fs_fat_cant_bloques; b++) {
        escribir_bloque_raw((int) (fs_fat_inicio + b), fat_region + b * (uint32_t) config->tam_bloque);
    }
    log_info(logger, "FAT formateada: %u entradas (%u reservadas, %u de datos)",
             (unsigned) cant_entradas, (unsigned) fs_datos_inicio,
             (unsigned) (cant_entradas - fs_datos_inicio));
}

void fat_cargar(void) {
    reservar_memoria();
    for (uint32_t b = 0; b < fs_fat_cant_bloques; b++) {
        leer_bloque_raw((int) (fs_fat_inicio + b), fat_region + b * (uint32_t) config->tam_bloque);
    }
}

uint32_t fat_get(uint32_t entrada) {
    usleep(config->retardo_acceso_bloque * 1000);
    uint32_t valor = fat[entrada];
    log_info(logger, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", (unsigned) entrada, (unsigned) valor);
    return valor & FAT_MASCARA;
}

void fat_set(uint32_t entrada, uint32_t valor) {
    usleep(config->retardo_acceso_bloque * 1000);
    fat[entrada] = valor;
    log_info(logger, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", (unsigned) entrada, (unsigned) valor);
    persistir_bloque_de(entrada);
}

uint32_t fat_peek(uint32_t entrada) {
    return fat[entrada] & FAT_MASCARA;
}

int fat_asignar_libres(uint32_t cantidad, uint32_t* destino) {
    uint32_t encontrados = 0;
    for (uint32_t i = fs_datos_inicio; i < cant_entradas && encontrados < cantidad; i++) {
        if ((fat[i] & FAT_MASCARA) == FAT_LIBRE) {
            destino[encontrados++] = i;
        }
    }
    return encontrados == cantidad ? 0 : -1;
}

uint32_t fat_bloques_libres(void) {
    uint32_t libres = 0;
    for (uint32_t i = fs_datos_inicio; i < cant_entradas; i++) {
        if ((fat[i] & FAT_MASCARA) == FAT_LIBRE) libres++;
    }
    return libres;
}

void fat_finalizar(void) {
    if (fat_region != NULL) {
        free(fat_region);
        fat_region = NULL;
        fat = NULL;
    }
}
