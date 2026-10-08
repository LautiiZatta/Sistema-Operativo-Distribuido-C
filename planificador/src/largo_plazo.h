#ifndef PLANIFICADOR_LARGO_PLAZO_H_
#define PLANIFICADOR_LARGO_PLAZO_H_

/**
 * @file largo_plazo.h
 * @brief Planificador de largo plazo: mueve Jobs de NEW a READY según grado de multiprogramación.
 *        En CC2: grado infinito (no hay memoria), pasa inmediato FIFO.
 */

void* hilo_largo_plazo(void* arg);

#endif /* PLANIFICADOR_LARGO_PLAZO_H_ */