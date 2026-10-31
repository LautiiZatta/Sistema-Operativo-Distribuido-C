#ifndef STORAGE_INICIALIZAR_H_
#define STORAGE_INICIALIZAR_H_

#include <commons/log.h>

typedef struct {
    char* puerto_escucha;
    char* log_level;
    char* path_storage;
    int cant_bloques;
    int tam_bloque;
    int bloques_directorio;
    int retardo_acceso_bloque;
    int retardo_commit;
} t_config_storage;

extern t_log* logger;
extern t_config_storage* config;

void inicializar(char* ruta_config);
void finalizar(void);

#endif /* STORAGE_INICIALIZAR_H_ */