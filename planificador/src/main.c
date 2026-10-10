#include <stdlib.h>
#include <stdio.h>
#include <pthread.h>
#include <semaphore.h>

#include "config.h"
#include "colas.h"
#include "estructuras.h"
#include "largo_plazo.h"
#include "comunicaciones.h"

int main(int argc, char* argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Uso: %s [archivo de configuración] [path Job inicial]\n", argv[0]);
        return EXIT_FAILURE;
    }

    // 1. Inicializar logger, config completo
    config_inicializar(argv[1], argv[2]);
    colas_inicializar();

    // 2. Conectar a Placa y Storage (handshakes + logs obligatorios)
    conectar_a_placa();
    conectar_a_storage();

    // 3. Crear Job Inicial en NEW (toma el JID 0 de proximo_jid: P4) -> el hilo
    //    de largo plazo lo mueve a READY. pcb_push_new ya hace el sem_post (P5).
    t_pcb* pcb_inicial = pcb_crear(proximo_jid(), argv[2]);
    pcb_push_new(pcb_inicial);

    // 4. Iniciar hilo de largo plazo (NEW -> READY)
    pthread_t hilo_largo;
    if (pthread_create(&hilo_largo, NULL, hilo_largo_plazo, NULL) != 0) {
        log_error(logger, "No se pudo crear el hilo de largo plazo");
        return EXIT_FAILURE;
    }
    pthread_detach(hilo_largo);

    // 5. Iniciar servidor de Cores (bloquea para siempre)
    iniciar_servidor_cores();  // Nunca retorna

    // Limpieza (nunca se llega acá en ejecución normal)
    config_finalizar();
    colas_finalizar();
    return EXIT_SUCCESS;
}