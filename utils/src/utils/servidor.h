#ifndef UTILS_SERVIDOR_H_
#define UTILS_SERVIDOR_H_

#include <commons/log.h>

/**
 * @file servidor.h
 * @brief Servidor multihilo genérico para el Checkpoint 1.
 *
 * Modelo: un hilo de kernel (pthread) por cada cliente aceptado, para que un
 * recv() bloqueante de un cliente no frene ni el accept() ni a los demás
 * (design.md D1). Los hilos de atención se hacen `pthread_detach`: nadie los
 * joinea (D2). La lista de clientes conectados se protege con un mutex
 * (D3 / preguntas_coloquio.md Q5).
 *
 * Comportamiento CC1: acepta, hace el handshake de identificación, loguea
 * "## Módulo: <NOMBRE>" y responde con un eco a cada PAQUETE_PRUEBA.
 * Desde CC2, cada módulo reemplaza esto por su propio comunicaciones.c con la
 * lógica de negocio.
 */

/**
 * @brief Levanta el servidor y bloquea aceptando conexiones para siempre.
 * @param puerto          Puerto de escucha (string, tomado del config).
 * @param nombre_servidor Nombre del módulo para los logs (ej. "Placa").
 * @param logger          Logger del módulo (los logs obligatorios van acá).
 * @note Hace exit(EXIT_FAILURE) si no puede abrir el puerto.
 */
void servidor_multihilo_cc1(char* puerto, char* nombre_servidor, t_log* logger);

#endif /* UTILS_SERVIDOR_H_ */
