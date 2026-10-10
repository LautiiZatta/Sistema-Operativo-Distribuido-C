#ifndef PLANIFICADOR_COLAS_H_
#define PLANIFICADOR_COLAS_H_

#include "estructuras.h"

/**
 * @file colas.h
 * @brief Colas sincronizadas del Planificador (thread-safe con mutex + semáforos).
 */

void colas_inicializar(void);
void colas_finalizar(void);

// --- Cola NEW ---
/** Encola y hace exactamente un sem_post(sem_new) (P5). */
void pcb_push_new(t_pcb* pcb);
t_pcb* pcb_pop_new(void);           // Requiere sem_wait(&sem_new) antes

// --- Cola READY ---
/** Encola y hace exactamente un sem_post(sem_ready) (P5). */
void pcb_push_ready(t_pcb* pcb);
t_pcb* pcb_pop_ready(void);         // Requiere sem_wait(&sem_ready) antes

// --- Cola EXEC ---
void pcb_push_exec(t_pcb* pcb);
t_pcb* pcb_pop_exec(void);
/** Busca por JID en EXEC. Requiere tener mutex_exec tomado (no lo toma: P2). */
t_pcb* pcb_buscar_en_exec_sin_lock(uint32_t jid);
/** Saca el JID de EXEC. Requiere tener mutex_exec tomado (no lo toma: P2). */
void pcb_remover_de_exec_sin_lock(uint32_t jid);

// --- Cola EXIT ---
void pcb_push_exit(t_pcb* pcb);
t_pcb* pcb_pop_exit(void);

// --- JID Global ---
uint32_t proximo_jid(void);

#endif /* PLANIFICADOR_COLAS_H_ */