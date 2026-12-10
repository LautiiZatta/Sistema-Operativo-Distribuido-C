#include "blocks.h"
#include "inicializar.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <commons/string.h>

static char* obtener_path_bloques(void) {
    return string_from_format("%s/bloques.dat", config->path_storage);
}

void inicializar_storage_bloques(void) {
    char* path = obtener_path_bloques();
    FILE* archivo = fopen(path, "ab+");
    if (archivo == NULL) {
        log_error(logger, "No se pudo crear/abrir el archivo de bloques en %s", path);
        free(path);
        exit(EXIT_FAILURE);
    }

    fseek(archivo, 0, SEEK_END);
    long tamanio_actual = ftell(archivo);
    long tamanio_esperado = (long) config->cant_bloques * config->tam_bloque;

    if (tamanio_actual < tamanio_esperado) {
        void* buffer_cero = calloc(1, config->tam_bloque);
        for (int i = 0; i < config->cant_bloques; i++) {
            fwrite(buffer_cero, config->tam_bloque, 1, archivo);
        }
        free(buffer_cero);
        log_info(logger, "Archivo de bloques inicializado. Tamanio: %ld bytes", tamanio_esperado);
    }

    fclose(archivo);
    free(path);
}

static void io_leer(int nro_bloque, void* buffer) {
    char* path = obtener_path_bloques();
    FILE* archivo = fopen(path, "rb");
    if (archivo != NULL) {
        fseek(archivo, (long) nro_bloque * config->tam_bloque, SEEK_SET);
        size_t leidos = fread(buffer, config->tam_bloque, 1, archivo);
        (void) leidos;
        fclose(archivo);
    }
    free(path);
}

static void io_escribir(int nro_bloque, void* buffer) {
    char* path = obtener_path_bloques();
    FILE* archivo = fopen(path, "rb+");
    if (archivo != NULL) {
        fseek(archivo, (long) nro_bloque * config->tam_bloque, SEEK_SET);
        fwrite(buffer, config->tam_bloque, 1, archivo);
        fclose(archivo);
    }
    free(path);
}

void leer_bloque_raw(int nro_bloque, void* buffer) {
    io_leer(nro_bloque, buffer);
}

void escribir_bloque_raw(int nro_bloque, void* buffer) {
    io_escribir(nro_bloque, buffer);
}

void leer_bloque(int nro_bloque, void* buffer) {
    usleep(config->retardo_acceso_bloque * 1000);
    io_leer(nro_bloque, buffer);
}

void escribir_bloque(int nro_bloque, void* buffer) {
    usleep(config->retardo_acceso_bloque * 1000);
    io_escribir(nro_bloque, buffer);
}
