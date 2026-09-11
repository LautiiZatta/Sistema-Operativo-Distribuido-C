#include "inicializar.h"

#include <commons/config.h>
#include <commons/string.h>

#include <stdlib.h>
#include <stdio.h>

t_log* logger = NULL;
t_config_core* config = NULL;

static t_config* config_commons = NULL;

static char* leer_clave_obligatoria(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
    return string_duplicate(config_get_string_value(config_commons, clave));
}

void inicializar(char* ruta_config, char* identificador) {
    config_commons = config_create(ruta_config);
    if (config_commons == NULL) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    config = malloc(sizeof(t_config_core));
    config->identificador       = string_duplicate(identificador);
    config->log_level           = leer_clave_obligatoria("LOG_LEVEL");
    config->ip_planificador     = leer_clave_obligatoria("IP_PLANIFICADOR");
    config->puerto_planificador = leer_clave_obligatoria("PUERTO_PLANIFICADOR");
    config->ip_placa            = leer_clave_obligatoria("IP_PLACA");
    config->puerto_placa        = leer_clave_obligatoria("PUERTO_PLACA");

    t_log_level nivel = log_level_from_string(config->log_level);
    if (((int) nivel) == -1) {
        fprintf(stderr, "LOG_LEVEL inválido: %s\n", config->log_level);
        exit(EXIT_FAILURE);
    }

    char* nombre_log = string_from_format("core_%s.log", identificador);
    logger = log_create(nombre_log, "CORE", true, nivel);
    free(nombre_log);
    if (logger == NULL) {
        fprintf(stderr, "No se pudo crear el logger (¿el directorio de destino existe?)\n");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Core '%s' inicializado (LOG_LEVEL=%s)", config->identificador, config->log_level);
}

void finalizar(void) {
    if (logger != NULL) {
        log_destroy(logger);
    }
    if (config != NULL) {
        free(config->identificador);
        free(config->log_level);
        free(config->ip_planificador);
        free(config->puerto_planificador);
        free(config->ip_placa);
        free(config->puerto_placa);
        free(config);
    }
    if (config_commons != NULL) {
        config_destroy(config_commons);
    }
}
