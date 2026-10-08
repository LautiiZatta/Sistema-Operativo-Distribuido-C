#include "estructuras.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <commons/string.h>

t_pcb* pcb_crear(uint32_t jid, char* path_script) {
    t_pcb* pcb = malloc(sizeof(t_pcb));
    pcb->jid = jid;
    pcb->estado = NEW;
    contexto_inicializar(&pcb->contexto);
    pcb->path_script = string_duplicate(path_script);

    clock_gettime(CLOCK_MONOTONIC, &pcb->ts_new_ingreso);
    pcb->ts_ready_ingreso = (struct timespec){0, 0};
    pcb->ts_exec_ingreso = (struct timespec){0, 0};

    pcb->tiempo_total_exec_ms = 0;
    pcb->tiempo_acum_ready_ms = 0;
    pcb->tiempo_acum_new_ms = 0;
    pcb->max_mem_dinamica = 0;
    pcb->cant_syscalls = 0;
    pcb->cant_page_faults = 0;
    pcb->cant_transiciones_re = 0;

    pcb->timer_thread = 0;
    pcb->timer_activo = false;

    return pcb;
}

void pcb_destruir(t_pcb* pcb) {
    if (pcb == NULL) return;
    free(pcb->path_script);
    free(pcb);
}

void contexto_inicializar(t_contexto* ctx) {
    if (ctx == NULL) return;
    memset(ctx, 0, sizeof(t_contexto));
}

void contexto_copiar(t_contexto* dst, t_contexto* src) {
    if (dst == NULL || src == NULL) return;
    memcpy(dst, src, sizeof(t_contexto));
}

void pcb_mover_estado(t_pcb* pcb, t_estado nuevo_estado) {
    if (pcb == NULL) return;

    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);

    // Acumular tiempo en estado anterior
    if (pcb->estado == READY && pcb->ts_ready_ingreso.tv_sec != 0) {
        pcb->tiempo_acum_ready_ms += diff_ms(pcb->ts_ready_ingreso, now);
    } else if (pcb->estado == NEW && pcb->ts_new_ingreso.tv_sec != 0) {
        pcb->tiempo_acum_new_ms += diff_ms(pcb->ts_new_ingreso, now);
    } else if (pcb->estado == EXEC && pcb->ts_exec_ingreso.tv_sec != 0) {
        pcb->tiempo_total_exec_ms += diff_ms(pcb->ts_exec_ingreso, now);
    }

    pcb->estado = nuevo_estado;

    // Inicializar timestamp del nuevo estado
    if (nuevo_estado == NEW) {
        pcb->ts_new_ingreso = now;
    } else if (nuevo_estado == READY) {
        pcb->ts_ready_ingreso = now;
    } else if (nuevo_estado == EXEC) {
        pcb->ts_exec_ingreso = now;
    }
}

// Helper para diff_ms (duplicado para evitar dependencia circular, idealmente en utilitario)
static uint64_t diff_ms(struct timespec inicio, struct timespec fin) {
    return (uint64_t)(fin.tv_sec - inicio.tv_sec) * 1000 +
           (fin.tv_nsec - inicio.tv_nsec) / 1000000;
}