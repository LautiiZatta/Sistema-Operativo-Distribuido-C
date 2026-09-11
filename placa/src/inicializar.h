#ifndef PLACA_INICIALIZAR_H_
#define PLACA_INICIALIZAR_H_

#include <commons/log.h>

/**
 * @struct t_config_placa
 * @brief Configuración de la Placa para CC1. Los parámetros de memoria
 *        (TAM_MEMORIA, TAM_PAGINA, etc.) se agregan a partir de CC3.
 */
typedef struct {
    char* puerto_escucha;
    char* log_level;
} t_config_placa;

extern t_log* logger;
extern t_config_placa* config;

void inicializar(char* ruta_config);
void finalizar(void);

#endif /* PLACA_INICIALIZAR_H_ */