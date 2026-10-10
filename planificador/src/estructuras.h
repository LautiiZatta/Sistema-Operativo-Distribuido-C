#ifndef PLANIFICADOR_ESTRUCTURAS_H_
#define PLANIFICADOR_ESTRUCTURAS_H_

#include <commons/log.h>
#include <commons/collections/queue.h>
#include <utils/protocolo.h>
#include <time.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include <inttypes.h>

/**
 * @file estructuras.h
 * @brief Estructuras centrales del Planificador (PCB, config, colas, sincronización).
 */

/**
 * @enum t_estado
 * @brief Estados del Job (5 estados según enunciado, CC2 usa NEW, READY, EXEC, EXIT).
 */
typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCK,   // CC3+
    EXIT
} t_estado;

/**
 * @struct t_pcb
 * @brief Process Control Block - estructura administrativa de cada Job.
 */
typedef struct {
    uint32_t jid;
    t_estado estado;
    t_contexto contexto;
    char* path_script;                  // Archivo de pseudocódigo a ejecutar

    // Timestamps para métricas (CLOCK_MONOTONIC)
    struct timespec ts_new_ingreso;     // Ingreso a NEW
    struct timespec ts_ready_ingreso;   // Último ingreso a READY
    struct timespec ts_exec_ingreso;    // Ingreso actual a EXEC

    // Métricas acumuladas
    uint64_t tiempo_total_exec_ms;      // Tiempo total en EXEC
    uint64_t tiempo_acum_ready_ms;      // CC3+: tiempo acumulado en READY
    uint64_t tiempo_acum_new_ms;        // CC3+: tiempo acumulado en NEW
    uint32_t max_mem_dinamica;          // CC3+: tamaño máx memoria dinámica
    uint32_t cant_syscalls;             // CC3+: cantidad syscalls
    uint32_t cant_page_faults;          // CC3+: cantidad page faults
    uint32_t cant_transiciones_re;      // CC3+: transiciones READY->EXEC

    // Despacho actual (protegidos por mutex_exec mientras el PCB está en EXEC)
    struct t_core_conectado* core;      // Core donde ejecuta (NULL si ninguno)
    uint32_t nro_despacho;              // Secuencia del último dispatch (timer RR)
} t_pcb;

/**
 * @struct t_core_conectado
 * @brief Un Core conectado. mutex_envio serializa TODO lo que se escribe en su
 *        fd (dispatch, INT_QUANTUM, OK) porque escriben varios hilos (P7).
 */
typedef struct t_core_conectado {
    int fd;
    pthread_mutex_t mutex_envio;
} t_core_conectado;

/**
 * @struct t_planif_config
 * @brief Configuración del Planificador (CC2: 8 campos obligatorios).
 */
typedef struct {
    char* puerto_escucha;       // Servidor para los Cores
    char* ip_placa;
    char* puerto_placa;
    char* ip_storage;
    char* puerto_storage;
    char* log_level;
    char* algoritmo;            // "FIFO" | "RR"
    int rr_quantum;             // ms (solo si RR)
} t_planif_config;

/**
 * @struct t_timer_args
 * @brief Argumentos del hilo timer de quantum (RR). El hilo es detached y los
 *        libera él mismo; si el despacho ya no es el vigente no hace nada (P3/P6).
 */
typedef struct {
    uint32_t jid;
    uint32_t nro_despacho;
    int quantum_ms;
} t_timer_args;

// Variables globales (definidas en colas.c)
extern t_log* logger;
extern t_planif_config* config;

extern t_queue* cola_new;
extern t_queue* cola_ready;
extern t_queue* cola_exec;
extern t_queue* cola_exit;

extern pthread_mutex_t mutex_new;
extern pthread_mutex_t mutex_ready;
extern pthread_mutex_t mutex_exec;
extern pthread_mutex_t mutex_exit;

extern sem_t sem_new;
extern sem_t sem_ready;

extern pthread_mutex_t mutex_jid_global;
extern uint32_t JID_GLOBAL;

extern int fd_placa;
extern int fd_storage;
extern int fd_server;           // Socket servidor para Cores

// ------------------------- Funciones PCB -------------------------

/** Crea un PCB nuevo con JID autoasignado y contexto en 0. */
t_pcb* pcb_crear(uint32_t jid, char* path_script);

/** Libera toda la memoria asociada al PCB. */
void pcb_destruir(t_pcb* pcb);

/** Inicializa un t_contexto con todos los registros en 0. */
void contexto_inicializar(t_contexto* ctx);

/** Copia un contexto (deep copy para t_contexto que no tiene punteros). */
void contexto_copiar(t_contexto* dst, t_contexto* src);

// ------------------------- Funciones de estado -------------------------

/** Mueve un PCB a una cola y actualiza su estado + timestamp correspondiente. */
void pcb_mover_estado(t_pcb* pcb, t_estado nuevo_estado);

/** Diferencia en milisegundos entre dos timespec (CLOCK_MONOTONIC). */
uint64_t diff_ms(struct timespec inicio, struct timespec fin);

#endif /* PLANIFICADOR_ESTRUCTURAS_H_ */