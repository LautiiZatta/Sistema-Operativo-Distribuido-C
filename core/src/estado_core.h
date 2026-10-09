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
 */

/**
 * @struct t_job_actual
 * @brief Slot de traspaso del Job despachado. Lo llena el receptor con el
 *        PCB_DISPATCH y lo toma el ciclo después de sem_dispatch.
 */
typedef struct {
    uint32_t jid;
    t_contexto contexto;
    char* path_script;   //!< malloc; el ciclo se queda con la propiedad al tomarlo.
    bool en_ejecucion;   //!< true desde el dispatch hasta que el Job sale del Core.
} t_job_actual;

extern t_job_actual job_actual;           //!< Protegido por mutex_job.
extern bool hay_interrupcion;             //!< Protegido por mutex_interrupcion.
extern uint32_t jid_interrupcion;         //!< Protegido por mutex_interrupcion.

extern pthread_mutex_t mutex_job;
extern pthread_mutex_t mutex_interrupcion;

extern sem_t sem_dispatch;                //!< Receptor -> ciclo: llegó un Job.
extern sem_t sem_respuesta_syscall;       //!< Receptor -> ciclo: llegó RESPUESTA_OK.

void estado_core_inicializar(void);
void estado_core_destruir(void);

/** true mientras la conexión con el Planificador siga viva y no hubo error fatal. */
bool core_esta_activo(void);

/** Marca el fin del Core y despierta al ciclo (sem_dispatch y sem_respuesta_syscall). */
void core_detener(void);

/**
 * @brief Saca el Job del Core: limpia el slot y el flag de interrupción bajo mutex.
 *        Se llama ANTES de devolver el contexto, así una INT_QUANTUM tardía para
 *        ese JID se descarta y un dispatch nuevo no se pisa.
 */
void job_liberar(void);

#endif /* CORE_ESTADO_CORE_H_ */
