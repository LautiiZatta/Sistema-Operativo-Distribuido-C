#include "superbloque.h"
#include "blocks.h"
#include "inicializar.h"

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

uint32_t fs_fat_inicio = 0;
uint32_t fs_fat_cant_bloques = 0;
uint32_t fs_dir_inicio = 0;
uint32_t fs_dir_cant_bloques = 0;
uint32_t fs_datos_inicio = 0;
uint32_t fs_datos_cant_bloques = 0;

void superbloque_calcular_layout(void) {
    uint32_t tam = (uint32_t) config->tam_bloque;
    uint32_t cant = (uint32_t) config->cant_bloques;
    uint32_t bytes_fat = cant * (uint32_t) sizeof(uint32_t);

    fs_fat_inicio = 1;
    fs_fat_cant_bloques = (bytes_fat + tam - 1) / tam;
    fs_dir_inicio = fs_fat_inicio + fs_fat_cant_bloques;
    fs_dir_cant_bloques = (uint32_t) config->bloques_directorio;
    fs_datos_inicio = fs_dir_inicio + fs_dir_cant_bloques;
    if (fs_datos_inicio >= cant) {
        log_error(logger, "Config invalido: el superbloque, la FAT y el directorio ocupan %u de %u bloques",
                  (unsigned) fs_datos_inicio, (unsigned) cant);
        exit(EXIT_FAILURE);
    }
    fs_datos_cant_bloques = cant - fs_datos_inicio;
}

bool superbloque_es_valido(void) {
    char* buffer = calloc(1, config->tam_bloque);
    leer_bloque_raw(0, buffer);
    bool valido = memcmp(buffer, FS_MAGIC, FS_MAGIC_LEN) == 0;
    free(buffer);
    return valido;
}

void superbloque_formatear(void) {
    char* buffer = calloc(1, config->tam_bloque);
    uint32_t tam = (uint32_t) config->tam_bloque;
    uint32_t cant = (uint32_t) config->cant_bloques;
    uint32_t dir = (uint32_t) config->bloques_directorio;

    uint32_t offset = 0;
    memcpy(buffer + offset, FS_MAGIC, FS_MAGIC_LEN);   offset += FS_MAGIC_LEN;
    memcpy(buffer + offset, &tam, sizeof(uint32_t));   offset += sizeof(uint32_t);
    memcpy(buffer + offset, &cant, sizeof(uint32_t));  offset += sizeof(uint32_t);
    memcpy(buffer + offset, &dir, sizeof(uint32_t));   offset += sizeof(uint32_t);

    escribir_bloque_raw(0, buffer);
    free(buffer);
    log_info(logger, "Superbloque formateado (magic %s, %u bloques de %u bytes)",
             FS_MAGIC, (unsigned) cant, (unsigned) tam);
}

void superbloque_cargar(void) {
    if (!superbloque_es_valido()) {
        log_error(logger, "Superbloque invalido: el magic no coincide con %s", FS_MAGIC);
        exit(EXIT_FAILURE);
    }

    uint8_t* buffer = calloc(1, config->tam_bloque);
    leer_bloque_raw(0, buffer);
    uint32_t tam = 0, cant = 0, dir = 0;
    memcpy(&tam, buffer + FS_MAGIC_LEN, sizeof(uint32_t));
    memcpy(&cant, buffer + FS_MAGIC_LEN + 4, sizeof(uint32_t));
    memcpy(&dir, buffer + FS_MAGIC_LEN + 8, sizeof(uint32_t));
    free(buffer);
    if (tam != (uint32_t) config->tam_bloque || cant != (uint32_t) config->cant_bloques
        || dir != (uint32_t) config->bloques_directorio) {
        log_error(logger, "El superbloque (%u bloques de %u bytes, %u de directorio) no coincide con el config",
                  (unsigned) cant, (unsigned) tam, (unsigned) dir);
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Superbloque cargado. FAT [%u..%u] Directorio [%u..%u] Datos [%u..%u]",
             (unsigned) fs_fat_inicio, (unsigned) (fs_fat_inicio + fs_fat_cant_bloques - 1),
             (unsigned) fs_dir_inicio, (unsigned) (fs_dir_inicio + fs_dir_cant_bloques - 1),
             (unsigned) fs_datos_inicio, (unsigned) (config->cant_bloques - 1));
}

void superbloque_imprimir(void) {
    char* buffer = calloc(1, config->tam_bloque);
    leer_bloque_raw(0, buffer);

    char magic[FS_MAGIC_LEN + 1];
    memcpy(magic, buffer, FS_MAGIC_LEN);
    magic[FS_MAGIC_LEN] = '\0';

    uint32_t tam = 0, cant = 0, dir = 0;
    memcpy(&tam, buffer + FS_MAGIC_LEN, sizeof(uint32_t));
    memcpy(&cant, buffer + FS_MAGIC_LEN + 4, sizeof(uint32_t));
    memcpy(&dir, buffer + FS_MAGIC_LEN + 8, sizeof(uint32_t));

    printf("== Superbloque ==\n");
    printf("  Magic:              %s\n", magic);
    printf("  Tam bloque:         %u bytes\n", (unsigned) tam);
    printf("  Cant bloques FS:    %u\n", (unsigned) cant);
    printf("  Bloques directorio: %u\n", (unsigned) dir);
    printf("  FAT:        bloques %u..%u\n", (unsigned) fs_fat_inicio,
           (unsigned) (fs_fat_inicio + fs_fat_cant_bloques - 1));
    printf("  Directorio: bloques %u..%u\n", (unsigned) fs_dir_inicio,
           (unsigned) (fs_dir_inicio + fs_dir_cant_bloques - 1));
    printf("  Datos:      bloques %u..%u\n", (unsigned) fs_datos_inicio,
           (unsigned) (config->cant_bloques - 1));

    free(buffer);
}
