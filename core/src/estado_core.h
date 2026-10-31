#ifndef CORE_ESTADO_CORE_H_
#define CORE_ESTADO_CORE_H_

#include <utils/protocolo.h>

#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include <stdint.h>

/**
 * @file estado_core.h
 * @brief Estado compartido entre el hilo receptor y el hilo de ciclo (D-CC2-1).
 *
 * Orden de locks (para no tener deadlock): siempre mutex_job y DESPUÉS
 * mutex_interrupcion. Nunca se hace send/recv/log con un mutex tomado.
 * mutex_job protege también core_activo y esperando_respuesta_syscall.
 */

/**
 * @struct t_job_actual
 * @brief Slot de traspaso del Job despachado. Lo llena el receptor con el
 *        PCB_DISPATCH y lo toma el ciclo después de sem_dispatch.
 */
typedef struct {
    uint32_t jid;
    t_contexto contexto;
    bool en_ejecucion;   //!< true desde el dispatch hasta que el Job sale del Core.
} t_job_actual;

extern t_job_actual job_actual;           //!< Protegido por mutex_job.
extern bool hay_interrupcion;             //!< Protegido por mutex_interrupcion.
extern uint32_t jid_interrupcion;         //!< Protegido por mutex_interrupcion.

extern pthread_mutex_t mutex_job;
extern pthread_mutex_t mutex_interrupcion;

extern sem_t sem_dispatch;                //!< Receptor -> ciclo: llegó un Job.
extern sem_t sem_respuesta_syscall;       //!< Receptor -> ciclo: llegó la respuesta de la syscall.

/**
 * @struct t_respuesta_syscall
 * @brief Respuesta del Planificador a una syscall no bloqueante, tal como la
 *        dejó el receptor: RESPUESTA_OK, RESPUESTA_ALLOC{dl} o RESPUESTA_ERROR.
 */
typedef struct {
    t_cod_op cod_op;
    uint32_t valor;   //!< Dirección lógica si cod_op == RESPUESTA_ALLOC; 0 si no.
} t_respuesta_syscall;

void estado_core_inicializar(void);
void estado_core_destruir(void);

/** true mientras la conexión con el Planificador siga viva y no hubo error fatal. */
bool core_esta_activo(void);

/**
 * @brief El ciclo avisa que va a mandar una syscall y espera su respuesta.
 *        Se llama ANTES del send, así la respuesta nunca llega antes que la marca.
 */
void syscall_marcar_pendiente(void);

/**
 * @brief El receptor entrega una respuesta (OK / ALLOC / ERROR): si había una
 *        syscall pendiente la guarda y despierta al ciclo (sem_respuesta_syscall).
 *
 * Con RESPUESTA_ERROR el Planificador ya sacó al Job del Core (ej. ALLOC sin
 * espacio -> lo finaliza y marca el Core libre), así que el slot se libera acá
 * mismo, bajo mutex_job: si lo hiciera el ciclo después, un PCB_DISPATCH que llega
 * detrás del ERROR encontraría el slot ocupado y se descartaría.
 * @return false si la respuesta no fue pedida (el caller la descarta con WARNING).
 */
bool syscall_entregar_respuesta(t_cod_op cod_op, uint32_t valor);

/** Última respuesta entregada por el receptor (leer después de sem_respuesta_syscall). */
t_respuesta_syscall syscall_obtener_respuesta(void);

/** Marca el fin del Core y despierta al ciclo (sem_dispatch y sem_respuesta_syscall). */
void core_detener(void);

/**
 * @brief Saca el Job del Core: limpia el slot y el flag de interrupción bajo mutex.
 *        Se llama ANTES de devolver el contexto, así una INT_QUANTUM tardía para
 *        ese JID se descarta y un dispatch nuevo no se pisa.
 */
void job_liberar(void);

#endif /* CORE_ESTADO_CORE_H_ */
