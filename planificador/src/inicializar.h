#ifndef PLANIFICADOR_INICIALIZAR_H_
#define PLANIFICADOR_INICIALIZAR_H_

#include <commons/log.h>

/**
 * @struct t_config_planificador
 * @brief Configuración del Planificador para CC1 (arranque de servidor +
 *        conexiones salientes a Placa y Storage).
 *        CC2 agrega: algoritmo, rr_quantum.
 */
typedef struct {
    char* puerto_escucha;      //!< Servidor para los Cores.
    char* ip_placa;
    char* puerto_placa;
    char* ip_storage;
    char* puerto_storage;
    char* log_level;
    char* path_job_inicial;    //!< 2do parámetro de ejecución. Se usa desde CC2.
    // CC2
    char* algoritmo;           // "FIFO" | "RR"
    int rr_quantum;            // ms (solo si RR)
} t_config_planificador;

extern t_log* logger;
extern t_config_planificador* config;

void inicializar(char* ruta_config, char* path_job_inicial);
void finalizar(void);

#endif /* PLANIFICADOR_INICIALIZAR_H_ */