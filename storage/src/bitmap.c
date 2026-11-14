#include "bitmap.h"
#include "inicializar.h"
#include <commons/bitarray.h>
#include <stdlib.h>
#include <string.h>

static t_bitarray* bitarray = NULL;
static char* bitarray_data = NULL;

void inicializar_bitmap(int cantidad_bloques) {
    int bytes_necesarios = (cantidad_bloques + 7) / 8;
    bitarray_data = calloc(1, bytes_necesarios);
    
    bitarray = bitarray_create_with_mode(bitarray_data, bytes_necesarios, LSB_FIRST);
    
    for (int i = 0; i < cantidad_bloques; i++) {
        bitarray_clean_bit(bitarray, i);
    }
    
    log_info(logger, "Bitmap inicializado: %d bloques totales (%d bytes)", cantidad_bloques, bytes_necesarios);
}

int asignar_bloque_libre(void) {
    for (int i = 0; i < config->cant_bloques; i++) {
        if (!bitarray_test_bit(bitarray, i)) {
            bitarray_set_bit(bitarray, i);
            log_info(logger, "Bloque asignado: %d", i);
            return i;
        }
    }
    log_error(logger, "No hay bloques libres disponibles en el bitmap.");
    return -1; 
}

void liberar_bloque(int nro_bloque) {
    if (nro_bloque >= 0 && nro_bloque < config->cant_bloques) {
        bitarray_clean_bit(bitarray, nro_bloque);
        log_info(logger, "Bloque liberado: %d", nro_bloque);
    }
}

void finalizar_bitmap(void) {
    if (bitarray != NULL) {
        bitarray_destroy(bitarray);
    }
    if (bitarray_data != NULL) {
        free(bitarray_data);
    }
}