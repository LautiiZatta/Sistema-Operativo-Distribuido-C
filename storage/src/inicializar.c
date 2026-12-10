#include "inicializar.h"

#include <commons/config.h>
#include <commons/string.h>

#include <stdlib.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/types.h>

t_log* logger = NULL;
t_config_storage* config = NULL;

static t_config* config_commons = NULL;

static char* leer_clave_obligatoria(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
    return string_duplicate(config_get_string_value(config_commons, clave));
}

static int leer_clave_obligatoria_int(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
    return config_get_int_value(config_commons, clave);
}

void inicializar(char* ruta_config) {
    config_commons = config_create(ruta_config);
    if (config_commons == NULL) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    config = malloc(sizeof(t_config_storage));
    config->puerto_escucha        = leer_clave_obligatoria("PUERTO_ESCUCHA");
    config->log_level             = leer_clave_obligatoria("LOG_LEVEL");
    config->path_storage          = leer_clave_obligatoria("PATH_STORAGE");
    config->cant_bloques          = leer_clave_obligatoria_int("CANT_BLOQUES");
    config->tam_bloque            = leer_clave_obligatoria_int("TAM_BLOQUE");
    config->bloques_directorio    = leer_clave_obligatoria_int("BLOQUES_DIRECTORIO");
    config->retardo_acceso_bloque = leer_clave_obligatoria_int("RETARDO_ACCESO_BLOQUE");
    config->retardo_commit        = leer_clave_obligatoria_int("RETARDO_COMMIT");

    int tb = config->tam_bloque;
    if (tb < 32 || (tb & (tb - 1)) != 0) {
        fprintf(stderr, "TAM_BLOQUE inválido: %d (debe ser potencia de 2, desde 32)\n", tb);
        exit(EXIT_FAILURE);
    }

    t_log_level nivel = log_level_from_string(config->log_level);
    if (((int) nivel) == -1) {
        fprintf(stderr, "LOG_LEVEL inválido: %s\n", config->log_level);
        exit(EXIT_FAILURE);
    }

    logger = log_create("storage.log", "STORAGE", true, nivel);
    if (logger == NULL) {
        fprintf(stderr, "No se pudo crear el logger\n");
        exit(EXIT_FAILURE);
    }

    // Crear directorio de storage 
    mkdir(config->path_storage, 0777);

    log_info(logger, "Storage inicializado correctamente.");
}

void finalizar(void) {
    if (logger != NULL) {
        log_destroy(logger);
    }
    if (config != NULL) {
        free(config->puerto_escucha);
        free(config->log_level);
        free(config->path_storage);
        free(config);
    }
    if (config_commons != NULL) {
        config_destroy(config_commons);
    }
}