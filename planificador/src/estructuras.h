#ifndef PLANIFICADOR_ESTRUCTURAS_H_
#define PLANIFICADOR_ESTRUCTURAS_H_

#include <commons/collections/list.h>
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
 * mutex_new, mutex_jid_global, mutex_placa y los mutexes de servicios nunca se
 * anidan con otro lock.
 * Con un lock tomado nunca se hace send/recv/log, salvo con core->mutex_envio
 * (es el lock del socket del Core) y mutex_placa (cubre el par pedido/respuesta).
 * Ningún hilo se joinea con un lock tomado (los timers RR son detached).
 */

/**
 * @enum t_estado
 * @brief Estados del Job (modelo de 5 estados completo en CC3).
 */
typedef enum {
    NEW,
    READY,
    EXEC,
    BLOCKED,
    EXIT
} t_estado;

/**
 * @struct t_asignacion_memoria
 * @brief Registro de una reserva activa de memoria dinámica (ALLOC) para poder
 *        descontar su tamaño exacto cuando llegue FREE(direccion_logica).
 */
typedef struct {
    uint32_t direccion_logica;
    uint32_t tamanio;
} t_asignacion_memoria;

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
    uint32_t mem_dinamica_actual;       //!< Bytes actualmente reservados y no liberados
    uint32_t max_mem_dinamica;          //!< Pico máximo histórico de memoria dinámica
    t_list* asignaciones;               //!< Lista de t_asignacion_memoria*
    uint32_t cant_syscalls;
    uint32_t cant_page_faults;
    uint32_t cant_transiciones_re;      //!< READY -> EXEC

    // HRRN
    double estimacion_proxima_rafaga;   //!< S_n en ms (inicia en ESTIMACION_INICIAL)
    uint64_t rafaga_actual_acum_ms;     //!< Acumula ms en EXEC si salió sin bloquearse
    double ultima_prioridad_hrrn;       //!< RR calculado al ser seleccionado de READY
} t_pcb;

/**
 * @struct t_core_conectado
 * @brief Un Core conectado. `job` y `nro_despacho` se protegen con mutex_cores;
 *        mutex_envio serializa TODO lo que se escribe en `fd` (dispatch,
 *        INT_QUANTUM, OK, RESPUESTA_ALLOC), porque escriben varios hilos.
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
 * @brief Configuración del Planificador (CC3: 14 campos obligatorios).
 */
typedef struct {
    char* puerto_escucha;       // Servidor para los Cores
    char* ip_placa;
    char* puerto_placa;
    char* ip_storage;
    char* puerto_storage;
    char* log_level;
    char* algoritmo;            // "FIFO" | "RR" | "HRRN"
    int rr_quantum;             // ms (solo si RR)
    int estimacion_inicial;     // ms (para HRRN)
    double hrrn_alfa;           // alfa en [0.0, 1.0] (para HRRN)
    int grado_multiprogramacion;
    char* path_datos;           // Directorio de archivos para Loader
    int retardo_loader;         // ms de retardo en Loader
    char* path_reportes;        // Archivo de salida para Logger
} t_planif_config;

extern t_log* logger;
extern t_planif_config* config;

// ------------------------- Funciones PCB -------------------------

/** Crea un PCB en NEW con contexto en 0 y estadísticas en 0. */
t_pcb* pcb_crear(uint32_t jid, char* path_script);

/** Libera toda la memoria asociada al PCB. */
void pcb_destruir(t_pcb* pcb);

/**
 * @brief Cambia el estado acumulando el tiempo del estado anterior (NEW/READY),
 *        actualizando la ráfaga/estimación de HRRN al salir de EXEC y contando
 *        las transiciones READY -> EXEC. No loguea.
 * @return El estado anterior (para el log de cambio de estado).
 */
t_estado pcb_mover_estado(t_pcb* pcb, t_estado nuevo_estado);

/** Registra un ALLOC exitoso, suma `tamanio` a mem_dinamica_actual y actualiza max_mem_dinamica. */
void pcb_registrar_alloc(t_pcb* pcb, uint32_t direccion_logica, uint32_t tamanio);

/** Registra un FREE exitoso descontando el tamaño asociado a `direccion_logica`. */
void pcb_registrar_free(t_pcb* pcb, uint32_t direccion_logica);

/** Log obligatorio "## (<JID>) Pasa del estado <ANTERIOR> al estado <ACTUAL>". */
void log_cambio_estado(uint32_t jid, t_estado anterior, t_estado actual);

/** Nombre en MAYÚSCULAS del estado (ej. "READY"). */
char* estado_a_string(t_estado estado);

/** Diferencia en milisegundos entre dos timespec (CLOCK_MONOTONIC). */
uint64_t diff_ms(struct timespec inicio, struct timespec fin);

#endif /* PLANIFICADOR_ESTRUCTURAS_H_ */