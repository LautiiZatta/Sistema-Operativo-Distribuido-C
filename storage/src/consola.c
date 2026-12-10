#include "consola.h"
#include "filesystem.h"
#include "inicializar.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <readline/readline.h>

#define WRITE_MAX_BYTES 20

/* Convierte "0a1b..." a bytes. NULL si el largo es impar o hay un caracter no hexa. */
static uint8_t* hex_a_bytes(const char* hex, uint32_t* tam_out) {
    size_t largo = strlen(hex);
    if (largo % 2 != 0) return NULL;
    for (size_t i = 0; i < largo; i++) {
        if (!isxdigit((unsigned char) hex[i])) return NULL;
    }
    uint32_t n = (uint32_t) (largo / 2);
    uint8_t* bytes = malloc(n > 0 ? n : 1);
    for (uint32_t i = 0; i < n; i++) {
        unsigned v = 0;
        sscanf(hex + i * 2, "%2x", &v);
        bytes[i] = (uint8_t) v;
    }
    *tam_out = n;
    return bytes;
}

void consola_ejecutar(void) {
    char* linea;
    while ((linea = readline("storage> ")) != NULL) {
        char* cmd = strtok(linea, " \t");
        if (cmd == NULL) {
            free(linea);
            continue;
        }

        if (strcmp(cmd, "INFO") == 0) {
            filesystem_info();
        } else if (strcmp(cmd, "LS") == 0) {
            filesystem_listar();
        } else if (strcmp(cmd, "CAT") == 0) {
            char* nombre = strtok(NULL, " \t");
            char* cant = strtok(NULL, " \t");
            if (nombre != NULL && cant != NULL) {
                filesystem_cat(nombre, (uint32_t) atoi(cant));
            } else {
                printf("Uso: CAT <nombre> <cantBytes>\n");
            }
        } else if (strcmp(cmd, "WRITE") == 0) {
            char* nombre = strtok(NULL, " \t");
            char* hex = strtok(NULL, " \t");
            if (nombre != NULL && hex != NULL) {
                uint32_t tam = 0;
                uint8_t* bytes = hex_a_bytes(hex, &tam);
                if (bytes == NULL) {
                    printf("Contenido invalido: debe ser hexadecimal con cantidad par de digitos.\n");
                } else if (tam > WRITE_MAX_BYTES) {
                    printf("Contenido demasiado largo: maximo %d bytes (%u recibidos).\n", WRITE_MAX_BYTES, (unsigned) tam);
                    free(bytes);
                } else {
                    t_resultado_fs r = filesystem_guardar(nombre, bytes, tam);
                    if (r == FS_SIN_ESPACIO) printf("Sin espacio en el filesystem.\n");
                    if (r == FS_DIR_LLENO) printf("Directorio lleno.\n");
                    free(bytes);
                }
            } else {
                printf("Uso: WRITE <nombre> <hexa>\n");
            }
        } else if (strcmp(cmd, "RM") == 0) {
            char* nombre = strtok(NULL, " \t");
            if (nombre != NULL) {
                if (filesystem_eliminar(nombre) == FS_NO_EXISTE) {
                    printf("Checkpoint '%s' no existe.\n", nombre);
                }
            } else {
                printf("Uso: RM <nombre>\n");
            }
        } else {
            printf("Comando desconocido: %s (INFO, LS, CAT, WRITE, RM)\n", cmd);
        }

        free(linea);
    }
}
