#include "memoria.h"
#include "offload.h"
#include "inicializar.h"

#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <commons/string.h>

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    bool valida;          //!< pertenece a una asignación que no se liberó
    bool presente;
    uint32_t marco;
    bool lockeada;
    bool uso;
    bool modificada;
    bool en_offload;      //!< ya se bajó alguna vez; si no, al subirla se llena con ceros
    int slot_offload;
    uint64_t ultimo_acceso;
} t_entrada_pagina;

typedef struct {
    uint32_t direccion;
    uint32_t tamanio;
    uint32_t cant_paginas;
} t_asignacion;

typedef struct {
    uint32_t jid;
    t_list* paginas;       // t_entrada_pagina*, el índice es el número de página
    t_list* asignaciones;  // t_asignacion*
} t_tabla_paginas;

typedef struct {
    bool libre;
    uint32_t jid;
    uint32_t pagina;
} t_marco;

static void* memoria_datos = NULL;
static t_marco* marcos = NULL;
static uint32_t cant_marcos = 0;
static t_dictionary* tablas = NULL;  // "jid" -> t_tabla_paginas*
static pthread_mutex_t mutex_memoria = PTHREAD_MUTEX_INITIALIZER;

static uint64_t contador_accesos = 0;  // reloj lógico para LRU
static uint32_t puntero_clock = 0;

static void esperar_retardo_memoria(void) {
    usleep(config->retardo_memoria * 1000);
}

void memoria_iniciar(void) {
    memoria_datos = calloc(1, config->tam_memoria);
    cant_marcos = config->tam_memoria / config->tam_pagina;
    marcos = malloc(sizeof(t_marco) * cant_marcos);
    for (uint32_t i = 0; i < cant_marcos; i++) {
        marcos[i].libre = true;
    }
    tablas = dictionary_create();

    log_debug(logger, "Memoria de usuario lista: %u marcos de %u bytes", cant_marcos, config->tam_pagina);
}

static void tabla_destruir(void* ptr) {
    t_tabla_paginas* tabla = ptr;
    list_destroy_and_destroy_elements(tabla->paginas, free);
    list_destroy_and_destroy_elements(tabla->asignaciones, free);
    free(tabla);
}

void memoria_cerrar(void) {
    dictionary_destroy_and_destroy_elements(tablas, tabla_destruir);
    free(marcos);
    free(memoria_datos);
}

// ------------------------- Helpers (llamar con mutex_memoria tomado) -------------------------

static t_tabla_paginas* buscar_tabla(uint32_t jid) {
    char* clave = string_itoa(jid);
    t_tabla_paginas* tabla = dictionary_get(tablas, clave);
    free(clave);
    return tabla;
}

static t_entrada_pagina* buscar_entrada(uint32_t jid, uint32_t pagina) {
    t_tabla_paginas* tabla = buscar_tabla(jid);
    if (tabla == NULL || pagina >= (uint32_t) list_size(tabla->paginas)) {
        return NULL;
    }
    t_entrada_pagina* entrada = list_get(tabla->paginas, pagina);
    return entrada->valida ? entrada : NULL;
}

static t_entrada_pagina* entrada_de_marco(uint32_t marco) {
    if (marcos[marco].libre) {
        return NULL;
    }
    return buscar_entrada(marcos[marco].jid, marcos[marco].pagina);
}

static void registrar_acceso(t_entrada_pagina* entrada) {
    entrada->uso = true;
    entrada->ultimo_acceso = ++contador_accesos;
}

static int buscar_marco_libre(void) {
    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (marcos[i].libre) {
            return i;
        }
    }
    return -1;
}

static int elegir_victima_lru(void) {
    int victima = -1;
    uint64_t menor = UINT64_MAX;
    for (uint32_t i = 0; i < cant_marcos; i++) {
        t_entrada_pagina* entrada = entrada_de_marco(i);
        if (entrada != NULL && !entrada->lockeada && entrada->ultimo_acceso < menor) {
            menor = entrada->ultimo_acceso;
            victima = i;
        }
    }
    return victima;
}

/**
 * Clock modificado: hasta dos vueltas de (1) buscar (u=0, m=0) sin tocar nada y
 * (2) buscar (u=0, m=1) apagando el bit de uso de las que se van salteando.
 */
