#define _GNU_SOURCE

#include "servicios.h"
#include "colas.h"
#include "comunicaciones.h"

#include <commons/collections/queue.h>
#include <commons/log.h>
#include <commons/string.h>

#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static t_queue* cola_loader = NULL;
static t_queue* cola_labeler = NULL;
static t_queue* cola_logger = NULL;
static t_queue* cola_pf = NULL;

static pthread_mutex_t mutex_loader = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_labeler = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_logger = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_pf = PTHREAD_MUTEX_INITIALIZER;

static sem_t sem_loader;
static sem_t sem_labeler;
static sem_t sem_logger;
static sem_t sem_pf;

static void dormir_ms(int ms) {
    if (ms <= 0) {
        return;
    }
    struct timespec espera = {
        .tv_sec = ms / 1000,
        .tv_nsec = (long) (ms % 1000) * 1000000L,
    };
    nanosleep(&espera, NULL);
}

static void pedido_servicio_destruir(t_pedido_servicio* p) {
    if (p == NULL) {
        return;
    }
    if (p->pcb != NULL) {
        pcb_destruir(p->pcb);
    }
    free(p->nombre_archivo);
    free(p->rangos);
    free(p);
}

static void pedido_pf_destruir(t_pedido_page_fault* pf) {
    if (pf == NULL) {
        return;
    }
    if (pf->pcb != NULL) {
        pcb_destruir(pf->pcb);
    }
    free(pf);
}

static char* construir_path_datos(const char* nombre_archivo) {
    size_t len_base = strlen(config->path_datos);
    if (len_base > 0 && config->path_datos[len_base - 1] == '/') {
        return string_from_format("%s%s", config->path_datos, nombre_archivo);
    }
    return string_from_format("%s/%s", config->path_datos, nombre_archivo);
}

