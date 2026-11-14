#include <stdlib.h>
#include <stdio.h>

#include "inicializar.h"
#include "comunicaciones.h"
#include "filesystem.h"
#include "bitmap.h"

int main(int argc, char* argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Uso: %s [archivo de configuración]\n", argv[0]);
        return EXIT_FAILURE;
    }

    inicializar(argv[1]);
    inicializar_filesystem();

    iniciar_servidor_storage();  
    finalizar_bitmap();
    finalizar();
    
    return EXIT_SUCCESS;
}