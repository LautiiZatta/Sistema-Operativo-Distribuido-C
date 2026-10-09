#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>

#include "inicializar.h"
#include "comunicaciones.h"
#include "estado_core.h"
#include "ciclo_instruccion.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [archivo de configuración] [identificador]\n", argv[0]);
        return EXIT_FAILURE;
    }

    inicializar(argv[1], argv[2]);

    // El Core es cliente del Planificador y de la Placa (ver diagrama de arquitectura).
    conectar_a_planificador();
    conectar_a_placa();

    estado_core_inicializar();

    // Hilo receptor: único lector del socket del Planificador (D-CC2-1).
    pthread_t receptor;
    if (pthread_create(&receptor, NULL, hilo_receptor_planificador, NULL) != 0) {
        log_error(logger, "No se pudo crear el hilo receptor del Planificador");
        cerrar_conexiones();
        estado_core_destruir();
        finalizar();
        return EXIT_FAILURE;
    }

    // El ciclo de instrucción corre en el hilo principal hasta que el Core se detiene.
    ciclo_instruccion_ejecutar();

    detener_receptor();
    pthread_join(receptor, NULL);

    cerrar_conexiones();
    estado_core_destruir();
    finalizar();
    return EXIT_SUCCESS;
}
