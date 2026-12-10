#define _GNU_SOURCE
#include "journal.h"
#include "filesystem.h"
#include "inicializar.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdarg.h>
#include <commons/string.h>

static uint32_t contador_id = 0;

static char* path_journal(void) {
    return string_from_format("%s/journal.log", config->path_storage);
}

uint32_t journal_proximo_id(void) {
    return ++contador_id;
}

/* -------------------------- asiento -------------------------- */

t_asiento* asiento_crear(uint32_t id, const char* nombre) {
    t_asiento* a = malloc(sizeof(t_asiento));
    a->id = id;
    a->tiene_dir = false;
    a->dir_idx = 0;
    memset(&a->dir_entrada, 0, sizeof(t_entrada_directorio));
    a->nombre[0] = '\0';
    if (nombre != NULL) {
        strncpy(a->nombre, nombre, DIR_NOMBRE_LEN);
        a->nombre[DIR_NOMBRE_LEN] = '\0';
    }
    a->fats = list_create();
    a->writes = list_create();
    return a;
}

void asiento_set_dir(t_asiento* a, uint32_t idx, t_entrada_directorio entrada) {
    a->tiene_dir = true;
    a->dir_idx = idx;
    a->dir_entrada = entrada;
}

void asiento_add_fat(t_asiento* a, uint32_t entrada, uint32_t valor) {
    t_mod_fat* m = malloc(sizeof(t_mod_fat));
    m->entrada = entrada;
    m->valor = valor;
    list_add(a->fats, m);
}

void asiento_add_write(t_asiento* a, uint32_t bloque, void* contenido, uint32_t tam) {
    t_mod_write* m = malloc(sizeof(t_mod_write));
    m->bloque = bloque;
    m->tam = tam;
    m->contenido = malloc(tam);
    memcpy(m->contenido, contenido, tam);
    list_add(a->writes, m);
}

static void destruir_mod_write(void* elem) {
    t_mod_write* m = elem;
    free(m->contenido);
    free(m);
}

void asiento_destruir(t_asiento* a) {
    list_destroy_and_destroy_elements(a->fats, free);
    list_destroy_and_destroy_elements(a->writes, destruir_mod_write);
    free(a);
}

/* -------------------------- hex -------------------------- */

static void bytes_a_hex(const uint8_t* bytes, uint32_t tam, char* hex_out) {
    for (uint32_t i = 0; i < tam; i++) {
        sprintf(hex_out + i * 2, "%02x", bytes[i]);
    }
    hex_out[tam * 2] = '\0';
}

static uint32_t hex_a_bytes(const char* hex, uint8_t* out, uint32_t max) {
    uint32_t n = (uint32_t) strlen(hex) / 2;
    if (n > max) n = max;
    for (uint32_t i = 0; i < n; i++) {
        unsigned v = 0;
        sscanf(hex + i * 2, "%2x", &v);
        out[i] = (uint8_t) v;
    }
    return n;
}

/* -------------------------- escritura -------------------------- */

/*
 * Formato (texto, una linea por registro, punteros a bloque en hex):
 *   RECORD_STARTED <id> <checkpoint>
 *   OP_DIR <idx> <estado> <nombre|-> <tamanio> <bloque_inicial_hex>
 *   OP_FAT <entrada_hex> <valor_hex>
 *   OP_WRITE <bloque_hex> <contenido del bloque en hex>
 *   RECORD_COMMITED <id>
 *   RECORD_APPLIED <id>
 * El archivo es de escritura secuencial (append). Al terminar la recuperacion
 * se compacta a una unica linea "LAST_ID <id>" para que los identificadores
 * sigan siendo unicos entre ejecuciones.
 */

static void escribir_linea(FILE* f, const char* formato, ...) {
    va_list args;
    va_start(args, formato);
    char* linea = string_from_vformat(formato, args);
    va_end(args);
    fwrite(linea, 1, strlen(linea), f);
    free(linea);
}

/* Garantiza que lo escrito este en disco antes de continuar. */
static void sincronizar(FILE* f) {
    fflush(f);
    fsync(fileno(f));
}

static const char* nombre_o_guion(const char* nombre) {
    return nombre[0] ? nombre : "-";
}

void journal_escribir(t_asiento* a) {
    char* path = path_journal();
    FILE* f = fopen(path, "a");
    free(path);
    if (f == NULL) {
        log_error(logger, "No se pudo abrir el journal para escribir");
        return;
    }

    escribir_linea(f, "RECORD_STARTED %u %s\n", (unsigned) a->id, nombre_o_guion(a->nombre));
    log_info(logger, "## Asiento iniciado: %u", (unsigned) a->id);

    if (a->tiene_dir) {
        escribir_linea(f, "OP_DIR %u %u %s %u %08X\n",
                       (unsigned) a->dir_idx, (unsigned) a->dir_entrada.estado,
                       nombre_o_guion(a->dir_entrada.nombre),
                       (unsigned) a->dir_entrada.tamanio, (unsigned) a->dir_entrada.bloque_inicial);
        log_info(logger, "## Asiento: %u - Modificacion: OP_DIR Directorio %u - Checkpoint \"%s\" - Tamaño %u - Bloque Inicial 0x%08X",
                 (unsigned) a->id, (unsigned) a->dir_idx, a->dir_entrada.nombre,
                 (unsigned) a->dir_entrada.tamanio, (unsigned) a->dir_entrada.bloque_inicial);
    }

    for (int i = 0; i < list_size(a->fats); i++) {
        t_mod_fat* m = list_get(a->fats, i);
        escribir_linea(f, "OP_FAT %08X %08X\n", (unsigned) m->entrada, (unsigned) m->valor);
        log_info(logger, "## Asiento: %u - Modificacion: OP_FAT Entrada 0x%08X -> Valor 0x%08X",
                 (unsigned) a->id, (unsigned) m->entrada, (unsigned) m->valor);
    }

    for (int i = 0; i < list_size(a->writes); i++) {
        t_mod_write* m = list_get(a->writes, i);
        char* hex = malloc((size_t) m->tam * 2 + 1);
        bytes_a_hex(m->contenido, m->tam, hex);
        escribir_linea(f, "OP_WRITE %08X %s\n", (unsigned) m->bloque, hex);
        log_info(logger, "## Asiento: %u - Modificacion: OP_WRITE Bloque 0x%08X", (unsigned) a->id, (unsigned) m->bloque);
        free(hex);
    }
    sincronizar(f);

    usleep(config->retardo_commit * 1000);
    escribir_linea(f, "RECORD_COMMITED %u\n", (unsigned) a->id);
    sincronizar(f);
    fclose(f);
    log_info(logger, "## Nueva marca en asiento: %u: - COMMIT", (unsigned) a->id);
}

