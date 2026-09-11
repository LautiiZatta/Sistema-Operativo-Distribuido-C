#ifndef CORE_INICIALIZAR_H_
#define CORE_INICIALIZAR_H_

#include <commons/log.h>

/**
 * @struct t_config_core
 * @brief Configuración del Core para CC1 (sólo lo necesario para conectarse).
 *        Todos los valores se guardan como string ya duplicado del t_config.
 */
typedef struct {
    char* identificador;         //!< 2do parámetro de ejecución; identifica al Core.
    char* log_level;
    char* ip_planificador;
    char* puerto_planificador;
    char* ip_placa;
    char* puerto_placa;
} t_config_core;

extern t_log* logger;
extern t_config_core* config;

/**
 * @brief Carga y valida el config, crea el logger (archivo core_<id>.log).
 *        Aborta el proceso si falta una clave obligatoria o el archivo no existe.
 */
void inicializar(char* ruta_config, char* identificador);

/** Libera logger y config. Llamar antes de terminar. */
void finalizar(void);

#endif /* CORE_INICIALIZAR_H_ */
