#include "filesystem.h"
#include "blocks.h"
#include "bitmap.h"
#include "directory.h"
#include "inicializar.h"

void inicializar_filesystem(void) {
    inicializar_storage_bloques();
    inicializar_bitmap(config->cant_bloques);
    inicializar_directorio();
    log_info(logger, "File System completo inicializado con éxito.");
}

void procesar_lectura_bloque(int nro_bloque, void* buffer) {
    leer_bloque(nro_bloque, buffer); 
}

void procesar_escritura_bloque(int nro_bloque, void* buffer) {
    escribir_bloque(nro_bloque, buffer);}