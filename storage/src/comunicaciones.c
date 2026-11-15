#include "comunicaciones.h"
#include "inicializar.h"
#include "filesystem.h"
#include "directory.h"

#include <utils/servidor.h> 
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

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
                int largo_nombre;
                recv(cliente_fd, &largo_nombre, sizeof(int), 0);

                char* nombre_archivo = malloc(largo_nombre + 1);
                recv(cliente_fd, nombre_archivo, largo_nombre, 0);
                nombre_archivo[largo_nombre] = '\0';

                log_info(logger, "Solicitud recibida: CREAR_ARCHIVO -> Archivo: %s", nombre_archivo);

                int resultado = crear_metadata_archivo(nombre_archivo);

                send(cliente_fd, &resultado, sizeof(int), 0);

                free(nombre_archivo);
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
            case TRUNCAR_ARCHIVO: {
                int largo_nombre;
                recv(cliente_fd, &largo_nombre, sizeof(int), 0);

                char* nombre_archivo = malloc(largo_nombre + 1);
                recv(cliente_fd, nombre_archivo, largo_nombre, 0);
                nombre_archivo[largo_nombre] = '\0';

                int nuevo_tamanio;
                recv(cliente_fd, &nuevo_tamanio, sizeof(int), 0);

                log_info(logger, "Solicitud recibida: TRUNCAR_ARCHIVO -> Archivo: %s, Nuevo Tamaño: %d", nombre_archivo, nuevo_tamanio);

                int resultado = procesar_truncar_archivo(nombre_archivo, nuevo_tamanio);

                send(cliente_fd, &resultado, sizeof(int), 0);

                free(nombre_archivo);
                break;
            }
            default:
                log_warning(logger, "Operación desconocida recibida por socket: %d", op_code);
                break;
        }
    }

    close(cliente_fd);
    return NULL;
}

void iniciar_servidor_storage(void) {
    int servidor_fd = iniciar_servidor(config->puerto_escucha); 
    log_info(logger, "Storage escuchando conexiones en el puerto %s", config->puerto_escucha);

    while (1) {
        int* cliente_fd = malloc(sizeof(int));
        *cliente_fd = esperar_cliente(servidor_fd); 

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, cliente_fd);
        pthread_detach(hilo);
    }
}