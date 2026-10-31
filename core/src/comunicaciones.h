#ifndef CORE_COMUNICACIONES_H_
#define CORE_COMUNICACIONES_H_

#include <stdint.h>

/**
 * @file comunicaciones.h
 * @brief El Core es cliente: se conecta al Planificador y a la Placa.
 *
 * CC2 (D-CC2-1): un hilo receptor es el ÚNICO lector de fd_planificador y
 * demultiplexa por opcode. El hilo de ciclo es el único que escribe en
 * fd_planificador y el único que usa fd_placa (Fetch y, desde CC3, la MMU).
 */

extern int fd_planificador;
extern int fd_placa;

/** Conecta al Planificador, hace el handshake como MODULO_CORE. Aborta si falla. */
void conectar_a_planificador(void);

/** Conecta a la Placa, hace el handshake como MODULO_CORE. Aborta si falla. */
void conectar_a_placa(void);

/**
 * @brief Hilo receptor del Planificador (pasar a pthread_create).
 *        PCB_DISPATCH -> slot + sem_dispatch; INT_QUANTUM -> flag de interrupción;
 *        RESPUESTA_OK/RESPUESTA_ALLOC/RESPUESTA_ERROR -> sem_respuesta_syscall
 *        (sólo si hay syscall pendiente; con ERROR además libera el slot);
 *        desconexión/error -> core_detener().
 */
void* hilo_receptor_planificador(void* arg);

/** Desbloquea el recv() del receptor (shutdown del socket) para poder joinearlo. */
void detener_receptor(void);

/**
 * @brief Fetch: pide a la Placa la instrucción `pc` del Job y espera la respuesta.
 * @return String malloc'eado ("" si el PC está fuera de rango), o NULL ante error.
 */
char* pedir_instruccion(uint32_t jid, uint32_t pc);

void cerrar_conexiones(void);

#endif /* CORE_COMUNICACIONES_H_ */
