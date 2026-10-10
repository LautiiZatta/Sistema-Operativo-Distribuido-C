#ifndef PLANIFICADOR_CORTO_PLAZO_H_
#define PLANIFICADOR_CORTO_PLAZO_H_

#include "estructuras.h"

/**
 * @file corto_plazo.h
 * @brief Planificador de corto plazo: Dispatcher + Timer RR.
 */

/** Espera un Job en READY, lo pasa a EXEC y lo despacha al Core. */
void dispatcher(t_core_conectado* core);

/** Manda un paquete RESPUESTA_OK al Core bajo su mutex de envío (P7). */
int enviar_ok_a_core(t_core_conectado* core);

#endif /* PLANIFICADOR_CORTO_PLAZO_H_ */
