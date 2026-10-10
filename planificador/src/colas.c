#include "colas.h"

#include <commons/collections/queue.h>
#include <pthread.h>
#include <stdlib.h>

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

// ------------------------- JID Global -------------------------

uint32_t proximo_jid(void) {
    pthread_mutex_lock(&mutex_jid_global);
    uint32_t jid = jid_global++;
    pthread_mutex_unlock(&mutex_jid_global);
    return jid;
}
