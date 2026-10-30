#include "estructuras.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <commons/string.h>

t_pcb* pcb_crear(uint32_t jid, char* path_script) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->jid = jid;
    pcb->estado = NEW;
    memset(&pcb->contexto, 0, sizeof(t_contexto));  // registros en 0 (enunciado)
    pcb->path_script = string_duplicate(path_script);

    clock_gettime(CLOCK_MONOTONIC, &pcb->ts_creacion);
    pcb->ts_ingreso_estado = pcb->ts_creacion;

    pcb->tiempo_acum_new_ms = 0;
    pcb->tiempo_acum_ready_ms = 0;
    pcb->mem_dinamica_actual = 0;
    pcb->max_mem_dinamica = 0;
    pcb->asignaciones = list_create();
    pcb->cant_syscalls = 0;
    pcb->cant_page_faults = 0;
    pcb->cant_transiciones_re = 0;

    pcb->estimacion_proxima_rafaga = config != NULL ? (double) config->estimacion_inicial : 0.0;
    pcb->rafaga_actual_acum_ms = 0;
    pcb->ultima_prioridad_hrrn = 1.0;
    return pcb;
}

void pcb_destruir(t_pcb* pcb) {
    if (pcb == NULL) return;
    if (pcb->asignaciones != NULL) {
        list_destroy_and_destroy_elements(pcb->asignaciones, free);
    }
    free(pcb->path_script);
    free(pcb);
}

t_estado pcb_mover_estado(t_pcb* pcb, t_estado nuevo_estado) {
    struct timespec ahora;
    clock_gettime(CLOCK_MONOTONIC, &ahora);

    t_estado anterior = pcb->estado;
    uint64_t transcurrido = diff_ms(pcb->ts_ingreso_estado, ahora);
    if (anterior == NEW) {
        pcb->tiempo_acum_new_ms += transcurrido;
    } else if (anterior == READY) {
        pcb->tiempo_acum_ready_ms += transcurrido;
    } else if (anterior == EXEC) {
        pcb->rafaga_actual_acum_ms += transcurrido;
        if (nuevo_estado == BLOCKED && config != NULL) {
            double r_n = (double) pcb->rafaga_actual_acum_ms;
            double alfa = config->hrrn_alfa;
            pcb->estimacion_proxima_rafaga = alfa * r_n + (1.0 - alfa) * pcb->estimacion_proxima_rafaga;
            pcb->rafaga_actual_acum_ms = 0;
        }
    }
    if (anterior == READY && nuevo_estado == EXEC) {
        pcb->cant_transiciones_re++;
    }

    pcb->estado = nuevo_estado;
    pcb->ts_ingreso_estado = ahora;
    return anterior;
}

void pcb_registrar_alloc(t_pcb* pcb, uint32_t direccion_logica, uint32_t tamanio) {
    t_asignacion_memoria* asig = malloc(sizeof(t_asignacion_memoria));
    asig->direccion_logica = direccion_logica;
    asig->tamanio = tamanio;
    list_add(pcb->asignaciones, asig);

    pcb->mem_dinamica_actual += tamanio;
    if (pcb->mem_dinamica_actual > pcb->max_mem_dinamica) {
        pcb->max_mem_dinamica = pcb->mem_dinamica_actual;
    }
}

void pcb_registrar_free(t_pcb* pcb, uint32_t direccion_logica) {
    for (int i = 0; i < list_size(pcb->asignaciones); i++) {
        t_asignacion_memoria* asig = list_get(pcb->asignaciones, i);
        if (asig->direccion_logica == direccion_logica) {
            if (pcb->mem_dinamica_actual >= asig->tamanio) {
                pcb->mem_dinamica_actual -= asig->tamanio;
            } else {
                pcb->mem_dinamica_actual = 0;
            }
            list_remove_and_destroy_element(pcb->asignaciones, i, free);
            return;
        }
    }
}

void log_cambio_estado(uint32_t jid, t_estado anterior, t_estado actual) {
    log_info(logger, "## (%u) Pasa del estado %s al estado %s",
             jid, estado_a_string(anterior), estado_a_string(actual));
}

char* estado_a_string(t_estado estado) {
    switch (estado) {
    case NEW:     return "NEW";
    case READY:   return "READY";
    case EXEC:    return "EXEC";
    case BLOCKED: return "BLOCKED";
    case EXIT:    return "EXIT";
    default:      return "DESCONOCIDO";
    }
}

uint64_t diff_ms(struct timespec inicio, struct timespec fin) {
    int64_t ms = (int64_t) (fin.tv_sec - inicio.tv_sec) * 1000 +
                 (fin.tv_nsec - inicio.tv_nsec) / 1000000;
    return ms > 0 ? (uint64_t) ms : 0;
}