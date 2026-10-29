#ifndef PLACA_MEMORIA_H_
#define PLACA_MEMORIA_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @file memoria.h
 * @brief Memoria de usuario: paginación bajo demanda con memoria virtual,
 *        asignación dinámica y reemplazo global (LRU o CLOCK-M).
 *
 * Estructuras:
 *  - memoria_datos: un único bloque contiguo (void*) de TAM_MEMORIA bytes.
 *  - marcos: qué JID/página ocupa cada marco.
 *  - una tabla de páginas por Job, fuera de memoria_datos.
 *
 * Todas las estructuras comparten mutex_memoria. Los retardos (RETARDO_MEMORIA)
 * se esperan fuera del lock para no frenar a los demás hilos.
 */

typedef enum {
    MARCO_OK,
    MARCO_PAGE_FAULT,
    MARCO_INVALIDO,   //!< el JID no existe o la página no pertenece a una asignación vigente
} t_resultado_marco;

void memoria_iniciar(void);
void memoria_cerrar(void);

bool memoria_crear_job(uint32_t jid);
void memoria_finalizar_job(uint32_t jid);

/** @return false si no hay lugar en el Offload para respaldar las páginas. */
bool memoria_asignar(uint32_t jid, uint32_t tamanio, uint32_t* direccion_logica);
bool memoria_liberar(uint32_t jid, uint32_t direccion_logica);

/** Si la página está residente devuelve el marco y la deja lockeada. */
t_resultado_marco memoria_obtener_marco(uint32_t jid, uint32_t pagina, uint32_t* marco);

/** Trae la página a memoria; si no hay marcos libres elige una víctima. */
bool memoria_cargar_pagina(uint32_t jid, uint32_t pagina);

bool memoria_leer(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void* destino);
bool memoria_escribir(uint32_t jid, uint32_t direccion_fisica, uint32_t tamanio, void* origen);

void memoria_deslockear(uint32_t jid);

/** Comandos de consola. */
void memoria_imprimir_info(void);
void memoria_imprimir_tls(void);

#endif /* PLACA_MEMORIA_H_ */