void journal_marcar_applied(t_asiento* a) {
    char* path = path_journal();
    FILE* f = fopen(path, "a");
    free(path);
    if (f == NULL) {
        log_error(logger, "No se pudo marcar el asiento como APPLIED");
        return;
    }
    /* Paso 2: sin fflush/fsync (opcionales segun el enunciado). */
    escribir_linea(f, "RECORD_APPLIED %u\n", (unsigned) a->id);
    fclose(f);
    log_info(logger, "## Nueva marca en asiento: %u: - APPLIED", (unsigned) a->id);
}

/* -------------------------- recuperacion -------------------------- */

static void finalizar_asiento(t_asiento* a, bool commited, bool applied) {
    if (a == NULL) return;
    if (commited && !applied) {
        fs_aplicar_asiento(a);
        log_info(logger, "## Recuperación - Asiento: %u - APLICADO", (unsigned) a->id);
    } else {
        log_info(logger, "## Recuperación - Asiento: %u - DESCARTADO", (unsigned) a->id);
    }
    asiento_destruir(a);
}

static void actualizar_contador(unsigned id) {
    if (id > contador_id) contador_id = id;
}

void journal_recuperar(void) {
    char* path = path_journal();
    FILE* f = fopen(path, "r");
    if (f == NULL) {
        free(path);
        return;  /* no hay journal: nada que recuperar */
    }

    t_asiento* actual = NULL;
    bool commited = false, applied = false;
    char* linea = NULL;
    size_t n = 0;

    while (getline(&linea, &n, f) != -1) {
        if (strncmp(linea, "LAST_ID", 7) == 0) {
            unsigned id = 0;
            sscanf(linea, "LAST_ID %u", &id);
            actualizar_contador(id);
        } else if (strncmp(linea, "RECORD_STARTED", 14) == 0) {
            finalizar_asiento(actual, commited, applied);
            unsigned id = 0;
            char nombre[DIR_NOMBRE_LEN + 1] = {0};
            sscanf(linea, "RECORD_STARTED %u %23s", &id, nombre);
            actualizar_contador(id);
            actual = asiento_crear((uint32_t) id, strcmp(nombre, "-") != 0 ? nombre : NULL);
            commited = false;
            applied = false;
        } else if (actual == NULL) {
            continue;
        } else if (strncmp(linea, "OP_DIR", 6) == 0) {
            unsigned idx = 0, estado = 0, tam = 0, bini = 0;
            char nombre[DIR_NOMBRE_LEN + 1] = {0};
            sscanf(linea, "OP_DIR %u %u %23s %u %X", &idx, &estado, nombre, &tam, &bini);
            t_entrada_directorio e;
            memset(&e, 0, sizeof(e));
            e.estado = (uint8_t) estado;
            if (strcmp(nombre, "-") != 0) {
                strncpy(e.nombre, nombre, DIR_NOMBRE_LEN - 1);
            }
            e.tamanio = tam;
            e.bloque_inicial = bini;
            asiento_set_dir(actual, idx, e);
        } else if (strncmp(linea, "OP_FAT", 6) == 0) {
            unsigned ent = 0, val = 0;
            sscanf(linea, "OP_FAT %X %X", &ent, &val);
            asiento_add_fat(actual, ent, val);
        } else if (strncmp(linea, "OP_WRITE", 8) == 0) {
            unsigned bloque = 0;
            char* hex = calloc(1, strlen(linea) + 1);
            sscanf(linea, "OP_WRITE %X %s", &bloque, hex);
            uint8_t* bytes = calloc(1, config->tam_bloque);
            hex_a_bytes(hex, bytes, (uint32_t) config->tam_bloque);
            asiento_add_write(actual, bloque, bytes, (uint32_t) config->tam_bloque);
            free(bytes);
            free(hex);
        } else if (strncmp(linea, "RECORD_COMMITED", 15) == 0) {
            commited = true;
        } else if (strncmp(linea, "RECORD_APPLIED", 14) == 0) {
            applied = true;
        }
    }
    finalizar_asiento(actual, commited, applied);

    free(linea);
    fclose(f);

    /* Compacta el journal: todo quedo aplicado o descartado. */
    FILE* t = fopen(path, "w");
    if (t != NULL) {
        escribir_linea(t, "LAST_ID %u\n", (unsigned) contador_id);
        sincronizar(t);
        fclose(t);
    }
    free(path);
}
