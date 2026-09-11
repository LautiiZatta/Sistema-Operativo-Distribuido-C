#include <stdlib.h>
#include <stdio.h>

#include "inicializar.h"
#include "comunicaciones.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [archivo de configuración] [path Job inicial]\n", argv[0]);
        return EXIT_FAILURE;
    }

    inicializar(argv[1], argv[2]);

    // Primero las conexiones salientes (Placa y Storage deben estar levantados),
    // recién después abrimos el servidor para los Cores.
    conectar_a_placa();
    conectar_a_storage();

    iniciar_servidor_cores();  // bloquea aceptando conexiones

    finalizar();
    return EXIT_SUCCESS;
}