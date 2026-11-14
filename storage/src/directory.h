#ifndef STORAGE_DIRECTORY_H_
#define STORAGE_DIRECTORY_H_

#define TAM_NOMBRE_ARCHIVO 255
#define MAX_BLOQUES_POR_ARCHIVO 64

typedef struct {
    char nombre[TAM_NOMBRE_ARCHIVO];
    int tamanio;
    int bloques[MAX_BLOQUES_POR_ARCHIVO];
    int cantidad_bloques;
} t_metadata_archivo;

void inicializar_directorio(void);
t_metadata_archivo* buscar_archivo(const char* nombre);
int crear_metadata_archivo(const char* nombre);

#endif 