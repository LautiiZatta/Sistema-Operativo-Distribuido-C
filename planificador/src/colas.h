#ifndef PLANIFICADOR_COLAS_H_
#define PLANIFICADOR_COLAS_H_

#include "estructuras.h"

#include <semaphore.h>

/**
 * @file colas.h
 * @brief Colas NEW y READY (mutex propio cada una) + generador de JID.
 *        EXEC no es una cola: el Job en ejecución vive en su t_core_conectado.
 *        EXIT tampoco: al finalizar, el PCB se libera (largo_plazo.c).
 */

extern sem_t sem_new;    //!< Un token por Job en NEW (exactamente un post por push).
extern sem_t sem_ready;  //!< Un token por Job en READY (exactamente un post por push).

void colas_inicializar(void);
void colas_finalizar(void);

/** Encola en NEW y hace exactamente un sem_post(sem_new). */
void pcb_push_new(t_pcb* pcb);
/** Desencola de NEW (FIFO). Requiere haber consumido un token de sem_new. */
t_pcb* pcb_pop_new(void);

/** Encola en READY y hace exactamente un sem_post(sem_ready). */
void pcb_push_ready(t_pcb* pcb);
/** Desencola de READY (FIFO). Requiere haber consumido un token de sem_ready. */
t_pcb* pcb_pop_ready(void);

/** JID siguiente: 0 para el Job inicial, 1, 2, ... para los INIT_JOB. */
uint32_t proximo_jid(void);

#endif /* PLANIFICADOR_COLAS_H_ */
