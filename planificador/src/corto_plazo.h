#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

#include "estructuras.h"

/**
 * @file corto_plazo.h
 * @brief Planificador de corto plazo: Dispatcher + Timer RR.
 */

void dispatcher(int fd_core_libre);

void* timer_quantum(void* arg);

void cancelar_timer_job(uint32_t jid);

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */