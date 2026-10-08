#include "inicializar.h"
#include "config.h"

#include <commons/config.h>
#include <commons/string.h>

#include <stdlib.h>
#include <stdio.h>

t_log* logger = NULL;
t_config_planificador* config = NULL;

static t_config* config_commons = NULL;

static char* leer_clave_obligatoria(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
    return string_duplicate(config_get_string_value(config_commons, clave));
}

void inicializar(char* ruta_config, char* path_job_inicial) {
    config_commons = config_create(ruta_config);
    if (config_commons == NULL) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    config = malloc(sizeof(t_config_planificador));
    config->puerto_escucha   = leer_clave_obligatoria("PUERTO_ESCUCHA");
    config->ip_placa         = leer_clave_obligatoria("IP_PLACA");
    config->puerto_placa     = leer_clave_obligatoria("PUERTO_PLACA");
    config->ip_storage       = leer_clave_obligatoria("IP_STORAGE");
    config->puerto_storage   = leer_clave_obligatoria("PUERTO_STORAGE");
    config->log_level        = leer_clave_obligatoria("LOG_LEVEL");
    config->path_job_inicial = string_duplicate(path_job_inicial);

    // Inicializar campos CC2 en 0/NULL (se completan en config_leer)
    config->algoritmo = NULL;
    config->rr_quantum = 0;

    t_log_level nivel = log_level_from_string(config->log_level);
    if (((int) nivel) == -1) {
        fprintf(stderr, "LOG_LEVEL inválido: %s\n", config->log_level);
        exit(EXIT_FAILURE);
    }

    logger = log_create("planificador.log", "PLANIFICADOR", true, nivel);
    if (logger == NULL) {
        fprintf(stderr, "No se pudo crear el logger (¿el directorio de destino existe?)\n");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Planificador inicializado (LOG_LEVEL=%s)", config->log_level);
    log_info(logger, "Job inicial: %s", config->path_job_inicial);

    // Parsear config CC2
    config_leer(ruta_config);
}

void finalizar(void) {
    if (logger != NULL) {
        log_destroy(logger);
    }
    if (config != NULL) {
        free(config->puerto_escucha);
        free(config->ip_placa);
        free(config->puerto_placa);
        free(config->ip_storage);
        free(config->puerto_storage);
        free(config->log_level);
        free(config->path_job_inicial);
        free(config->algoritmo);
        free(config);
    }
    if (config_commons != NULL) {
        config_destroy(config_commons);
    }
}