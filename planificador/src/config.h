#ifndef PLANIFICADOR_CONFIG_H_
#define PLANIFICADOR_CONFIG_H_

#include "estructuras.h"

/**
 * @file config.h
 * @brief Parseo, validación e inicialización completa del archivo de configuración.
 */

void config_inicializar(char* ruta_config, char* path_job_inicial);
void config_finalizar(void);

#endif /* PLANIFICADOR_CONFIG_H_ */