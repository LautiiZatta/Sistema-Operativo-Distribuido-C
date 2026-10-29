#include "offload.h"
#include "inicializar.h"

#include <commons/bitarray.h>

#include <fcntl.h>
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

static int fd_offload = -1;
static uint32_t cant_slots = 0;
static t_bitarray* slots_ocupados = NULL;
static pthread_mutex_t mutex_offload = PTHREAD_MUTEX_INITIALIZER;

void offload_iniciar(void) {
    fd_offload = open(config->path_offload, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd_offload == -1 || ftruncate(fd_offload, config->tam_offload) == -1) {
        log_error(logger, "No se pudo crear el Offload en %s", config->path_offload);
        exit(EXIT_FAILURE);
    }

    cant_slots = config->tam_offload / config->tam_pagina;
    uint32_t bytes = (cant_slots + 7) / 8;
    slots_ocupados = bitarray_create_with_mode(calloc(bytes, 1), bytes, LSB_FIRST);

    log_debug(logger, "Offload listo: %s (%u slots de %u bytes)", config->path_offload, cant_slots, config->tam_pagina);
}

void offload_cerrar(void) {
    if (slots_ocupados != NULL) {
        free(slots_ocupados->bitarray);
        bitarray_destroy(slots_ocupados);
    }
    if (fd_offload != -1) {
        close(fd_offload);
    }
}

bool offload_reservar(uint32_t cantidad, int* slots_out) {
    pthread_mutex_lock(&mutex_offload);

    uint32_t encontrados = 0;
    for (uint32_t i = 0; i < cant_slots && encontrados < cantidad; i++) {
        if (!bitarray_test_bit(slots_ocupados, i)) {
            slots_out[encontrados++] = i;
        }
    }

    bool alcanza = encontrados == cantidad;
    if (alcanza) {
        for (uint32_t i = 0; i < cantidad; i++) {
            bitarray_set_bit(slots_ocupados, slots_out[i]);
        }
    }

    pthread_mutex_unlock(&mutex_offload);
    return alcanza;
}

void offload_liberar(int slot) {
    pthread_mutex_lock(&mutex_offload);
    bitarray_clean_bit(slots_ocupados, slot);
    pthread_mutex_unlock(&mutex_offload);
}

void offload_leer_pagina(int slot, void* destino) {
    pthread_mutex_lock(&mutex_offload);
    usleep(config->retardo_offload * 1000);
    if (pread(fd_offload, destino, config->tam_pagina, (off_t) slot * config->tam_pagina) != (ssize_t) config->tam_pagina) {
        log_error(logger, "Error leyendo el slot %d del Offload", slot);
    }
    pthread_mutex_unlock(&mutex_offload);
}

void offload_escribir_pagina(int slot, void* origen) {
    pthread_mutex_lock(&mutex_offload);
    usleep(config->retardo_offload * 1000);
    if (pwrite(fd_offload, origen, config->tam_pagina, (off_t) slot * config->tam_pagina) != (ssize_t) config->tam_pagina) {
        log_error(logger, "Error escribiendo el slot %d del Offload", slot);
    }
    pthread_mutex_unlock(&mutex_offload);
}

uint32_t offload_slots_ocupados(void) {
    pthread_mutex_lock(&mutex_offload);
    uint32_t ocupados = 0;
    for (uint32_t i = 0; i < cant_slots; i++) {
        if (bitarray_test_bit(slots_ocupados, i)) {
            ocupados++;
        }
    }
    pthread_mutex_unlock(&mutex_offload);
    return ocupados;
}

uint32_t offload_slots_totales(void) {
    return cant_slots;
}
