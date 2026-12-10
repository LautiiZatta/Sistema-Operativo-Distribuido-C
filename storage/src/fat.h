#ifndef STORAGE_FAT_H_
#define STORAGE_FAT_H_

#include <stdint.h>

#define FAT_LIBRE      0x00000000u
#define FAT_EOF        0x0FFFFFFFu
#define FAT_RESERVADO  0x0FFFFFFEu
#define FAT_MASCARA    0x0FFFFFFFu  /* 28 bits menos significativos = nro de bloque */

/* Formatea la FAT: reservados = RESERVADO, datos = LIBRE. Persiste (raw). */
void fat_formatear(void);

/* Carga la FAT del volumen a memoria (raw). */
void fat_cargar(void);

/* Lee una entrada CON log y retardo (acceso de operacion). */
uint32_t fat_get(uint32_t entrada);

/* Escribe una entrada CON log y retardo, y persiste su bloque. */
void fat_set(uint32_t entrada, uint32_t valor);

/* Lee una entrada de memoria SIN log ni retardo (para escanear libres). */
uint32_t fat_peek(uint32_t entrada);

/* Busca `cantidad` bloques de datos libres. 0 = ok (destino lleno), -1 = sin espacio. */
int fat_asignar_libres(uint32_t cantidad, uint32_t* destino);

/* Cantidad de bloques de datos actualmente libres. */
uint32_t fat_bloques_libres(void);

void fat_finalizar(void);

#endif /* STORAGE_FAT_H_ */
