#define _GNU_SOURCE

#include <utils/sockets.h>

#include <sys/socket.h>
#include <sys/types.h>
#include <netdb.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <time.h>

static void dormir_ms(int ms) {
    if (ms <= 0) {
        return;
    }
    struct timespec espera = {
        .tv_sec = ms / 1000,
        .tv_nsec = (long) (ms % 1000) * 1000000L,
    };
    nanosleep(&espera, NULL);
}

int crear_conexion(char* ip, char* puerto, int intentos, int espera_ms) {
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;

    for (int intento = 1; intento <= intentos; intento++) {
        struct addrinfo* info = NULL;
        if (getaddrinfo(ip, puerto, &hints, &info) != 0) {
            dormir_ms(espera_ms);
            continue;
        }

        int fd = -1;
        for (struct addrinfo* p = info; p != NULL; p = p->ai_next) {
            fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
            if (fd == -1) {
                continue;
            }
            if (connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
                break;
            }
            close(fd);
            fd = -1;
        }
        freeaddrinfo(info);

        if (fd != -1) {
            return fd;
        }
        if (intento < intentos) {
            dormir_ms(espera_ms);
        }
    }
    return -1;
}

int iniciar_servidor(char* puerto) {
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    struct addrinfo* info = NULL;
    if (getaddrinfo(NULL, puerto, &hints, &info) != 0) {
        return -1;
    }

    int fd_servidor = socket(info->ai_family, info->ai_socktype, info->ai_protocol);
    if (fd_servidor == -1) {
        freeaddrinfo(info);
        return -1;
    }

    int activado = 1;
    setsockopt(fd_servidor, SOL_SOCKET, SO_REUSEADDR, &activado, sizeof(activado));

    if (bind(fd_servidor, info->ai_addr, info->ai_addrlen) != 0) {
        close(fd_servidor);
        freeaddrinfo(info);
        return -1;
    }
    freeaddrinfo(info);

    if (listen(fd_servidor, SOMAXCONN) != 0) {
        close(fd_servidor);
        return -1;
    }
    return fd_servidor;
}

int esperar_cliente(int fd_servidor) {
    return accept(fd_servidor, NULL, NULL);
}

void cerrar_conexion(int fd) {
    if (fd >= 0) {
        close(fd);
    }
}

int enviar_bytes(int fd, void* datos, uint32_t tam) {
    uint8_t* cursor = datos;
    uint32_t enviados = 0;

    while (enviados < tam) {
        ssize_t n = send(fd, cursor + enviados, tam - enviados, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (n == 0) {
            return -1;
        }
        enviados += (uint32_t) n;
    }
    return (int) enviados;
}

int recibir_bytes(int fd, void* destino, uint32_t tam) {
    uint8_t* cursor = destino;
    uint32_t recibidos = 0;

    while (recibidos < tam) {
        ssize_t n = recv(fd, cursor + recibidos, tam - recibidos, MSG_WAITALL);
        if (n == 0) {
            return 0;
        }
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        recibidos += (uint32_t) n;
    }
    return (int) recibidos;
}