static int elegir_victima_clock_m(void) {
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        for (uint32_t n = 0; n < cant_marcos; n++) {
            uint32_t i = (puntero_clock + n) % cant_marcos;
            t_entrada_pagina* entrada = entrada_de_marco(i);
            if (entrada != NULL && !entrada->lockeada && !entrada->uso && !entrada->modificada) {
                puntero_clock = (i + 1) % cant_marcos;
                return i;
            }
        }
        for (uint32_t n = 0; n < cant_marcos; n++) {
            uint32_t i = (puntero_clock + n) % cant_marcos;
            t_entrada_pagina* entrada = entrada_de_marco(i);
            if (entrada == NULL || entrada->lockeada) {
                continue;
            }
            if (!entrada->uso && entrada->modificada) {
                puntero_clock = (i + 1) % cant_marcos;
                return i;
            }
            entrada->uso = false;
        }
    }
    return -1;
}

static int elegir_victima(void) {
    if (strcmp(config->algoritmo_reemplazo, "LRU") == 0) {
        return elegir_victima_lru();
    }
    return elegir_victima_clock_m();
}

static void* direccion_de_marco(uint32_t marco) {
    return (char*) memoria_datos + marco * config->tam_pagina;
}

static void desalojar(uint32_t marco) {
    uint32_t jid = marcos[marco].jid;
    uint32_t pagina = marcos[marco].pagina;
    t_entrada_pagina* entrada = entrada_de_marco(marco);

    log_info(logger, "## Reemplazo - Marco: %u - JID Víctima: %u - Página Víctima: %u", marco, jid, pagina);

    if (entrada->modificada) {
        offload_escribir_pagina(entrada->slot_offload, direccion_de_marco(marco));
        entrada->en_offload = true;
        log_info(logger, "## JID: %u - Bajada al Offload - Página: %u", jid, pagina);
    }

    entrada->presente = false;
    entrada->modificada = false;
    marcos[marco].libre = true;
}

static void liberar_pagina(t_entrada_pagina* entrada) {
    if (entrada->presente) {
        marcos[entrada->marco].libre = true;
        entrada->presente = false;
    }
    offload_liberar(entrada->slot_offload);
    entrada->valida = false;
}

// ------------------------- Operaciones -------------------------

bool memoria_crear_job(uint32_t jid) {
    char* clave = string_itoa(jid);
    pthread_mutex_lock(&mutex_memoria);

    bool existia = dictionary_has_key(tablas, clave);
    if (!existia) {
        t_tabla_paginas* tabla = malloc(sizeof(t_tabla_paginas));
        tabla->jid = jid;
        tabla->paginas = list_create();
        tabla->asignaciones = list_create();
        dictionary_put(tablas, clave, tabla);
    }

    pthread_mutex_unlock(&mutex_memoria);
    free(clave);
    return !existia;
}

void memoria_finalizar_job(uint32_t jid) {
    char* clave = string_itoa(jid);
    pthread_mutex_lock(&mutex_memoria);

    t_tabla_paginas* tabla = dictionary_remove(tablas, clave);
    if (tabla != NULL) {
        for (int i = 0; i < list_size(tabla->paginas); i++) {
            t_entrada_pagina* entrada = list_get(tabla->paginas, i);
            if (entrada->valida) {
                liberar_pagina(entrada);
            }
        }
        tabla_destruir(tabla);
    }

    pthread_mutex_unlock(&mutex_memoria);
    free(clave);
}

