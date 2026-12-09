#ifndef PLANIFICADOR_SERVICIOS_H_
#define PLANIFICADOR_SERVICIOS_H_

#include "estructuras.h"

/**
 * @file servicios.h
 * @brief Servicios propios bloqueantes del Planificador (Loader, Labeler, Logger)
 *        y workers de atención de Page Faults y de Checkpoints (pedidos al
 *        Storage). Cada servicio tiene su propia cola
 *        FIFO y atiende una única petición por vez.
 */

typedef struct {
    t_pcb* pcb;
    char* nombre_archivo;       //!< malloc (solo usado en LOAD_BATCH; NULL en LABEL y REPORT).
    uint32_t tamanio_total;
    uint32_t cant_rangos;
    t_rango_fisico* rangos;     //!< malloc de `cant_rangos` elementos; lo libera el worker.
} t_pedido_servicio;

typedef struct {
    t_pcb* pcb;
    uint32_t nro_pagina;
} t_pedido_page_fault;

typedef struct {
    t_pcb* pcb;
    t_sys_checkpoint* syscall;  //!< Lo libera el worker.
} t_pedido_checkpoint;

/** Inicializa las colas FIFO, semáforos y lanza los hilos workers. */
void servicios_inicializar(void);

/** Libera colas y semáforos de los servicios. */
void servicios_finalizar(void);

/** Encola un pedido en el servicio Loader (LOAD_BATCH). Transfiere propiedad de `nombre_archivo` y `rangos`. */
void servicios_encolar_loader(t_pcb* pcb, char* nombre_archivo, uint32_t tamanio_total,
                              uint32_t cant_rangos, t_rango_fisico* rangos);

/** Encola un pedido en el servicio Labeler (LABEL). Transfiere propiedad de `rangos`. */
void servicios_encolar_labeler(t_pcb* pcb, uint32_t tamanio_total,
                               uint32_t cant_rangos, t_rango_fisico* rangos);

/** Encola un pedido en el servicio Logger (REPORT). Transfiere propiedad de `rangos`. */
void servicios_encolar_logger(t_pcb* pcb, uint32_t tamanio_total,
                              uint32_t cant_rangos, t_rango_fisico* rangos);

/** Encola un pedido de carga de página por Page Fault. */
void servicios_encolar_page_fault(t_pcb* pcb, uint32_t nro_pagina);

/** Encola un pedido de Checkpoint (SAVE / LOAD / DELETE) al Storage. Transfiere propiedad de `syscall`. */
void servicios_encolar_checkpoint(t_pcb* pcb, t_sys_checkpoint* syscall);

#endif /* PLANIFICADOR_SERVICIOS_H_ */