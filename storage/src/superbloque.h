#ifndef STORAGE_SUPERBLOQUE_H_
#define STORAGE_SUPERBLOQUE_H_

#include <stdint.h>
#include <stdbool.h>

#define FS_MAGIC     "FAT32_TRAIN"
#define FS_MAGIC_LEN 11

/*
 * Layout del volumen (en numero de bloque), calculado desde el config.
 * Bloque 0: superbloque. Luego la FAT, luego el directorio, luego los datos.
 */
extern uint32_t fs_fat_inicio;
extern uint32_t fs_fat_cant_bloques;
extern uint32_t fs_dir_inicio;
extern uint32_t fs_dir_cant_bloques;
extern uint32_t fs_datos_inicio;
extern uint32_t fs_datos_cant_bloques;

/* Calcula el layout a partir del config. Debe llamarse antes que el resto. */
void superbloque_calcular_layout(void);

/* true si el bloque 0 ya contiene un filesystem valido (magic correcto). */
bool superbloque_es_valido(void);

/* Escribe el superbloque en el bloque 0 (formateo). */
void superbloque_formatear(void);

/* Valida el magic y loguea el layout. Aborta si el magic no coincide. */
void superbloque_cargar(void);

/* Comando local INFO: muestra el contenido del superbloque. */
void superbloque_imprimir(void);

#endif /* STORAGE_SUPERBLOQUE_H_ */