bool memoria_asignar(uint32_t jid, uint32_t tamanio, uint32_t* direccion_logica) {
    uint32_t cant_paginas = (tamanio + config->tam_pagina - 1) / config->tam_pagina;
    if (cant_paginas == 0) {
        cant_paginas = 1;
    }

    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas* tabla = buscar_tabla(jid);
    if (tabla == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    int* slots = malloc(sizeof(int) * cant_paginas);
    if (!offload_reservar(cant_paginas, slots)) {
        pthread_mutex_unlock(&mutex_memoria);
        free(slots);
        log_warning(logger, "## JID: %u - Sin espacio en el Offload para %u páginas", jid, cant_paginas);
        return false;
    }

    // siempre arranca en una página nueva, al final del espacio lógico del Job
    uint32_t primera_pagina = list_size(tabla->paginas);
    for (uint32_t i = 0; i < cant_paginas; i++) {
        t_entrada_pagina* entrada = calloc(1, sizeof(t_entrada_pagina));
        entrada->valida = true;
        entrada->slot_offload = slots[i];
        list_add(tabla->paginas, entrada);
    }
    free(slots);

    t_asignacion* asignacion = malloc(sizeof(t_asignacion));
    asignacion->direccion = primera_pagina * config->tam_pagina;
    asignacion->tamanio = tamanio;
    asignacion->cant_paginas = cant_paginas;
    list_add(tabla->asignaciones, asignacion);

    *direccion_logica = asignacion->direccion;
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u", jid, *direccion_logica, tamanio);
    return true;
}

bool memoria_liberar(uint32_t jid, uint32_t direccion_logica) {
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas* tabla = buscar_tabla(jid);
    t_asignacion* asignacion = NULL;
    if (tabla != NULL) {
        for (int i = 0; i < list_size(tabla->asignaciones) && asignacion == NULL; i++) {
            t_asignacion* actual = list_get(tabla->asignaciones, i);
            if (actual->direccion == direccion_logica) {
                asignacion = list_remove(tabla->asignaciones, i);
            }
        }
    }
    if (asignacion == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }

    uint32_t primera_pagina = asignacion->direccion / config->tam_pagina;
    for (uint32_t i = 0; i < asignacion->cant_paginas; i++) {
        liberar_pagina(list_get(tabla->paginas, primera_pagina + i));
    }
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u", jid, direccion_logica, asignacion->tamanio);
    free(asignacion);
    return true;
}

t_resultado_marco memoria_obtener_marco(uint32_t jid, uint32_t pagina, uint32_t* marco) {
    pthread_mutex_lock(&mutex_memoria);
    t_entrada_pagina* entrada = buscar_entrada(jid, pagina);

    t_resultado_marco resultado;
    if (entrada == NULL) {
        resultado = MARCO_INVALIDO;
    } else if (!entrada->presente) {
        resultado = MARCO_PAGE_FAULT;
    } else {
        entrada->lockeada = true;
        registrar_acceso(entrada);
        *marco = entrada->marco;
        resultado = MARCO_OK;
    }
    pthread_mutex_unlock(&mutex_memoria);

    esperar_retardo_memoria();
    return resultado;
}

bool memoria_cargar_pagina(uint32_t jid, uint32_t pagina) {
    pthread_mutex_lock(&mutex_memoria);
    t_entrada_pagina* entrada = buscar_entrada(jid, pagina);
    if (entrada == NULL) {
        pthread_mutex_unlock(&mutex_memoria);
        return false;
    }
    if (entrada->presente) {
        pthread_mutex_unlock(&mutex_memoria);
        return true;
    }

    int marco = buscar_marco_libre();
    if (marco == -1) {
        marco = elegir_victima();
        if (marco == -1) {
            pthread_mutex_unlock(&mutex_memoria);
            log_error(logger, "## JID: %u - No hay víctima posible para la página %u (todas lockeadas)", jid, pagina);
            return false;
        }
        desalojar(marco);
    }

    if (entrada->en_offload) {
        offload_leer_pagina(entrada->slot_offload, direccion_de_marco(marco));
    } else {
        memset(direccion_de_marco(marco), 0, config->tam_pagina);
    }

    marcos[marco].libre = false;
    marcos[marco].jid = jid;
    marcos[marco].pagina = pagina;
    entrada->presente = true;
    entrada->marco = marco;
    entrada->modificada = false;
    registrar_acceso(entrada);
    pthread_mutex_unlock(&mutex_memoria);

    log_info(logger, "## JID: %u - Subida a Memoria - Página: %u - Marco: %u", jid, pagina, marco);
    return true;
}

/** Verifica que todo el rango caiga en marcos del JID y les marca el acceso. */
static bool validar_rango(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, bool escritura) {
    if (tamanio == 0 || direccion_fisica + tamanio > config->tam_memoria) {
        return false;
    }
    uint32_t primer_marco = direccion_fisica / config->tam_pagina;
    uint32_t ultimo_marco = (direccion_fisica + tamanio - 1) / config->tam_pagina;
    for (uint32_t m = primer_marco; m <= ultimo_marco; m++) {
        if (marcos[m].libre || marcos[m].jid != jid) {
            return false;
        }
    }
    for (uint32_t m = primer_marco; m <= ultimo_marco; m++) {
        t_entrada_pagina* entrada = entrada_de_marco(m);
        registrar_acceso(entrada);
        if (escritura) {
            entrada->modificada = true;
        }
    }
    return true;
}

bool memoria_leer(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void* destino) {
    pthread_mutex_lock(&mutex_memoria);
    bool ok = validar_rango(jid, direccion_fisica, tamanio, false);
    if (ok) {
        memcpy(destino, (char*) memoria_datos + direccion_fisica, tamanio);
    }
    pthread_mutex_unlock(&mutex_memoria);

    esperar_retardo_memoria();
    if (ok) {
        log_info(logger, "## JID: %u - Lectura - Dir. Física: %u - Tamaño: %u", jid, direccion_fisica, tamanio);
    }
    return ok;
}

bool memoria_escribir(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void* origen) {
    pthread_mutex_lock(&mutex_memoria);
    bool ok = validar_rango(jid, direccion_fisica, tamanio, true);
    if (ok) {
        memcpy((char*) memoria_datos + direccion_fisica, origen, tamanio);
    }
    pthread_mutex_unlock(&mutex_memoria);

    esperar_retardo_memoria();
    if (ok) {
        log_info(logger, "## JID: %u - Escritura - Dir. Física: %u - Tamaño: %u", jid, direccion_fisica, tamanio);
    }
    return ok;
}

void memoria_deslockear(uint32_t jid) {
    pthread_mutex_lock(&mutex_memoria);
    t_tabla_paginas* tabla = buscar_tabla(jid);
    if (tabla != NULL) {
        for (int i = 0; i < list_size(tabla->paginas); i++) {
            t_entrada_pagina* entrada = list_get(tabla->paginas, i);
            entrada->lockeada = false;
        }
    }
    pthread_mutex_unlock(&mutex_memoria);
}

// ------------------------- Consola -------------------------

void memoria_imprimir_info(void) {
    pthread_mutex_lock(&mutex_memoria);
    uint32_t libres = 0;
    uint32_t lockeados = 0;
    for (uint32_t i = 0; i < cant_marcos; i++) {
        t_entrada_pagina* entrada = entrada_de_marco(i);
        if (entrada == NULL) {
            libres++;
        } else if (entrada->lockeada) {
            lockeados++;
        }
    }
    int cant_jobs = dictionary_size(tablas);
    pthread_mutex_unlock(&mutex_memoria);

    uint32_t slots_ocupados = offload_slots_ocupados();
    uint32_t slots_totales = offload_slots_totales();

    printf("Memoria ocupada: %.2f%%\n", 100.0 * (cant_marcos - libres) / cant_marcos);
    printf("Offload ocupado: %.2f%%\n", slots_totales == 0 ? 0.0 : 100.0 * slots_ocupados / slots_totales);
    printf("Frames libres: %u - lockeados: %u - totales: %u\n", libres, lockeados, cant_marcos);
    printf("Jobs actuales: %d\n", cant_jobs);
}

static void imprimir_job(char* clave, void* ptr) {
    (void) clave;
    t_tabla_paginas* tabla = ptr;
    uint32_t residentes = 0;
    uint32_t totales = 0;
    for (int i = 0; i < list_size(tabla->paginas); i++) {
        t_entrada_pagina* entrada = list_get(tabla->paginas, i);
        if (entrada->valida) {
            totales++;
            if (entrada->presente) {
                residentes++;
            }
        }
    }
    printf("JID: %u - Páginas residentes: %u - Páginas totales: %u\n", tabla->jid, residentes, totales);
}

void memoria_imprimir_tls(void) {
    pthread_mutex_lock(&mutex_memoria);
    if (dictionary_is_empty(tablas)) {
        printf("No hay Jobs registrados\n");
    } else {
        dictionary_iterator(tablas, imprimir_job);
    }
    pthread_mutex_unlock(&mutex_memoria);
}
