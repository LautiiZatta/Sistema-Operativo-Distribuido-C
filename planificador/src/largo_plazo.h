#ifndef PLANIFICADOR_LARGO_PLAZO_H_
#define PLANIFICADOR_LARGO_PLAZO_H_

#include "estructuras.h"

/**
 * @file largo_plazo.h
 * @brief Planificador de largo plazo: NEW -> READY (FIFO) respetando el grado
 *        de multiprogramación, y finalización de Jobs (EXEC -> EXIT).
 *        Un Job "ocupa grado" desde que se crea en la Placa (CREAR_JOB) hasta que
 *        se finaliza en ella (FINALIZAR_JOB): READY + EXEC + BLOCKED.
 */

/** Inicializa el semáforo contador del grado (GRADO_MULTIPROGRAMACION). */
void largo_plazo_inicializar(void);
void largo_plazo_finalizar(void);

/** Crea un Job en NEW: log obligatorio y push (el hilo de largo plazo lo admite). */
void crear_job(char* path_script);

/** Hilo de largo plazo (pasar a pthread_create). Nunca retorna. */
void* hilo_largo_plazo(void* arg);

/**
 * @brief -> EXIT: logs obligatorios, FINALIZAR_JOB a la Placa, libera el PCB
 *        y el lugar en el grado. El caller tiene que ser el dueño del PCB.
 */
void finalizar_job(t_pcb* pcb, char* motivo);

/** Motivos de fin de Job que se loguean en "finalizó su ejecución con motivo de ...". */
#define MOTIVO_FIN_EXIT "EXIT"
#define MOTIVO_FIN_ERROR_CREACION "ERROR_CREACION"
#define MOTIVO_FIN_SIN_MEMORIA "SIN_MEMORIA"
#define MOTIVO_FIN_SIN_ESPACIO_STORAGE "SIN_ESPACIO_STORAGE"
#define MOTIVO_FIN_DIRECTORIO_LLENO "DIRECTORIO_LLENO"
#define MOTIVO_FIN_CHECKPOINT_INEXISTENTE "CHECKPOINT_INEXISTENTE"
#define MOTIVO_FIN_ERROR_STORAGE "ERROR_STORAGE"
#define MOTIVO_FIN_ERROR_MEMORIA "ERROR_MEMORIA"

#endif /* PLANIFICADOR_LARGO_PLAZO_H_ */