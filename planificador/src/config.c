#include "config.h"

#include <commons/config.h>
#include <commons/string.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

t_log* logger = NULL;
t_planif_config* config = NULL;

static t_config* config_commons = NULL;

static char* leer_clave_obligatoria(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
    return string_duplicate(config_get_string_value(config_commons, clave));
}

static int leer_clave_int_obligatoria(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
    return config_get_int_value(config_commons, clave);
}

void config_inicializar(char* ruta_config, char* path_job_inicial) {
    config_commons = config_create(ruta_config);
    if (config_commons == NULL) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    config = malloc(sizeof(t_planif_config));
    config->puerto_escucha   = leer_clave_obligatoria("PUERTO_ESCUCHA");
    config->ip_placa         = leer_clave_obligatoria("IP_PLACA");
    config->puerto_placa     = leer_clave_obligatoria("PUERTO_PLACA");
    config->ip_storage       = leer_clave_obligatoria("IP_STORAGE");
    config->puerto_storage   = leer_clave_obligatoria("PUERTO_STORAGE");
    config->log_level        = leer_clave_obligatoria("LOG_LEVEL");
    config->algoritmo        = leer_clave_obligatoria("ALGORITMO_PLANIFICACION");
    config->rr_quantum       = leer_clave_int_obligatoria("RR_QUANTUM");
    config->grado_multiprogramacion = leer_clave_int_obligatoria("GRADO_MULTIPROGRAMACION");

    // Validar algoritmo (HRRN queda fuera de CC2)
    if (strcmp(config->algoritmo, "FIFO") != 0 && strcmp(config->algoritmo, "RR") != 0) {
        fprintf(stderr, "ALGORITMO_PLANIFICACION inválido o no implementado: %s (debe ser FIFO o RR)\n", config->algoritmo);
        exit(EXIT_FAILURE);
    }

    if (strcmp(config->algoritmo, "RR") == 0 && config->rr_quantum <= 0) {
        fprintf(stderr, "RR_QUANTUM debe ser > 0 para algoritmo RR\n");
        exit(EXIT_FAILURE);
    }

    if (config->grado_multiprogramacion <= 0) {
        fprintf(stderr, "GRADO_MULTIPROGRAMACION debe ser > 0\n");
        exit(EXIT_FAILURE);
    }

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
    log_info(logger, "Job inicial: %s", path_job_inicial);
    log_info(logger, "Configuración cargada: Algoritmo=%s, RR_QUANTUM=%d, GRADO_MULTIPROGRAMACION=%d",
             config->algoritmo, config->rr_quantum, config->grado_multiprogramacion);
}

void config_finalizar(void) {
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
        free(config->algoritmo);
        free(config);
    }
    if (config_commons != NULL) {
        config_destroy(config_commons);
    }
}