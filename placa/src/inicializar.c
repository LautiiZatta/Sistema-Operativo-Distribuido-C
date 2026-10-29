#include "inicializar.h"

#include <commons/config.h>
#include <commons/string.h>

#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

t_log* logger = NULL;
t_config_placa* config = NULL;

static t_config* config_commons = NULL;

static void verificar_clave(char* clave) {
    if (!config_has_property(config_commons, clave)) {
        fprintf(stderr, "Falta la clave obligatoria '%s' en el archivo de configuración\n", clave);
        exit(EXIT_FAILURE);
    }
}

static char* leer_clave_obligatoria(char* clave) {
    verificar_clave(clave);
    return string_duplicate(config_get_string_value(config_commons, clave));
}

static uint32_t leer_numero_obligatorio(char* clave) {
    verificar_clave(clave);
    return (uint32_t) config_get_int_value(config_commons, clave);
}

static bool es_potencia_de_2(uint32_t n) {
    return n != 0 && (n & (n - 1)) == 0;
}

void inicializar(char* ruta_config) {
    config_commons = config_create(ruta_config);
    if (config_commons == NULL) {
        fprintf(stderr, "No se pudo abrir el archivo de configuración: %s\n", ruta_config);
        exit(EXIT_FAILURE);
    }

    config = malloc(sizeof(t_config_placa));
    config->puerto_escucha      = leer_clave_obligatoria("PUERTO_ESCUCHA");
    config->log_level           = leer_clave_obligatoria("LOG_LEVEL");
    config->tam_memoria         = leer_numero_obligatorio("TAM_MEMORIA");
    config->tam_pagina          = leer_numero_obligatorio("TAM_PAGINA");
    config->retardo_memoria     = leer_numero_obligatorio("RETARDO_MEMORIA");
    config->algoritmo_reemplazo = leer_clave_obligatoria("ALGORITMO_REEMPLAZO");
    config->path_instrucciones  = leer_clave_obligatoria("PATH_INSTRUCCIONES");
    config->path_offload        = leer_clave_obligatoria("PATH_OFFLOAD");
    config->tam_offload         = leer_numero_obligatorio("TAM_OFFLOAD");
    config->retardo_offload     = leer_numero_obligatorio("RETARDO_OFFLOAD");

    t_log_level nivel = log_level_from_string(config->log_level);
    if (((int) nivel) == -1) {
        fprintf(stderr, "LOG_LEVEL inválido: %s\n", config->log_level);
        exit(EXIT_FAILURE);
    }

    if (!es_potencia_de_2(config->tam_memoria) || !es_potencia_de_2(config->tam_pagina)
        || config->tam_pagina > config->tam_memoria) {
        fprintf(stderr, "TAM_MEMORIA y TAM_PAGINA tienen que ser potencias de 2 (y la página menor a la memoria)\n");
        exit(EXIT_FAILURE);
    }

    if (strcmp(config->algoritmo_reemplazo, "LRU") != 0 && strcmp(config->algoritmo_reemplazo, "CLOCK-M") != 0) {
        fprintf(stderr, "ALGORITMO_REEMPLAZO inválido: %s (LRU o CLOCK-M)\n", config->algoritmo_reemplazo);
        exit(EXIT_FAILURE);
    }

    logger = log_create("placa.log", "PLACA", true, nivel);
    if (logger == NULL) {
        fprintf(stderr, "No se pudo crear el logger (¿el directorio de destino existe?)\n");
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Placa inicializada (LOG_LEVEL=%s, memoria=%u, página=%u, reemplazo=%s)",
             config->log_level, config->tam_memoria, config->tam_pagina, config->algoritmo_reemplazo);
}

void finalizar(void) {
    if (logger != NULL) {
        log_destroy(logger);
    }
    if (config != NULL) {
        free(config->puerto_escucha);
        free(config->log_level);
        free(config->algoritmo_reemplazo);
        free(config->path_instrucciones);
        free(config->path_offload);
        free(config);
    }
    if (config_commons != NULL) {
        config_destroy(config_commons);
    }
}
