#include "instrucciones.h"
#include "inicializar.h"

#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <commons/string.h>

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

static t_dictionary* instrucciones_por_job = NULL;  // "jid" -> t_list* de char*
static pthread_mutex_t mutex_instrucciones = PTHREAD_MUTEX_INITIALIZER;

void instrucciones_iniciar(void) {
    instrucciones_por_job = dictionary_create();
}

static char* resolver_path(char* path_script) {
    if (path_script[0] == '/') {
        return string_duplicate(path_script);
    }
    if (string_ends_with(config->path_instrucciones, "/")) {
        return string_from_format("%s%s", config->path_instrucciones, path_script);
    }
    return string_from_format("%s/%s", config->path_instrucciones, path_script);
}

static t_list* leer_archivo(char* path) {
    FILE* archivo = fopen(path, "r");
    if (archivo == NULL) {
        return NULL;
    }

    t_list* lineas = list_create();
    char* linea = NULL;
    size_t tam = 0;
    while (getline(&linea, &tam, archivo) != -1) {
        // se trimea una copia: string_trim hace realloc y getline seguiría usando el tamaño viejo
        char* instruccion = string_duplicate(linea);
        string_trim(&instruccion);
        if (string_is_empty(instruccion)) {
            free(instruccion);
        } else {
            list_add(lineas, instruccion);
        }
    }
    free(linea);
    fclose(archivo);
    return lineas;
}

bool instrucciones_cargar(uint32_t jid, char* path_script) {
    char* path = resolver_path(path_script);
    t_list* lineas = leer_archivo(path);
    if (lineas == NULL) {
        log_error(logger, "No se pudo abrir el archivo de instrucciones %s (JID %u)", path, jid);
        free(path);
        return false;
    }
    free(path);

    char* clave = string_itoa(jid);
    pthread_mutex_lock(&mutex_instrucciones);
    bool existia = dictionary_has_key(instrucciones_por_job, clave);
    if (!existia) {
        dictionary_put(instrucciones_por_job, clave, lineas);
    }
    pthread_mutex_unlock(&mutex_instrucciones);
    free(clave);

    if (existia) {
        list_destroy_and_destroy_elements(lineas, free);
        return false;
    }
    return true;
}

char* instrucciones_obtener(uint32_t jid, uint32_t pc) {
    char* clave = string_itoa(jid);
    char* instruccion = NULL;

    pthread_mutex_lock(&mutex_instrucciones);
    t_list* lineas = dictionary_get(instrucciones_por_job, clave);
    if (lineas != NULL && pc < (uint32_t) list_size(lineas)) {
        instruccion = string_duplicate(list_get(lineas, pc));
    }
    pthread_mutex_unlock(&mutex_instrucciones);

    free(clave);
    return instruccion;
}

void instrucciones_eliminar(uint32_t jid) {
    char* clave = string_itoa(jid);
    pthread_mutex_lock(&mutex_instrucciones);
    t_list* lineas = dictionary_remove(instrucciones_por_job, clave);
    pthread_mutex_unlock(&mutex_instrucciones);
    free(clave);

    if (lineas != NULL) {
        list_destroy_and_destroy_elements(lineas, free);
    }
}
