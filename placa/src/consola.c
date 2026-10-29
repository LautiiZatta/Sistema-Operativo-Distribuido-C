#include "consola.h"
#include "inicializar.h"
#include "memoria.h"

#include <commons/string.h>

#include <pthread.h>
#include <readline/history.h>
#include <readline/readline.h>
#include <stdio.h>
#include <stdlib.h>

static void* leer_comandos(void* arg) {
    (void) arg;
    char* linea;
    while ((linea = readline("")) != NULL) {
        string_trim(&linea);

        if (string_equals_ignore_case(linea, "INFO")) {
            memoria_imprimir_info();
        } else if (string_equals_ignore_case(linea, "TLS")) {
            memoria_imprimir_tls();
        } else if (!string_is_empty(linea)) {
            printf("Comando desconocido: %s (comandos: INFO, TLS)\n", linea);
        }

        if (!string_is_empty(linea)) {
            add_history(linea);
        }
        free(linea);
    }
    return NULL;
}

void iniciar_consola(void) {
    // si readline maneja las señales, un SIGTERM/SIGINT no cierra la Placa
    rl_catch_signals = 0;
    rl_catch_sigwinch = 0;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, leer_comandos, NULL) != 0) {
        log_error(logger, "No se pudo crear el hilo de la consola");
        return;
    }
    pthread_detach(hilo);
}
