#include "comunicaciones.h"
#include "inicializar.h"
#include "estado_core.h"

#include <utils/sockets.h>
#include <utils/serializacion.h>
#include <utils/protocolo.h>

#include <stdlib.h>
#include <stdbool.h>
#include <sys/socket.h>

// Reintento de conexión acotado: tolera que el Planificador/Placa todavía no
// estén levantados (hasta 60 s), sin colgarse para siempre (design.md D10 / DA2).
#define REINTENTOS_CONEXION 60
#define ESPERA_REINTENTO_MS 1000

int fd_planificador = -1;
int fd_placa = -1;

static int conectar_a(char* ip, char* puerto, char* nombre_destino) {
    log_info(logger, "Conectando a %s en %s:%s (hasta %d intentos)", nombre_destino, ip, puerto,
             REINTENTOS_CONEXION);
    int fd = crear_conexion(ip, puerto, REINTENTOS_CONEXION, ESPERA_REINTENTO_MS);
    if (fd == -1) {
        log_error(logger, "No se pudo conectar a %s en %s:%s", nombre_destino, ip, puerto);
        finalizar();
        exit(EXIT_FAILURE);
    }
    if (enviar_handshake(fd, MODULO_CORE, config->identificador) != 0) {
        log_error(logger, "El handshake con %s falló", nombre_destino);
        cerrar_conexion(fd);
        finalizar();
        exit(EXIT_FAILURE);
    }
    log_info(logger, "## Conectado a %s exitosamente", nombre_destino);
    return fd;
}

void conectar_a_planificador(void) {
    fd_planificador = conectar_a(config->ip_planificador, config->puerto_planificador, "Planificador");
}

void conectar_a_placa(void) {
    fd_placa = conectar_a(config->ip_placa, config->puerto_placa, "Placa");
}

// ------------------------- Hilo receptor (demux) -------------------------

/**
 * PCB_DISPATCH: llena el slot del Job y despierta al ciclo. El path sólo se usa
 * para el log DEBUG (el Fetch va por JID + PC, D-CC2-4).
 * Si ya hay un Job en ejecución es una violación de protocolo (el Planificador
 * sólo despacha a Cores libres): se loguea ERROR con ambos JIDs y se descarta.
 */
static void recibir_dispatch(t_paquete* paquete) {
    uint32_t jid = buffer_leer_uint32(paquete->buffer);
    t_contexto contexto;
    buffer_leer_contexto(paquete->buffer, &contexto);
    char* path_script = buffer_leer_string(paquete->buffer);

    pthread_mutex_lock(&mutex_job);
    bool ocupado = job_actual.en_ejecucion;
    uint32_t jid_en_ejecucion = job_actual.jid;
    if (!ocupado) {
        job_actual.jid = jid;
        job_actual.contexto = contexto;
        job_actual.en_ejecucion = true;
        // Dispatch nuevo: cualquier interrupción anotada es de un Job viejo.
        pthread_mutex_lock(&mutex_interrupcion);
        hay_interrupcion = false;
        pthread_mutex_unlock(&mutex_interrupcion);
    }
    pthread_mutex_unlock(&mutex_job);

    if (ocupado) {
        log_error(logger, "PCB_DISPATCH del JID %u con el JID %u en ejecución (violación de protocolo). Se descarta el JID %u.",
                  jid, jid_en_ejecucion, jid);
    } else {
        log_debug(logger, "PCB_DISPATCH recibido: JID %u - PC %u - Script %s", jid, contexto.PC, path_script);
        sem_post(&sem_dispatch);
    }
    free(path_script);
}

static void recibir_interrupcion(t_paquete* paquete) {
    uint32_t jid = buffer_leer_uint32(paquete->buffer);
    log_info(logger, "## Interrupción recibida");

    pthread_mutex_lock(&mutex_job);
    bool es_del_job_actual = job_actual.en_ejecucion && job_actual.jid == jid;
    if (es_del_job_actual) {
        pthread_mutex_lock(&mutex_interrupcion);
        hay_interrupcion = true;
        jid_interrupcion = jid;
        pthread_mutex_unlock(&mutex_interrupcion);
    }
    pthread_mutex_unlock(&mutex_job);

    if (!es_del_job_actual) {
        log_debug(logger, "INT_QUANTUM para el JID %u, que no está en ejecución. Se descarta.", jid);
    }
}

/**
 * Respuesta a una syscall no bloqueante (INIT_JOB/EXIT/ALLOC/FREE). Se la deja al
 * ciclo, que está bloqueado en sem_respuesta_syscall. Una INT_QUANTUM que llegue
 * mientras tanto sólo marca el flag: el ciclo la ve en su Check Interrupt.
 */
static void recibir_respuesta_syscall(t_paquete* paquete) {
    uint32_t valor = 0;
    if (paquete->codigo_operacion == RESPUESTA_ALLOC) {
        valor = buffer_leer_uint32(paquete->buffer);
    }
    if (!syscall_entregar_respuesta((t_cod_op) paquete->codigo_operacion, valor)) {
        log_warning(logger, "Respuesta %u del Planificador sin syscall pendiente. Se descarta.",
                    paquete->codigo_operacion);
    }
}

void* hilo_receptor_planificador(void* arg) {
    (void) arg;
    bool activa = true;
    while (activa) {
        t_paquete* paquete = NULL;
        switch (paquete_recibir(fd_planificador, &paquete)) {
        case RECEPCION_OK:
            switch (paquete->codigo_operacion) {
            case PCB_DISPATCH:
                recibir_dispatch(paquete);
                break;
            case INT_QUANTUM:
                recibir_interrupcion(paquete);
                break;
            case RESPUESTA_OK:
            case RESPUESTA_ALLOC:
            case RESPUESTA_ERROR:
                recibir_respuesta_syscall(paquete);
                break;
            default:
                log_warning(logger, "Código de operación inesperado del Planificador: %u",
                            paquete->codigo_operacion);
                break;
            }
            paquete_destruir(paquete);
            break;
        case RECEPCION_DESCONEXION:
            log_info(logger, "El Planificador cerró la conexión. El Core finaliza.");
            activa = false;
            break;
        case RECEPCION_ERROR:
            log_error(logger, "Error en la conexión con el Planificador. El Core finaliza.");
            activa = false;
            break;
        }
    }
    core_detener();
    return NULL;
}

void detener_receptor(void) {
    if (fd_planificador >= 0) {
        shutdown(fd_planificador, SHUT_RDWR);
    }
}

// ------------------------- Fetch a la Placa -------------------------

char* pedir_instruccion(uint32_t jid, uint32_t pc) {
    if (enviar_obtener_instruccion(fd_placa, jid, pc) != 0) {
        log_error(logger, "No se pudo pedir la instrucción %u del JID %u a la Placa", pc, jid);
        return NULL;
    }
    char* instruccion = recibir_instruccion(fd_placa);
    if (instruccion == NULL) {
        log_error(logger, "No llegó la instrucción %u del JID %u desde la Placa", pc, jid);
    }
    return instruccion;
}

void cerrar_conexiones(void) {
    cerrar_conexion(fd_planificador);
    cerrar_conexion(fd_placa);
}
