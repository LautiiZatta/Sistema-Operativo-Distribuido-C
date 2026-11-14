#include "colas.h"

#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

sem_t sem_new;
sem_t sem_ready;

static t_queue* cola_new = NULL;
static t_queue* cola_ready = NULL;

static pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;

static pthread_mutex_t mutex_jid_global = PTHREAD_MUTEX_INITIALIZER;
static uint32_t jid_global = 0;

void colas_inicializar(void) {
    cola_new = queue_create();
    cola_ready = queue_create();
    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    jid_global = 0;
}

void colas_finalizar(void) {
    if (cola_new) queue_destroy_and_destroy_elements(cola_new, (void*) pcb_destruir);
    if (cola_ready) queue_destroy_and_destroy_elements(cola_ready, (void*) pcb_destruir);
    sem_destroy(&sem_new);
    sem_destroy(&sem_ready);
}

// ------------------------- Cola NEW -------------------------

void pcb_push_new(t_pcb* pcb) {
    pthread_mutex_lock(&mutex_new);
    queue_push(cola_new, pcb);
    pthread_mutex_unlock(&mutex_new);
    sem_post(&sem_new);
}

t_pcb* pcb_pop_new(void) {
    pthread_mutex_lock(&mutex_new);
    t_pcb* pcb = queue_pop(cola_new);
    pthread_mutex_unlock(&mutex_new);
    return pcb;
}

// ------------------------- Cola READY -------------------------

void pcb_push_ready(t_pcb* pcb) {
    pthread_mutex_lock(&mutex_ready);
    queue_push(cola_ready, pcb);
    pthread_mutex_unlock(&mutex_ready);
    sem_post(&sem_ready);
}

t_pcb* pcb_pop_ready(void) {
    pthread_mutex_lock(&mutex_ready);
    t_pcb* pcb = queue_pop(cola_ready);
    pthread_mutex_unlock(&mutex_ready);
    return pcb;
}

t_pcb* pcb_pop_ready_segun_algoritmo(void) {
    if (config == NULL || strcmp(config->algoritmo, "HRRN") != 0) {
        return pcb_pop_ready();
    }

    pthread_mutex_lock(&mutex_ready);
    if (queue_is_empty(cola_ready)) {
        pthread_mutex_unlock(&mutex_ready);
        return NULL;
    }

    struct timespec ahora;
    clock_gettime(CLOCK_MONOTONIC, &ahora);

    int total = list_size(cola_ready->elements);
    int mejor_idx = 0;
    double mejor_rr = -1.0;

    for (int i = 0; i < total; i++) {
        t_pcb* candidato = list_get(cola_ready->elements, i);
        double w = (double) diff_ms(candidato->ts_ingreso_estado, ahora);
        double s = candidato->estimacion_proxima_rafaga > 0.0
                       ? candidato->estimacion_proxima_rafaga
                       : 1.0;
        double rr = 1.0 + (w / s);
        if (i == 0 || rr > mejor_rr) {
            mejor_rr = rr;
            mejor_idx = i;
        }
    }

    t_pcb* elegido = list_remove(cola_ready->elements, mejor_idx);
    elegido->ultima_prioridad_hrrn = mejor_rr;
    pthread_mutex_unlock(&mutex_ready);
    return elegido;
}

// ------------------------- JID Global -------------------------

uint32_t proximo_jid(void) {
    pthread_mutex_lock(&mutex_jid_global);
    uint32_t jid = jid_global++;
    pthread_mutex_unlock(&mutex_jid_global);
    return jid;
}