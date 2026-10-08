#include "config.h"
#include "estructuras.h"
#include "inicializar.h"

#include <commons/config.h>
#include <commons/string.h>

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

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

void config_leer(char* ruta_config) {
    config_commons = config_create(ruta_config);
    if (config_commons == NULL) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    // Config ya fue parcialmente inicializada en inicializar.c
    // Completamos con los campos de CP2
    config->algoritmo = leer_clave_obligatoria("ALGORITMO_PLANIFICACION");
    config->rr_quantum = leer_clave_int_obligatoria("RR_QUANTUM");

    // Validar algoritmo
    if (strcmp(config->algoritmo, "FIFO") != 0 && strcmp(config->algoritmo, "RR") != 0) {
        fprintf(stderr, "ALGORITMO_PLANIFICACION inválido: %s (debe ser FIFO o RR)\n", config->algoritmo);
        exit(EXIT_FAILURE);
    }

    if (strcmp(config->algoritmo, "RR") == 0 && config->rr_quantum <= 0) {
        fprintf(stderr, "RR_QUANTUM debe ser > 0 para algoritmo RR\n");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Configuración cargada: Algoritmo=%s, RR_QUANTUM=%d", config->algoritmo, config->rr_quantum);
}

void config_validar(void) {
    // Validaciones adicionales si se requieren
    (void)config; // evitar warning unused
}