#include "colas.h"
#include "estructuras.h"

#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <commons/log.h>
#include <semaphore.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// ------------------------- Variables globales -------------------------

t_queue* cola_new = NULL;
t_queue* cola_ready = NULL;
t_queue* cola_exec = NULL;
t_queue* cola_exit = NULL;

pthread_mutex_t mutex_new = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_ready = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exec = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_exit = PTHREAD_MUTEX_INITIALIZER;

sem_t sem_new;
sem_t sem_ready;

pthread_mutex_t mutex_jid_global = PTHREAD_MUTEX_INITIALIZER;
uint32_t JID_GLOBAL = 0;

// fd externos (definidos en comunicaciones.c / main.c)
extern int fd_placa;
extern int fd_storage;
extern int fd_server;

// ------------------------- Inicialización / Finalización -------------------------

void colas_inicializar(void) {
    cola_new = queue_create();
    cola_ready = queue_create();
    cola_exec = queue_create();
    cola_exit = queue_create();

    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);

    JID_GLOBAL = 0;
}

void colas_finalizar(void) {
    // Limpiar colas (los PCB se destruyen aparte)
    if (cola_new) queue_destroy(cola_new);
    if (cola_ready) queue_destroy(cola_ready);
    if (cola_exec) queue_destroy(cola_exec);
    if (cola_exit) queue_destroy(cola_exit);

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

// ------------------------- Cola EXEC -------------------------

void pcb_push_exec(t_pcb* pcb) {
    pthread_mutex_lock(&mutex_exec);
    queue_push(cola_exec, pcb);
    pthread_mutex_unlock(&mutex_exec);
}

t_pcb* pcb_pop_exec(void) {
    pthread_mutex_lock(&mutex_exec);
    t_pcb* pcb = queue_pop(cola_exec);
    pthread_mutex_unlock(&mutex_exec);
    return pcb;
}

t_pcb* pcb_buscar_en_exec(uint32_t jid) {
    pthread_mutex_lock(&mutex_exec);
    t_pcb* encontrado = NULL;
    for (int i = 0; i < queue_size(cola_exec); i++) {
        t_pcb* pcb = list_get(cola_exec->elements, i);
        if (pcb->jid == jid) {
            encontrado = pcb;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_exec);
    return encontrado;
}

void pcb_remover_de_exec(uint32_t jid) {
    pthread_mutex_lock(&mutex_exec);
    for (int i = 0; i < queue_size(cola_exec); i++) {
        t_pcb* pcb = list_get(cola_exec->elements, i);
        if (pcb->jid == jid) {
            list_remove(cola_exec->elements, i);
            break;
        }
    }
    pthread_mutex_unlock(&mutex_exec);
}

// ------------------------- Cola EXIT -------------------------

void pcb_push_exit(t_pcb* pcb) {
    pthread_mutex_lock(&mutex_exit);
    queue_push(cola_exit, pcb);
    pthread_mutex_unlock(&mutex_exit);
}

t_pcb* pcb_pop_exit(void) {
    pthread_mutex_lock(&mutex_exit);
    t_pcb* pcb = queue_pop(cola_exit);
    pthread_mutex_unlock(&mutex_exit);
    return pcb;
}

// ------------------------- JID Global -------------------------

uint32_t proximo_jid(void) {
    pthread_mutex_lock(&mutex_jid_global);
    uint32_t jid = JID_GLOBAL++;
    pthread_mutex_unlock(&mutex_jid_global);
    return jid;
}