#ifndef STORAGE_DIRECTORY_H_
#define STORAGE_DIRECTORY_H_

#include <stdint.h>

#define DIR_NOMBRE_LEN 23

/* Entrada de directorio on-disk: 1 + 23 + 4 + 4 = 32 bytes (contigua, packed). */
typedef struct __attribute__((packed)) {
    uint8_t  estado;                 /* 0 = libre, 1 = ocupada */
    char     nombre[DIR_NOMBRE_LEN]; /* string terminado en '\0' */
    uint32_t tamanio;                /* bytes del checkpoint */
    uint32_t bloque_inicial;         /* primer bloque de datos */
} t_entrada_directorio;

extern uint32_t fs_dir_cant_entradas;

void directorio_calcular(void);
void directorio_formatear(void);
void directorio_cargar(void);

int  directorio_buscar(const char* nombre);  /* indice o -1 */
int  directorio_entrada_libre(void);         /* indice o -1 */

t_entrada_directorio directorio_get(int idx);
void directorio_set(int idx, t_entrada_directorio entrada); /* memoria + persiste */

void directorio_listar(void);  /* comando local LS */
void directorio_finalizar(void);

#endif /* STORAGE_DIRECTORY_H_ */
