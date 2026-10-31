#ifndef PLANIFICADOR_CORES_H_
#define PLANIFICADOR_CORES_H_

#include "estructuras.h"

/**
 * @file cores.h
 * @brief Registro de Cores conectados y de Cores libres, todo bajo mutex_cores.
 *        Un Core libre se espera con una condition variable (cond_core_libre),
 *        así una desconexión nunca deja "tokens" huérfanos como un semáforo.
 */

/**
 * @struct t_despacho
 * @brief Copia de lo necesario para mandar un PCB_DISPATCH sin tocar el PCB
 *        fuera de mutex_cores (el Job puede volver y liberarse en paralelo).
 */
typedef struct {
    uint32_t jid;
    t_contexto contexto;
    char* path_script;          //!< malloc; lo libera el caller.
    uint32_t nro_despacho;
    double prioridad_hrrn;      //!< RR calculado si el algoritmo es HRRN.
    double estimacion_rafaga;   //!< Estimación de próxima ráfaga S_n en ms.
} t_despacho;

void cores_inicializar(void);
void cores_finalizar(void);

/** Crea el Core, lo agrega a conectados y a libres, y avisa a quien espere uno. */
t_core_conectado* core_registrar(int fd, char* id);

/**
 * @brief Saca al Core del registro, espera a quien esté enviando por su fd, cierra
 *        el fd y libera la estructura.
 * @return El Job que estaba ejecutando (el caller lo devuelve a READY), o NULL.
 */
t_pcb* core_desconectar(t_core_conectado* core);

/**
 * @brief Bloquea hasta que haya un Core libre, lo reserva, elige el Job con
 *        `sacar_de_ready` y lo pasa a EXEC en ese Core (nuevo nro de despacho).
 * @return El Core con su mutex_envio TOMADO: el caller loguea el cambio de
 *         estado, envía el PCB_DISPATCH y recién ahí lo suelta. NULL (sin
 *         lock tomado) si READY estaba vacía.
 */
t_core_conectado* core_asignar_job(t_pcb* (*sacar_de_ready)(void), t_despacho* despacho);

/**
 * @brief Para el timer RR: si el Core sigue conectado y ejecutando el MISMO
 *        despacho, toma su mutex_envio y retorna true (el caller envía y suelta).
 */
bool core_tomar_envio_si_vigente(t_core_conectado* core, uint32_t nro_despacho);

/**
 * @brief Saca el Job del Core si es `jid` (el Core queda ocupado hasta core_marcar_libre).
 * @return El PCB (el caller pasa a ser su dueño) o NULL si no ejecutaba ese JID.
 */
t_pcb* core_tomar_job(t_core_conectado* core, uint32_t jid);

/**
 * @brief Obtiene el PCB en ejecución de `core` si su JID coincide con `jid`,
 *        SIN desvincularlo del Core (para syscalls no bloqueantes ALLOC y FREE).
 * @return El PCB en ejecución o NULL si no coincide.
 */
t_pcb* core_obtener_job_en_ejecucion(t_core_conectado* core, uint32_t jid);

/** Cuenta una syscall del Job en ejecución. false si el Core no tiene Job. */
bool core_contar_syscall(t_core_conectado* core, uint32_t* jid);

/** Vuelve a poner al Core en la lista de libres y avisa al dispatcher. */
void core_marcar_libre(t_core_conectado* core);

/** Manda RESPUESTA_OK al Core bajo su mutex_envio. Retorna 0 si OK. */
int core_enviar_ok(t_core_conectado* core);

/** Manda RESPUESTA_ALLOC { direccion_logica } al Core bajo su mutex_envio. Retorna 0 si OK. */
int core_enviar_alloc_ok(t_core_conectado* core, uint32_t direccion_logica);

/** Manda RESPUESTA_ERROR al Core bajo su mutex_envio. Retorna 0 si OK. */
int core_enviar_error(t_core_conectado* core);

#endif /* PLANIFICADOR_CORES_H_ */