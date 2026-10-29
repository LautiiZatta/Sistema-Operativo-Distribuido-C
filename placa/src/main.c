#include <stdlib.h>
#include <stdio.h>

#include "inicializar.h"
#include "comunicaciones.h"
#include "consola.h"
#include "instrucciones.h"
#include "memoria.h"
#include "offload.h"

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [archivo de configuración]\n", argv[0]);
        return EXIT_FAILURE;
    }

    inicializar(argv[1]);
    instrucciones_iniciar();
    offload_iniciar();
    memoria_iniciar();
    iniciar_consola();

    iniciar_servidor_placa();  // bloquea aceptando conexiones

    memoria_cerrar();
    offload_cerrar();
    finalizar();
    return EXIT_SUCCESS;
}
