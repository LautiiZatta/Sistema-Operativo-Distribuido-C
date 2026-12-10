#include "filesystem.h"
#include "superbloque.h"
#include "fat.h"
#include "directory.h"
#include "blocks.h"
#include "journal.h"
#include "inicializar.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>

static pthread_mutex_t fs_mutex = PTHREAD_MUTEX_INITIALIZER;

/* -------------------------- init -------------------------- */

void inicializar_filesystem(void) {
    superbloque_calcular_layout();
    directorio_calcular();
    inicializar_storage_bloques();

    if (!superbloque_es_valido()) {
        log_info(logger, "Filesystem no encontrado o invalido: formateando...");
        superbloque_formatear();
        fat_formatear();
        directorio_formatear();
    }

    superbloque_cargar();
    fat_cargar();
    directorio_cargar();
    journal_recuperar();

    log_info(logger, "Filesystem FAT32_TRAIN listo (%u entradas de directorio, %u bloques de datos libres).",
             (unsigned) fs_dir_cant_entradas, (unsigned) fat_bloques_libres());
}

void finalizar_filesystem(void) {
    fat_finalizar();
    directorio_finalizar();
}

/* -------------------------- aplicacion de asientos -------------------------- */

static void log_acceso_bloque(const char* nombre, uint32_t bloque) {
    log_info(logger, "## Acceso Bloque - Checkpoint: %s - Bloque: %u",
             nombre[0] ? nombre : "?", (unsigned) bloque);
}

void fs_aplicar_asiento(t_asiento* a) {
    for (int i = 0; i < list_size(a->writes); i++) {
        t_mod_write* m = list_get(a->writes, i);
        log_acceso_bloque(a->nombre, m->bloque);
        escribir_bloque((int) m->bloque, m->contenido);
    }
    for (int i = 0; i < list_size(a->fats); i++) {
        t_mod_fat* m = list_get(a->fats, i);
        fat_set(m->entrada, m->valor);
    }
    if (a->tiene_dir) {
        directorio_set((int) a->dir_idx, a->dir_entrada);
    }
}

/* -------------------------- helpers de cadena -------------------------- */

/* Recorre la cadena FAT desde `bloque_inicial` y agrega cada bloque a `lista`. */
static void recolectar_cadena(uint32_t bloque_inicial, uint32_t tamanio, t_list* lista) {
    if (tamanio == 0) return;
    uint32_t b = bloque_inicial;
    uint32_t guard = 0;
    while (b != FAT_EOF && b != FAT_LIBRE && guard < fs_datos_cant_bloques) {
        uint32_t* pb = malloc(sizeof(uint32_t));
        *pb = b;
        list_add(lista, pb);
        uint32_t sig = fat_get(b);
        if (sig == FAT_EOF || sig == FAT_LIBRE) break;
        b = sig;
        guard++;
    }
}

static bool esta_en(const uint32_t* arr, uint32_t len, uint32_t valor) {
    for (uint32_t i = 0; i < len; i++) {
        if (arr[i] == valor) return true;
    }
    return false;
}

/* -------------------------- guardar -------------------------- */