static bool escribir_rangos_en_placa(uint32_t jid, const uint8_t* buffer,
                                     uint32_t cant_rangos, t_rango_fisico* rangos) {
    uint32_t offset = 0;
    for (uint32_t i = 0; i < cant_rangos; i++) {
        uint32_t df = rangos[i].dir_fisica;
        uint32_t tam = rangos[i].tamanio;
        if (!placa_escribir_memoria(jid, df, tam, buffer + offset)) {
            return false;
        }
        log_info(logger, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u", jid, df, tam);
        offset += tam;
    }
    return true;
}

static void finalizar_servicio_a_ready(t_pcb* pcb, const char* nombre_servicio) {
    placa_deslockear_paginas(pcb->jid);
    log_info(logger, "## (%u) - Deslockeo de páginas", pcb->jid);

    t_estado anterior = pcb_mover_estado(pcb, READY);
    log_info(logger, "## (%u) finalizó %s y pasa a READY", pcb->jid, nombre_servicio);
    log_cambio_estado(pcb->jid, anterior, READY);
    pcb_push_ready(pcb);
}

// ------------------------- Worker Loader (LOAD_BATCH) -------------------------

static void* hilo_servicio_loader(void* arg) {
    (void) arg;
    while (true) {
        sem_wait(&sem_loader);

        pthread_mutex_lock(&mutex_loader);
        t_pedido_servicio* p = queue_pop(cola_loader);
        pthread_mutex_unlock(&mutex_loader);
        if (p == NULL) {
            continue;
        }

        log_info(logger, "## (%u) inicia LOADER", p->pcb->jid);
        dormir_ms(config->retardo_loader);

        char* ruta = construir_path_datos(p->nombre_archivo);
        uint8_t* buffer = calloc(1, p->tamanio_total > 0 ? p->tamanio_total : 1);

        FILE* f = fopen(ruta, "rb");
        if (f == NULL) {
            log_error(logger, "LOADER: no se pudo abrir el archivo de datos '%s' para el JID %u",
                      ruta, p->pcb->jid);
        } else {
            size_t leidos = fread(buffer, 1, p->tamanio_total, f);
            if (leidos < p->tamanio_total) {
                log_warning(logger, "LOADER: archivo '%s' tiene %zu bytes (se pidieron %u bytes)",
                            ruta, leidos, p->tamanio_total);
            }
            fclose(f);
        }
        free(ruta);

        escribir_rangos_en_placa(p->pcb->jid, buffer, p->cant_rangos, p->rangos);
        free(buffer);

        finalizar_servicio_a_ready(p->pcb, "LOADER");
        p->pcb = NULL;
        pedido_servicio_destruir(p);
    }
    return NULL;
}

// ------------------------- Worker Labeler (LABEL) -------------------------

static void leer_caracteres_teclado(uint8_t* destino, uint32_t cantidad) {
    if (cantidad == 0) {
        return;
    }
    char* linea = NULL;
    size_t cap = 0;
    ssize_t n = getline(&linea, &cap, stdin);
    if (n > 0) {
        if (linea[n - 1] == '\n') {
            n--;
        }
        if (n > 0 && linea[n - 1] == '\r') {
            n--;
        }
        size_t a_copiar = (size_t) n < (size_t) cantidad ? (size_t) n : (size_t) cantidad;
        memcpy(destino, linea, a_copiar);
    }
    free(linea);
}

static void* hilo_servicio_labeler(void* arg) {
    (void) arg;
    while (true) {
        sem_wait(&sem_labeler);

        pthread_mutex_lock(&mutex_labeler);
        t_pedido_servicio* p = queue_pop(cola_labeler);
        pthread_mutex_unlock(&mutex_labeler);
        if (p == NULL) {
            continue;
        }

        log_info(logger, "## (%u) inicia LABELER", p->pcb->jid);
        log_info(logger, "## (%u) - Ingrese %u caracteres:", p->pcb->jid, p->tamanio_total);

        uint8_t* buffer = calloc(1, p->tamanio_total > 0 ? p->tamanio_total : 1);
        leer_caracteres_teclado(buffer, p->tamanio_total);

        escribir_rangos_en_placa(p->pcb->jid, buffer, p->cant_rangos, p->rangos);
        free(buffer);

        finalizar_servicio_a_ready(p->pcb, "LABELER");
        p->pcb = NULL;
        pedido_servicio_destruir(p);
    }
    return NULL;
}

// ------------------------- Worker Logger (REPORT) -------------------------

static void* hilo_servicio_logger(void* arg) {
    (void) arg;
    while (true) {
        sem_wait(&sem_logger);

        pthread_mutex_lock(&mutex_logger);
        t_pedido_servicio* p = queue_pop(cola_logger);
        pthread_mutex_unlock(&mutex_logger);
        if (p == NULL) {
            continue;
        }

        log_info(logger, "## (%u) inicia LOGGER", p->pcb->jid);

        uint8_t* buffer = calloc(1, p->tamanio_total > 0 ? p->tamanio_total : 1);
        uint32_t offset = 0;
        for (uint32_t i = 0; i < p->cant_rangos; i++) {
            uint32_t df = p->rangos[i].dir_fisica;
            uint32_t tam = p->rangos[i].tamanio;
            if (placa_leer_memoria(p->pcb->jid, df, tam, buffer + offset)) {
                log_info(logger, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %u",
                         p->pcb->jid, df, tam);
            }
            offset += tam;
        }

        char* hex = malloc((size_t) p->tamanio_total * 2 + 1);
        for (uint32_t b = 0; b < p->tamanio_total; b++) {
            snprintf(hex + (size_t) b * 2, 3, "%02X", buffer[b]);
        }
        hex[(size_t) p->tamanio_total * 2] = '\0';

        FILE* rep = fopen(config->path_reportes, "a");
        if (rep == NULL) {
            log_error(logger, "LOGGER: no se pudo abrir el archivo de reportes '%s'", config->path_reportes);
        } else {
            fprintf(rep, "## (%u) - %s\n", p->pcb->jid, hex);
            fflush(rep);
            fclose(rep);
        }

        free(hex);
        free(buffer);

        finalizar_servicio_a_ready(p->pcb, "LOGGER");
        p->pcb = NULL;
        pedido_servicio_destruir(p);
    }
    return NULL;
}

// ------------------------- Worker Page Fault -------------------------

static void* hilo_page_fault(void* arg) {
    (void) arg;
    while (true) {
        sem_wait(&sem_pf);

        pthread_mutex_lock(&mutex_pf);
        t_pedido_page_fault* pf = queue_pop(cola_pf);
        pthread_mutex_unlock(&mutex_pf);
        if (pf == NULL) {
            continue;
        }

        placa_cargar_pagina(pf->pcb->jid, pf->nro_pagina);

        t_estado anterior = pcb_mover_estado(pf->pcb, READY);
        log_cambio_estado(pf->pcb->jid, anterior, READY);
        pcb_push_ready(pf->pcb);

        pf->pcb = NULL;
        pedido_pf_destruir(pf);
    }
    return NULL;
}

// ------------------------- Inicialización y Encolado -------------------------

static void lanzar_worker(void* (*rutina)(void*), const char* nombre) {
    pthread_t hilo;
    if (pthread_create(&hilo, NULL, rutina, NULL) != 0) {
        log_error(logger, "No se pudo crear el hilo worker de %s", nombre);
        exit(EXIT_FAILURE);
    }
    pthread_detach(hilo);
}

void servicios_inicializar(void) {
    cola_loader = queue_create();
    cola_labeler = queue_create();
    cola_logger = queue_create();
    cola_pf = queue_create();

    sem_init(&sem_loader, 0, 0);
    sem_init(&sem_labeler, 0, 0);
    sem_init(&sem_logger, 0, 0);
    sem_init(&sem_pf, 0, 0);

    lanzar_worker(hilo_servicio_loader, "LOADER");
    lanzar_worker(hilo_servicio_labeler, "LABELER");
    lanzar_worker(hilo_servicio_logger, "LOGGER");
    lanzar_worker(hilo_page_fault, "PAGE_FAULT");
}

void servicios_finalizar(void) {
    if (cola_loader) queue_destroy_and_destroy_elements(cola_loader, (void*) pedido_servicio_destruir);
    if (cola_labeler) queue_destroy_and_destroy_elements(cola_labeler, (void*) pedido_servicio_destruir);
    if (cola_logger) queue_destroy_and_destroy_elements(cola_logger, (void*) pedido_servicio_destruir);
    if (cola_pf) queue_destroy_and_destroy_elements(cola_pf, (void*) pedido_pf_destruir);

    sem_destroy(&sem_loader);
    sem_destroy(&sem_labeler);
    sem_destroy(&sem_logger);
    sem_destroy(&sem_pf);
}

void servicios_encolar_loader(t_pcb* pcb, char* nombre_archivo, uint32_t tamanio_total,
                              uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_pedido_servicio* p = malloc(sizeof(t_pedido_servicio));
    p->pcb = pcb;
    p->nombre_archivo = nombre_archivo;
    p->tamanio_total = tamanio_total;
    p->cant_rangos = cant_rangos;
    p->rangos = rangos;

    pthread_mutex_lock(&mutex_loader);
    queue_push(cola_loader, p);
    pthread_mutex_unlock(&mutex_loader);
    sem_post(&sem_loader);
}

void servicios_encolar_labeler(t_pcb* pcb, uint32_t tamanio_total,
                               uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_pedido_servicio* p = malloc(sizeof(t_pedido_servicio));
    p->pcb = pcb;
    p->nombre_archivo = NULL;
    p->tamanio_total = tamanio_total;
    p->cant_rangos = cant_rangos;
    p->rangos = rangos;

    pthread_mutex_lock(&mutex_labeler);
    queue_push(cola_labeler, p);
    pthread_mutex_unlock(&mutex_labeler);
    sem_post(&sem_labeler);
}

void servicios_encolar_logger(t_pcb* pcb, uint32_t tamanio_total,
                              uint32_t cant_rangos, t_rango_fisico* rangos) {
    t_pedido_servicio* p = malloc(sizeof(t_pedido_servicio));
    p->pcb = pcb;
    p->nombre_archivo = NULL;
    p->tamanio_total = tamanio_total;
    p->cant_rangos = cant_rangos;
    p->rangos = rangos;

    pthread_mutex_lock(&mutex_logger);
    queue_push(cola_logger, p);
    pthread_mutex_unlock(&mutex_logger);
    sem_post(&sem_logger);
}

void servicios_encolar_page_fault(t_pcb* pcb, uint32_t nro_pagina) {
    t_pedido_page_fault* pf = malloc(sizeof(t_pedido_page_fault));
    pf->pcb = pcb;
    pf->nro_pagina = nro_pagina;

    pthread_mutex_lock(&mutex_pf);
    queue_push(cola_pf, pf);
    pthread_mutex_unlock(&mutex_pf);
    sem_post(&sem_pf);
}