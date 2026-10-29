#ifndef PLACA_OFFLOAD_H_
#define PLACA_OFFLOAD_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @file offload.h
 * @brief Archivo de swap de la Placa, dividido en slots del tamaño de una página.
 *        Simula un disco: todos los accesos pasan por un único mutex, así que
 *        nunca hay dos lecturas/escrituras en paralelo, y cada uno espera
 *        RETARDO_OFFLOAD.
 */

void offload_iniciar(void);
void offload_cerrar(void);

/**
 * @brief Reserva `cantidad` slots libres. Es todo o nada.
 * @param slots_out Array de `cantidad` posiciones donde se dejan los slots reservados.
 * @return false si no hay lugar para todos.
 */
bool offload_reservar(uint32_t cantidad, int* slots_out);
void offload_liberar(int slot);

void offload_leer_pagina(int slot, void* destino);
void offload_escribir_pagina(int slot, void* origen);

uint32_t offload_slots_ocupados(void);
uint32_t offload_slots_totales(void);

#endif /* PLACA_OFFLOAD_H_ */