t_resultado_fs filesystem_guardar(const char* nombre, void* contenido, uint32_t tam) {
    pthread_mutex_lock(&fs_mutex);
    log_info(logger, "## Solicitud Guardar Checkpoint: %s", nombre);

    uint32_t tb = (uint32_t) config->tam_bloque;
    uint32_t necesarios = (tam + tb - 1) / tb;

    int idx = directorio_buscar(nombre);
    bool existe = idx >= 0;

    t_list* viejos = list_create();
    if (existe) {
        t_entrada_directorio e = directorio_get(idx);
        recolectar_cadena(e.bloque_inicial, e.tamanio, viejos);
    } else {
        idx = directorio_entrada_libre();
        if (idx < 0) {
            log_error(logger, "## ERROR - Directorio lleno al intentar guardar: %s", nombre);
            list_destroy_and_destroy_elements(viejos, free);
            pthread_mutex_unlock(&fs_mutex);
            return FS_DIR_LLENO;
        }
    }

    uint32_t* nueva = necesarios > 0 ? malloc(sizeof(uint32_t) * necesarios) : NULL;
    uint32_t encontrados = 0;

    /* reutilizar bloques viejos primero */
    for (int i = 0; i < list_size(viejos) && encontrados < necesarios; i++) {
        uint32_t* pb = list_get(viejos, i);
        nueva[encontrados++] = *pb;
    }
    /* completar con bloques libres */
    if (encontrados < necesarios) {
        uint32_t faltan = necesarios - encontrados;
        uint32_t* libres = malloc(sizeof(uint32_t) * faltan);
        if (fat_asignar_libres(faltan, libres) != 0) {
            log_error(logger, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", nombre);
            free(libres);
            free(nueva);
            list_destroy_and_destroy_elements(viejos, free);
            pthread_mutex_unlock(&fs_mutex);
            return FS_SIN_ESPACIO;
        }
        for (uint32_t i = 0; i < faltan; i++) {
            nueva[encontrados++] = libres[i];
        }
        free(libres);
    }

    uint32_t id = journal_proximo_id();
    t_asiento* a = asiento_crear(id, nombre);

    /* liberar bloques viejos que no se reutilizan */
    for (int i = 0; i < list_size(viejos); i++) {
        uint32_t vb = *(uint32_t*) list_get(viejos, i);
        if (!esta_en(nueva, necesarios, vb)) {
            asiento_add_fat(a, vb, FAT_LIBRE);
        }
    }
    /* enlazar la cadena nueva */
    for (uint32_t i = 0; i < necesarios; i++) {
        uint32_t valor = (i + 1 < necesarios) ? nueva[i + 1] : FAT_EOF;
        asiento_add_fat(a, nueva[i], valor);
    }
    /* escrituras de datos (slice del contenido, padding con ceros) */
    for (uint32_t i = 0; i < necesarios; i++) {
        uint8_t* blk = calloc(1, tb);
        uint32_t off = i * tb;
        uint32_t copiar = (tam - off > tb) ? tb : (tam - off);
        memcpy(blk, (uint8_t*) contenido + off, copiar);
        asiento_add_write(a, nueva[i], blk, tb);
        free(blk);
    }
    /* entrada de directorio */
    t_entrada_directorio e;
    memset(&e, 0, sizeof(e));
    e.estado = 1;
    strncpy(e.nombre, nombre, DIR_NOMBRE_LEN - 1);
    e.tamanio = tam;
    e.bloque_inicial = necesarios > 0 ? nueva[0] : FAT_EOF;
    asiento_set_dir(a, (uint32_t) idx, e);

    journal_escribir(a);
    fs_aplicar_asiento(a);
    journal_marcar_applied(a);
    asiento_destruir(a);

    free(nueva);
    list_destroy_and_destroy_elements(viejos, free);

    log_info(logger, "## Guardado Checkpoint: %s - Tamaño: %u completada", nombre, (unsigned) tam);
    pthread_mutex_unlock(&fs_mutex);
    return FS_OK;
}

/* -------------------------- cargar -------------------------- */

t_resultado_fs filesystem_cargar(const char* nombre, void** contenido_out, uint32_t* tam_out) {
    pthread_mutex_lock(&fs_mutex);
    log_info(logger, "## Solicitud Cargar Checkpoint: %s", nombre);

    int idx = directorio_buscar(nombre);
    if (idx < 0) {
        log_warning(logger, "Checkpoint inexistente: %s", nombre);
        pthread_mutex_unlock(&fs_mutex);
        return FS_NO_EXISTE;
    }

    t_entrada_directorio e = directorio_get(idx);
    uint32_t tam = e.tamanio;
    uint8_t* contenido = malloc(tam > 0 ? tam : 1);
    uint32_t tb = (uint32_t) config->tam_bloque;
    uint32_t leidos = 0;
    uint32_t b = e.bloque_inicial;
    uint32_t guard = 0;

    while (leidos < tam && b != FAT_EOF && b != FAT_LIBRE && guard < fs_datos_cant_bloques) {
        log_acceso_bloque(nombre, b);
        uint8_t* blk = malloc(tb);
        leer_bloque((int) b, blk);
        uint32_t copiar = (tam - leidos > tb) ? tb : (tam - leidos);
        memcpy(contenido + leidos, blk, copiar);
        leidos += copiar;
        free(blk);
        uint32_t sig = fat_get(b);
        if (sig == FAT_EOF || sig == FAT_LIBRE) break;
        b = sig;
        guard++;
    }

    *contenido_out = contenido;
    *tam_out = tam;
    log_info(logger, "## Carga Checkpoint: %s - Tamaño: %u completada", nombre, (unsigned) tam);
    pthread_mutex_unlock(&fs_mutex);
    return FS_OK;
}

/* -------------------------- eliminar -------------------------- */

t_resultado_fs filesystem_eliminar(const char* nombre) {
    pthread_mutex_lock(&fs_mutex);
    log_info(logger, "## Solicitud Eliminacion Checkpoint: %s", nombre);

    int idx = directorio_buscar(nombre);
    if (idx < 0) {
        log_warning(logger, "Checkpoint inexistente (no se finaliza el Job): %s", nombre);
        pthread_mutex_unlock(&fs_mutex);
        return FS_NO_EXISTE;
    }

    t_entrada_directorio e = directorio_get(idx);
    t_list* cadena = list_create();
    recolectar_cadena(e.bloque_inicial, e.tamanio, cadena);

    uint32_t id = journal_proximo_id();
    t_asiento* a = asiento_crear(id, nombre);

    for (int i = 0; i < list_size(cadena); i++) {
        uint32_t vb = *(uint32_t*) list_get(cadena, i);
        asiento_add_fat(a, vb, FAT_LIBRE);
    }

    t_entrada_directorio libre;
    memset(&libre, 0, sizeof(libre));
    libre.estado = 0;
    strncpy(libre.nombre, nombre, DIR_NOMBRE_LEN - 1);
    asiento_set_dir(a, (uint32_t) idx, libre);

    journal_escribir(a);
    fs_aplicar_asiento(a);
    journal_marcar_applied(a);
    asiento_destruir(a);

    list_destroy_and_destroy_elements(cadena, free);

    log_info(logger, "## Eliminacion Checkpoint: %s - Tamaño: %u completada", nombre, (unsigned) e.tamanio);
    pthread_mutex_unlock(&fs_mutex);
    return FS_OK;
}

/* -------------------------- comandos locales -------------------------- */

void filesystem_info(void) {
    pthread_mutex_lock(&fs_mutex);
    superbloque_imprimir();
    printf("  Bloques datos libres: %u\n", (unsigned) fat_bloques_libres());
    pthread_mutex_unlock(&fs_mutex);
}

void filesystem_listar(void) {
    pthread_mutex_lock(&fs_mutex);
    directorio_listar();
    pthread_mutex_unlock(&fs_mutex);
}

void filesystem_cat(const char* nombre, uint32_t cant_bytes) {
    void* contenido = NULL;
    uint32_t tam = 0;
    t_resultado_fs r = filesystem_cargar(nombre, &contenido, &tam);
    if (r != FS_OK) {
        printf("Checkpoint '%s' no existe.\n", nombre);
        return;
    }
    uint32_t n = cant_bytes < tam ? cant_bytes : tam;
    printf("Contenido de '%s' (primeros %u de %u bytes):\n", nombre, (unsigned) n, (unsigned) tam);
    for (uint32_t i = 0; i < n; i++) {
        printf("%02x", ((uint8_t*) contenido)[i]);
    }
    printf("\n");
    free(contenido);
}
