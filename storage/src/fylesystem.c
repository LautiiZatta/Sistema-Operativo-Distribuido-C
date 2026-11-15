#include "filesystem.h"
#include "blocks.h"
#include "bitmap.h"
#include "directory.h"
#include "inicializar.h"

#include <math.h>
#include <unistd.h>
#include <stdlib.h>

int procesar_truncar_archivo(const char* nombre_archivo, int nuevo_tamanio) {
    t_metadata_archivo* archivo = buscar_archivo(nombre_archivo);
    
    if (archivo == NULL) {
        log_error(logger, "No se pudo truncar: El archivo %s no existe.", nombre_archivo);
        return -1; 
    }

    int tam_bloque = config->tam_bloque;
    int bloques_necesarios = (nuevo_tamanio + tam_bloque - 1) / tam_bloque;
    int bloques_actuales = archivo->cantidad_bloques;

    log_info(logger, "Truncando archivo %s: Tamaño actual %d bytes (%d bloques) -> Nuevo tamaño %d bytes (%d bloques)", 
             nombre_archivo, archivo->tamanio, bloques_actuales, nuevo_tamanio, bloques_necesarios);

    if (bloques_necesarios > bloques_actuales) {
        for (int i = bloques_actuales; i < bloques_necesarios; i++) {
            int nuevo_bloque = asignar_bloque_libre();
            if (nuevo_bloque == -1) {
                log_error(logger, "Falla en truncamiento: Espacio insuficiente en el Bitmap para el archivo %s", nombre_archivo);
                return -2; 
            }
            archivo->bloques[i] = nuevo_bloque;
        }
    }
    else if (bloques_necesarios < bloques_actuales) {
        for (int i = bloques_necesarios; i < bloques_actuales; i++) {
            liberar_bloque(archivo->bloques[i]);
            archivo->bloques[i] = -1; // Limpiar puntero
        }
    }

    archivo->tamanio = nuevo_tamanio;
    archivo->cantidad_bloques = bloques_necesarios;
    
    usleep(config->retardo_commit * 1000);
    log_info(logger, "Archivo %s truncado exitosamente a %d bytes.", nombre_archivo, nuevo_tamanio);

    return 1; 
}