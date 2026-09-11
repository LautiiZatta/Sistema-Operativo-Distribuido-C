#include <stdlib.h>
#include <stdio.h>

#include "inicializar.h"
#include "comunicaciones.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [archivo de configuración] [identificador]\n", argv[0]);
        return EXIT_FAILURE;
    }

    inicializar(argv[1], argv[2]);

    // El Core es cliente del Planificador y de la Placa (ver diagrama de arquitectura).
    conectar_a_planificador();
    conectar_a_placa();

    // Prueba de serialización pedida por CC1: un paquete con varios campos.
    enviar_paquete_prueba(fd_planificador, "Planificador");
    enviar_paquete_prueba(fd_placa, "Placa");

    // CC1 termina acá. Mantenemos viva la conexión con el Planificador:
    // desde CC2, por acá va a llegar el JID + contexto para arrancar el ciclo.
    escuchar_planificador();

    cerrar_conexiones();
    finalizar();
    return EXIT_SUCCESS;
}
