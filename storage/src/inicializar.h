#ifndef STORAGE_INICIALIZAR_H_
#define STORAGE_INICIALIZAR_H_

#include <commons/log.h>

/**
 * @struct t_config_storage
 * @brief Configuración del Storage para CC1. Los parámetros del filesystem
 *        (PATH_STORAGE, CANT_BLOQUES, TAM_BLOQUE, etc.) se agregan desde CC3/CC4.
 */
typedef struct {
    char* puerto_escucha;
    char* log_level;
} t_config_storage;

extern t_log* logger;
extern t_config_storage* config;

void inicializar(char* ruta_config);
void finalizar(void);

#endif /* STORAGE_INICIALIZAR_H_ */
