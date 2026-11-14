#include "estado_core.h"

t_job_actual job_actual = { .jid = 0, .en_ejecucion = false };
bool hay_interrupcion = false;
uint32_t jid_interrupcion = 0;

pthread_mutex_t mutex_job;
pthread_mutex_t mutex_interrupcion;

sem_t sem_dispatch;
sem_t sem_respuesta_syscall;

static bool core_activo = true;                    // protegido por mutex_job
static bool esperando_respuesta_syscall = false;   // protegido por mutex_job
static t_respuesta_syscall respuesta_syscall;      // protegido por mutex_job

void estado_core_inicializar(void) {
    pthread_mutex_init(&mutex_job, NULL);
    pthread_mutex_init(&mutex_interrupcion, NULL);
    sem_init(&sem_dispatch, 0, 0);
    sem_init(&sem_respuesta_syscall, 0, 0);
    core_activo = true;
    esperando_respuesta_syscall = false;
    respuesta_syscall.cod_op = RESPUESTA_OK;
    respuesta_syscall.valor = 0;
}

void estado_core_destruir(void) {
    pthread_mutex_destroy(&mutex_job);
    pthread_mutex_destroy(&mutex_interrupcion);
    sem_destroy(&sem_dispatch);
    sem_destroy(&sem_respuesta_syscall);
}

bool core_esta_activo(void) {
    pthread_mutex_lock(&mutex_job);
    bool activo = core_activo;
    pthread_mutex_unlock(&mutex_job);
    return activo;
}

void syscall_marcar_pendiente(void) {
    pthread_mutex_lock(&mutex_job);
    esperando_respuesta_syscall = true;
    pthread_mutex_unlock(&mutex_job);
}

/** Libera el slot del Job. Requiere mutex_job tomado (orden: job -> interrupción). */
static void liberar_slot(void) {
    job_actual.en_ejecucion = false;
    job_actual.jid = 0;
    pthread_mutex_lock(&mutex_interrupcion);
    hay_interrupcion = false;
    pthread_mutex_unlock(&mutex_interrupcion);
}

bool syscall_entregar_respuesta(t_cod_op cod_op, uint32_t valor) {
    pthread_mutex_lock(&mutex_job);
    bool pedida = esperando_respuesta_syscall;
    esperando_respuesta_syscall = false;
    if (pedida) {
        respuesta_syscall.cod_op = cod_op;
        respuesta_syscall.valor = valor;
        if (cod_op == RESPUESTA_ERROR) {
            liberar_slot();
        }
    }
    pthread_mutex_unlock(&mutex_job);

    if (pedida) {
        sem_post(&sem_respuesta_syscall);
    }
    return pedida;
}

t_respuesta_syscall syscall_obtener_respuesta(void) {
    pthread_mutex_lock(&mutex_job);
    t_respuesta_syscall respuesta = respuesta_syscall;
    pthread_mutex_unlock(&mutex_job);
    return respuesta;
}

void core_detener(void) {
    pthread_mutex_lock(&mutex_job);
    core_activo = false;
    pthread_mutex_unlock(&mutex_job);

    // Despierta al ciclo esté donde esté esperando; al volver ve core_activo == false.
    sem_post(&sem_dispatch);
    sem_post(&sem_respuesta_syscall);
}

void job_liberar(void) {
    pthread_mutex_lock(&mutex_job);
    liberar_slot();
    pthread_mutex_unlock(&mutex_job);
}
