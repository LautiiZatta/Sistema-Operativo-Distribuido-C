#ifndef STORAGE_BITMAP_H_
#define STORAGE_BITMAP_H_

#include <commons/bitarray.h>

void inicializar_bitmap(int cantidad_bloques);
int asignar_bloque_libre(void);
void liberar_bloque(int nro_bloque);
void finalizar_bitmap(void);

#endif 