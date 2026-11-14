#include "comunicaciones.h"
#include "inicializar.h"
#include "filesystem.h"

#include <utils/servidor.h> 
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>

typedef enum {
    CREAR_ARCHIVO = 1,
    LEER_BLOQUE,
    ESCRIBIR_BLOQUE,
    TRUNCAR_ARCHIVO
} t_op_code;

static void* atender_cliente(void* void_args) {
    int cliente_fd = *(int*) void_args;
    free(void_args);

    while (1) {
        int op_code;
        int bytes_recibidos = recv(cliente_fd, &op_code, sizeof(int), 0);
        
        if (bytes_recibidos <= 0) {
            log_info(logger, "El cliente se desconectó del Storage.");
            break;
        }

        switch (op_code) {
            case CREAR_ARCHIVO: {
                log_info(logger, "Solicitud recibida: CREAR_ARCHIVO");
         
                int resultado = 1; // 1 = Éxito
                send(cliente_fd, &resultado, sizeof(int), 0);
                break;
            }
            case LEER_BLOQUE: {
                int nro_bloque;
                recv(cliente_fd, &nro_bloque, sizeof(int), 0);

                void* buffer = malloc(config->tam_bloque);

                procesar_lectura_bloque(nro_bloque, buffer);

                send(cliente_fd, buffer, config->tam_bloque, 0);

                free(buffer);
                break;
            }
            case ESCRIBIR_BLOQUE: {
                int nro_bloque;
                recv(cliente_fd, &nro_bloque, sizeof(int), 0);

                void* buffer = malloc(config->tam_bloque);
                recv(cliente_fd, buffer, config->tam_bloque, 0);

                procesar_escritura_bloque(nro_bloque, buffer);

                usleep(config->retardo_commit * 1000);
                log_info(logger, "Commit realizado para el bloque %d", nro_bloque);

                int status = 1;
                send(cliente_fd, &status, sizeof(int), 0);

                free(buffer);
                break;
            }
            case TRUNCAR_ARCHIVO:
                log_info(logger, "Solicitud recibida: TRUNCAR_ARCHIVO");
                break;
            default:
                log_warning(logger, "Operación desconocida recibida por socket: %d", op_code);
                break;
        }
    }

    close(cliente_fd);
    return NULL;
}

void iniciar_servidor_storage(void) {
    int servidor_fd = iniciar_servidor(config->puerto_escucha); // Función provista por tu utils
    log_info(logger, "Storage escuchando conexiones en el puerto %s", config->puerto_escucha);

    while (1) {
        int* cliente_fd = malloc(sizeof(int));
        *cliente_fd = esperar_cliente(servidor_fd); // Función provista por tu utils

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, cliente_fd);
        pthread_detach(hilo);
    }
}