#ifndef STORAGE_BLOCKS_H_
#define STORAGE_BLOCKS_H_

void inicializar_storage_bloques(void);
void leer_bloque(int nro_bloque, void* buffer);
void escribir_bloque(int nro_bloque, void* buffer);

#endif /* STORAGE_BLOCKS_H_ */