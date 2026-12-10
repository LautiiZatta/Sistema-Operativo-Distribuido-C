#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>

#include "inicializar.h"
#include "comunicaciones.h"
#include "filesystem.h"
#include "consola.h"

static void* hilo_servidor(void* arg) {
    (void) arg;
    iniciar_servidor_storage();
    return NULL;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [archivo de configuracion]\n", argv[0]);
        return EXIT_FAILURE;
    }

    inicializar(argv[1]);
    inicializar_filesystem();

    pthread_t servidor;
    pthread_create(&servidor, NULL, hilo_servidor, NULL);
    pthread_detach(servidor);

    consola_ejecutar();  /* bloquea hasta EOF (Ctrl+D) */

    finalizar_filesystem();
    finalizar();
    return EXIT_SUCCESS;
}
