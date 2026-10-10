#ifndef PLANIFICADOR_ESTRUCTURAS_H_
#define PLANIFICADOR_ESTRUCTURAS_H_

#include <commons/log.h>
#include <utils/protocolo.h>
#include <time.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>

/**
 * @file estructuras.h
 * @brief Estructuras centrales del Planificador (PCB, Core conectado, config).
 *
 * Orden global de locks (prevención de deadlock por espera circular). Los únicos
 * anidamientos permitidos son, siempre en este sentido:
 *   1. mutex_cores -> mutex_ready        (el dispatcher elige el Job con el Core ya reservado)
 *   2. mutex_cores -> core->mutex_envio  (traspaso: se suelta mutex_cores antes del send)
 * mutex_new, mutex_jid_global y mutex_placa nunca se anidan con otro lock.
 * Con un lock tomado nunca se hace send/recv/log, salvo con core->mutex_envio
 * (es el lock del socket del Core) y mutex_placa (cubre el par pedido/respuesta).
 * Ningún hilo se joinea con un lock tomado (los timers RR son detached).
 */

/**
 * @enum t_estado
 * @brief Estados del Job (modelo de 5 estados; CC2 usa NEW, READY, EXEC y EXIT).
 */
typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCKED,  // CC3+
    EXIT
} t_estado;

/**
 * @struct t_pcb
 * @brief Process Control Block - estructura administrativa de cada Job.
 *        Dueño único en cada momento: la cola donde está (bajo su mutex), el
 *        Core que lo ejecuta (bajo mutex_cores) o el hilo que lo está moviendo.
 */
typedef struct {
    uint32_t jid;
    t_estado estado;
    t_contexto contexto;
    char* path_script;                  //!< Tal cual llegó (argv o INIT_JOB); la Placa lo resuelve.

    struct timespec ts_creacion;        //!< Ingreso a NEW (CLOCK_MONOTONIC)
    struct timespec ts_ingreso_estado;  //!< Ingreso al estado actual

    // Estadísticas del enunciado (se imprimen al finalizar)
    uint64_t tiempo_acum_new_ms;
    uint64_t tiempo_acum_ready_ms;
    uint32_t max_mem_dinamica;          //!< CC3+: siempre 0 en CC2
    uint32_t cant_syscalls;
    uint32_t cant_page_faults;          //!< CC3+: siempre 0 en CC2
    uint32_t cant_transiciones_re;      //!< READY -> EXEC
} t_pcb;

/**
 * @struct t_core_conectado
 * @brief Un Core conectado. `job` y `nro_despacho` se protegen con mutex_cores;
 *        mutex_envio serializa TODO lo que se escribe en `fd` (dispatch,
 *        INT_QUANTUM, OK), porque escriben varios hilos.
 */
typedef struct {
    int fd;
    char* id;                     //!< Identificador recibido en el handshake.
    pthread_mutex_t mutex_envio;
    t_pcb* job;                   //!< Job en EXEC en este Core, o NULL si está libre.
    uint32_t nro_despacho;        //!< Secuencia global del último dispatch (timer RR).
} t_core_conectado;

/**
 * @struct t_planif_config
 * @brief Configuración del Planificador (CC2: 9 campos obligatorios).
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
    int grado_multiprogramacion;
} t_planif_config;

extern t_log* logger;
extern t_planif_config* config;

// ------------------------- Funciones PCB -------------------------

/** Crea un PCB en NEW con contexto en 0 y estadísticas en 0. */
t_pcb* pcb_crear(uint32_t jid, char* path_script);

/** Libera toda la memoria asociada al PCB. */
void pcb_destruir(t_pcb* pcb);

/**
 * @brief Cambia el estado acumulando el tiempo del estado anterior (NEW/READY)
 *        y contando las transiciones READY -> EXEC. No loguea.
 * @return El estado anterior (para el log de cambio de estado).
 */
t_estado pcb_mover_estado(t_pcb* pcb, t_estado nuevo_estado);

/** Log obligatorio "## (<JID>) Pasa del estado <ANTERIOR> al estado <ACTUAL>". */
void log_cambio_estado(uint32_t jid, t_estado anterior, t_estado actual);

/** Nombre en MAYÚSCULAS del estado (ej. "READY"). */
char* estado_a_string(t_estado estado);

/** Diferencia en milisegundos entre dos timespec (CLOCK_MONOTONIC). */
uint64_t diff_ms(struct timespec inicio, struct timespec fin);

#endif /* PLANIFICADOR_ESTRUCTURAS_H_ */
