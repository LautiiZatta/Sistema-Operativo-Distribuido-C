#ifndef PLACA_INICIALIZAR_H_
#define PLACA_INICIALIZAR_H_

#include <commons/log.h>

#include <stdint.h>

/**
 * @struct t_config_placa
 * @brief Configuración de la Placa.
 */
typedef struct {
    char* puerto_escucha;
    char* log_level;
    uint32_t tam_memoria;
    uint32_t tam_pagina;
    uint32_t retardo_memoria;      //!< ms
    char* algoritmo_reemplazo;     //!< "LRU" o "CLOCK-M"
    char* path_instrucciones;
    char* path_offload;
    uint32_t tam_offload;
    uint32_t retardo_offload;      //!< ms
} t_config_placa;

extern t_log* logger;
extern t_config_placa* config;

void inicializar(char* ruta_config);
void finalizar(void);

#endif /* PLACA_INICIALIZAR_H_ */
