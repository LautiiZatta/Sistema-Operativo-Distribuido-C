#ifndef STORAGE_BLOCKS_H_
#define STORAGE_BLOCKS_H_

/* Crea/extiende el archivo del volumen (bloques.dat) a su tamanio total. */
void inicializar_storage_bloques(void);

/* Acceso a un bloque CON el retardo de acceso configurado (operaciones). */
void leer_bloque(int nro_bloque, void* buffer);
void escribir_bloque(int nro_bloque, void* buffer);

/* Acceso crudo SIN retardo (formateo, carga inicial, journal). */
void leer_bloque_raw(int nro_bloque, void* buffer);
void escribir_bloque_raw(int nro_bloque, void* buffer);

#endif /* STORAGE_BLOCKS_H_ */
