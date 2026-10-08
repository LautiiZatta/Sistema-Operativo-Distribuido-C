#ifndef PLANIFICADOR_CONFIG_H_
#define PLANIFICADOR_CONFIG_H_

#include "estructuras.h"

/**
 * @file config.h
 * @brief Parseo y validación del archivo de configuración del Planificador.
 */

void config_leer(char* ruta_config);
void config_validar(void);

#endif /* PLANIFICADOR_CONFIG_H_ */