#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

/**
 * @file corto_plazo.h
 * @brief Planificador de corto plazo: hilo dispatcher (READY -> EXEC en un Core
 *        libre) + timer de quantum para RR. FIFO y RR eligen igual (orden de
 *        llegada a READY); RR además lanza un timer por despacho.
 */

/** Hilo dispatcher (pasar a pthread_create). Nunca retorna. */
void* hilo_corto_plazo(void* arg);

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */
