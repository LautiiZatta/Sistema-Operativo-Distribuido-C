#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>

#include "config.h"
#include "colas.h"
#include "cores.h"
#include "estructuras.h"
#include "largo_plazo.h"
#include "corto_plazo.h"
#include "comunicaciones.h"
#include "servicios.h"
#include "servidor_cores.h"

static void lanzar_hilo(void* (*rutina)(void*), char* nombre) {
    pthread_t hilo;
    if (pthread_create(&hilo, NULL, rutina, NULL) != 0) {
        log_error(logger, "No se pudo crear el hilo de %s", nombre);
        exit(EXIT_FAILURE);
    }
    pthread_detach(hilo);
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [archivo de configuración] [path Job inicial]\n", argv[0]);
        return EXIT_FAILURE;
    }

    // 1. Logger, config y estructuras de planificación
    config_inicializar(argv[1], argv[2]);
    colas_inicializar();
    cores_inicializar();
    largo_plazo_inicializar();

    // 2. Conectar a Placa y Storage (handshakes + logs obligatorios)
    conectar_a_placa();
    conectar_a_storage();

    // 3. Servicios bloqueantes (Loader, Labeler, Logger) y worker de Page Fault
    servicios_inicializar();

    // 4. Job inicial en NEW: toma el JID 0 de proximo_jid(). El path viaja tal
    //    cual se recibió por parámetro (la Placa lo resuelve).
    crear_job(argv[2]);

    // 5. Planificadores: largo plazo (NEW -> READY) y corto plazo (READY -> EXEC)
    lanzar_hilo(hilo_largo_plazo, "largo plazo");
    lanzar_hilo(hilo_corto_plazo, "corto plazo");

    // 6. Servidor de Cores (bloquea para siempre)
    iniciar_servidor_cores();

    // Limpieza (nunca se llega acá en ejecución normal)
    cerrar_conexiones();
    servicios_finalizar();
    largo_plazo_finalizar();
    cores_finalizar();
    colas_finalizar();
    config_finalizar();
    return EXIT_SUCCESS;
}