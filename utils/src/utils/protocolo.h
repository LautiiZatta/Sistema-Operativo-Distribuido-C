#ifndef UTILS_PROTOCOLO_H_
#define UTILS_PROTOCOLO_H_

#include <utils/serializacion.h>

/**
 * @file protocolo.h
 * @brief Semántica de mensajes del TP: identidades de módulo, códigos de
 *        operación y handshake inicial de identificación (CC1).
 *        Extendido para CC2: Planificador <-> Core (dispatch, syscalls, interrupciones).
 *        Extendido para CC3: Memoria dinámica, paginación bajo demanda y servicios I/O.
 *        Extendido para Checkpoints: Core -> Planificador -> Storage.
 */

/**
 * @enum t_modulo
 * @brief Identidad del proceso que abre una conexión. Viaja en el handshake.
 */
typedef enum {
    MODULO_PLANIFICADOR,
    MODULO_CORE,
    MODULO_PLACA,
    MODULO_STORAGE,
} t_modulo;

/**
 * @enum t_cod_op
 * @brief Códigos de operación del protocolo. Se serializan como uint32_t.
 */
typedef enum {
    HANDSHAKE = 1,       //!< Cliente -> Servidor: { uint32 t_modulo, string identificador }
    HANDSHAKE_OK,        //!< Servidor -> Cliente: sin payload
    PAQUETE_PRUEBA,      //!< Prueba de serialización CC1: { uint32 entero, string mensaje }

    // CC2: Planificador <-> Core
    PCB_DISPATCH,        //!< Planif -> Core: { uint32 jid, t_contexto ctx, string path_script }
    CTX_UPDATE,          //!< Core -> Planif: { uint32 jid, t_contexto ctx, uint8 motivo [, uint32 nro_pagina si MOTIVO_PAGE_FAULT] }
    SYS_INIT_JOB,        //!< Core -> Planif: { string path_script } -> RESPUESTA_OK
    SYS_EXIT,            //!< Core -> Planif: { uint32 jid, t_contexto ctx } -> RESPUESTA_OK
    INT_QUANTUM,         //!< Planif -> Core: { uint32 jid }

    // CC2: Core <-> Placa (Fetch)
    OBTENER_INSTRUCCION, //!< Core -> Placa: { uint32 jid, uint32 pc } (PC base 0)
    INSTRUCCION,         //!< Placa -> Core: { string instruccion } ("" si PC fuera de rango)

    // CC2: Planificador <-> Placa (ciclo de vida del Job)
    CREAR_JOB,           //!< Planif -> Placa: { uint32 jid, string path_script } -> RESPUESTA_OK | RESPUESTA_ERROR
    FINALIZAR_JOB,       //!< Planif -> Placa: { uint32 jid } -> RESPUESTA_OK

    // CC3: Core <-> Planificador (Syscalls de Memoria y Servicios Bloqueantes)
    SYS_ALLOC,           //!< Core -> Planif: { uint32 jid, uint32 tamanio } -> RESPUESTA_ALLOC | RESPUESTA_ERROR
    RESPUESTA_ALLOC,     //!< Planif/Placa -> Core/Planif: { uint32 direccion_logica }
    SYS_FREE,            //!< Core -> Planif: { uint32 jid, uint32 direccion_logica } -> RESPUESTA_OK
    SYS_LOAD_BATCH,      //!< Core -> Planif: { uint32 jid, t_contexto ctx, string nombre_archivo, uint32 tamanio_total, uint32 cant_rangos, [uint32 dir_fisica, uint32 tamanio]... }
    SYS_LABEL,           //!< Core -> Planif: { uint32 jid, t_contexto ctx, uint32 tamanio_total, uint32 cant_rangos, [uint32 dir_fisica, uint32 tamanio]... }
    SYS_REPORT,          //!< Core -> Planif: { uint32 jid, t_contexto ctx, uint32 tamanio_total, uint32 cant_rangos, [uint32 dir_fisica, uint32 tamanio]... }

    // CC3: Planificador/Core <-> Placa (Memoria de Usuario y Paginación)
    OBTENER_TAM_PAGINA,  //!< Core -> Placa: sin payload -> RESPUESTA_TAM_PAGINA
    RESPUESTA_TAM_PAGINA,//!< Placa -> Core: { uint32 tam_pagina }
    RESERVAR_MEMORIA,    //!< Planif -> Placa: { uint32 jid, uint32 tamanio } -> RESPUESTA_ALLOC | RESPUESTA_ERROR
    LIBERAR_MEMORIA,     //!< Planif -> Placa: { uint32 jid, uint32 direccion_logica } -> RESPUESTA_OK
    OBTENER_MARCO,       //!< Core -> Placa: { uint32 jid, uint32 nro_pagina } -> RESPUESTA_MARCO | RESPUESTA_PAGE_FAULT | RESPUESTA_ERROR (página inválida)
    RESPUESTA_MARCO,     //!< Placa -> Core: { uint32 nro_marco }. La página queda lockeada hasta DESLOCKEAR_PAGINAS.
    RESPUESTA_PAGE_FAULT,//!< Placa -> Core: sin payload
    CARGAR_PAGINA,       //!< Planif -> Placa: { uint32 jid, uint32 nro_pagina } -> RESPUESTA_OK
    LEER_MEMORIA,        //!< Core/Planif -> Placa: { uint32 jid, uint32 dir_fisica, uint32 tamanio } -> RESPUESTA_LECTURA | RESPUESTA_ERROR
    RESPUESTA_LECTURA,   //!< Placa -> Core/Planif: { uint32 tamanio, void* bytes }
    ESCRIBIR_MEMORIA,    //!< Core/Planif -> Placa: { uint32 jid, uint32 dir_fisica, uint32 tamanio, void* bytes } -> RESPUESTA_OK
    DESLOCKEAR_PAGINAS,  //!< Core/Planif -> Placa: { uint32 jid } -> RESPUESTA_OK

    // Checkpoints: Core -> Planificador (syscalls bloqueantes: el Job deja el Core con PC++ y no hay respuesta).
    // Las páginas del rango llegan lockeadas: el Planificador deslockea al terminar (igual que LOAD_BATCH).
    SYS_SAVE_CHECKPOINT,   //!< Core -> Planif: { uint32 jid, t_contexto ctx, string nombre, uint32 tamanio_total, uint32 cant_rangos, [uint32 dir_fisica, uint32 tamanio]... }
    SYS_LOAD_CHECKPOINT,   //!< Core -> Planif: mismo formato que SYS_SAVE_CHECKPOINT
    SYS_DELETE_CHECKPOINT, //!< Core -> Planif: { uint32 jid, t_contexto ctx, string nombre }

    // Checkpoints: Planificador <-> Storage (request/response por la conexión del Planificador).
    STORAGE_SAVE,             //!< Planif -> Storage: { string nombre, uint32 tamanio, void* bytes } -> RESPUESTA_OK | STORAGE_SIN_ESPACIO | STORAGE_DIRECTORIO_LLENO
    STORAGE_LOAD,             //!< Planif -> Storage: { string nombre } -> STORAGE_CONTENIDO | STORAGE_INEXISTENTE
    STORAGE_DELETE,           //!< Planif -> Storage: { string nombre } -> RESPUESTA_OK | STORAGE_INEXISTENTE
    STORAGE_CONTENIDO,        //!< Storage -> Planif: { uint32 tamanio, void* bytes } (contenido completo del Checkpoint)
    STORAGE_SIN_ESPACIO,      //!< Storage -> Planif: sin payload. No hay bloques libres suficientes: se finaliza el Job.
    STORAGE_DIRECTORIO_LLENO, //!< Storage -> Planif: sin payload. No hay entradas libres en el directorio: se finaliza el Job.
    STORAGE_INEXISTENTE,      //!< Storage -> Planif: sin payload. LOAD: se finaliza el Job. DELETE: el Job sigue.

    RESPUESTA_ERROR = 0xFFFE, //!< Respuesta de error genérica, sin payload (ej.: CREAR_JOB con archivo inexistente o ALLOC sin espacio en Offload)
    RESPUESTA_OK = 0xFFFF,    //!< Respuesta OK genérica, sin payload (valor fijo por compatibilidad)
} t_cod_op;

/**
 * @enum t_motivo_interrupcion
 * @brief Motivo por el cual el Core devuelve el contexto al Planificador.
 */
typedef enum {
    MOTIVO_EXIT = 1,
    MOTIVO_QUANTUM = 2,
    MOTIVO_PAGE_FAULT = 3,  // CC3+
} t_motivo_interrupcion;

/**
 * @struct t_contexto
 * @brief Contexto de ejecución del Core (registros). Todos uint32_t.
 *        Orden fijo para serialización determinista.
 */
typedef struct {
    uint32_t PC;
    uint32_t P0, P1, P2, P3, P4, P5;
    uint32_t AX, BX, CX, DX;
    uint32_t E1, E2, E3;
} t_contexto;

/**
 * @struct t_rango_fisico
 * @brief Par [dirección física, tamaño] resultante de traducir una página en la MMU.
 */
typedef struct {
    uint32_t dir_fisica;
    uint32_t tamanio;
} t_rango_fisico;

/**
 * @struct t_handshake
 * @brief Datos deserializados de un HANDSHAKE entrante.
 */
typedef struct {
    t_modulo modulo;
    char* identificador;  //!< malloc; liberar con handshake_destruir(). "" si no aplica.
} t_handshake;

/** Nombre en MAYÚSCULAS del módulo, para el log "## Módulo: <NOMBRE>". */
char* modulo_a_string(t_modulo modulo);

/**
 * @brief Envía un HANDSHAKE y espera el HANDSHAKE_OK.
 * @param identificador Identificador del Core; puede ser NULL o "" para los demás.
 * @return 0 si recibió HANDSHAKE_OK, -1 en cualquier otro caso.
 */
int enviar_handshake(int fd, t_modulo modulo, char* identificador);

/**
 * @brief Lee un HANDSHAKE entrante. NO responde el HANDSHAKE_OK (lo hace el
 *        caller, después de loguear "## Módulo: <NOMBRE>").
 * @return t_handshake recién creado, o NULL ante error/desconexión/paquete inesperado.
 */
t_handshake* recibir_handshake(int fd);

void handshake_destruir(t_handshake* handshake);

/**
 * @brief Responde un HANDSHAKE_OK (sin payload).
 * @return 0 si envió, -1 ante error.
 */
int responder_handshake_ok(int fd);

// ------------------------- Serialización t_contexto y rangos -------------------------

/** Agrega un t_contexto al paquete (orden fijo: PC, P0-P5, AX-DX, E1-E3). */
void paquete_agregar_contexto(t_paquete* paquete, t_contexto* ctx);

/** Lee un t_contexto del buffer (caller debe haber allocado la struct). */
void buffer_leer_contexto(t_buffer* buffer, t_contexto* ctx);

/** Agrega un arreglo de t_rango_fisico al paquete: { uint32 cant_rangos, [dir_fisica, tamanio]... }. */
void paquete_agregar_rangos(t_paquete* paquete, uint32_t cant_rangos, t_rango_fisico* rangos);

/**
 * @brief Lee un arreglo de t_rango_fisico del buffer.
 * @param cant_rangos_out Se setea a la cantidad de rangos leídos.
 * @return Arreglo recién malloc'eado (el caller hace free), o NULL si cant_rangos == 0.
 */
t_rango_fisico* buffer_leer_rangos(t_buffer* buffer, uint32_t* cant_rangos_out);

// ------------------------- Helpers envío/recv CC2 -------------------------

/** Envía PCB_DISPATCH: { jid, contexto, path_script }. Retorna 0 si OK. */
int enviar_pcb_dispatch(int fd, uint32_t jid, t_contexto* ctx, char* path_script);

/** Envía INT_QUANTUM: { jid }. Retorna 0 si OK. */
int enviar_int_quantum(int fd, uint32_t jid);

/** Envía respuesta OK genérica (paquete vacío con cod_op = RESPUESTA_OK). Retorna 0 si OK. */
int enviar_respuesta_ok(int fd);

/** Envía respuesta ERROR genérica (paquete vacío con cod_op = RESPUESTA_ERROR). Retorna 0 si OK. */
int enviar_respuesta_error(int fd);

/**
 * @brief Espera la respuesta a un pedido (request/response).
 * @return 0 si llegó RESPUESTA_OK, -1 ante error/desconexión u otro opcode.
 */
int recibir_respuesta_ok(int fd);

/** Recibe SYS_INIT_JOB: lee path_script. Retorna string malloc'eado o NULL. */
char* recibir_sys_init_job(int fd);

/** Recibe SYS_EXIT: lee { jid, contexto }. Retorna 0 si OK, -1 si error. */
int recibir_sys_exit(int fd, uint32_t* jid, t_contexto* ctx);

/** Recibe CTX_UPDATE: lee { jid, contexto, motivo }. Retorna 0 si OK, -1 si error. */
int recibir_ctx_update(int fd, uint32_t* jid, t_contexto* ctx, uint8_t* motivo);

/** Recibe PCB_DISPATCH: lee { jid, contexto, path_script }. Retorna 0 si OK, -1 si error. */
int recibir_pcb_dispatch(int fd, uint32_t* jid, t_contexto* ctx, char** path_script);

/** Recibe INT_QUANTUM: lee { jid }. Retorna 0 si OK, -1 si error. */
int recibir_int_quantum(int fd, uint32_t* jid);

// ------------------------- Helpers lado Core (CC2 y CC3) -------------------------

/**
 * @brief Envía OBTENER_INSTRUCCION: { jid, pc }. La Placa ya asoció el archivo
 *        al JID con CREAR_JOB, así que el path no viaja. Retorna 0 si OK.
 */
int enviar_obtener_instruccion(int fd, uint32_t jid, uint32_t pc);

/**
 * @brief Recibe INSTRUCCION: { string instruccion }.
 * @return String malloc'eado ("" si el PC estaba fuera de rango), o NULL ante
 *         error/desconexión/opcode inesperado. El caller hace free.
 */
char* recibir_instruccion(int fd);

/** Envía SYS_INIT_JOB: { path_script }. Retorna 0 si OK. */
int enviar_sys_init_job(int fd, char* path_script);

/** Envía SYS_EXIT: { jid, contexto }. Retorna 0 si OK. */
int enviar_sys_exit(int fd, uint32_t jid, t_contexto* ctx);

/** Envía CTX_UPDATE: { jid, contexto, uint8 motivo }. Retorna 0 si OK. */
int enviar_ctx_update(int fd, uint32_t jid, t_contexto* ctx, t_motivo_interrupcion motivo);

/** Envía CTX_UPDATE por Page Fault: { jid, contexto, uint8 MOTIVO_PAGE_FAULT, uint32 nro_pagina }. Retorna 0 si OK. */
int enviar_ctx_update_pf(int fd, uint32_t jid, t_contexto* ctx, uint32_t nro_pagina);

/** Envía SYS_ALLOC: { jid, tamanio }. Retorna 0 si OK. */
int enviar_sys_alloc(int fd, uint32_t jid, uint32_t tamanio);

/** Envía SYS_FREE: { jid, direccion_logica }. Retorna 0 si OK. */
int enviar_sys_free(int fd, uint32_t jid, uint32_t direccion_logica);

/** Envía SYS_LOAD_BATCH: { jid, ctx, nombre_archivo, tamanio_total, cant_rangos, rangos }. Retorna 0 si OK. */
int enviar_sys_load_batch(int fd, uint32_t jid, t_contexto* ctx, char* nombre_archivo, uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

/** Envía SYS_LABEL: { jid, ctx, tamanio_total, cant_rangos, rangos }. Retorna 0 si OK. */
int enviar_sys_label(int fd, uint32_t jid, t_contexto* ctx, uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

/** Envía SYS_REPORT: { jid, ctx, tamanio_total, cant_rangos, rangos }. Retorna 0 si OK. */
int enviar_sys_report(int fd, uint32_t jid, t_contexto* ctx, uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

// ------------------------- Helpers Planificador <-> Placa (CC2 y CC3) -------------------------

/**
 * @brief Envía CREAR_JOB: { jid, path_script }. La Placa asocia el archivo al JID
 *        (si el path es relativo, lo resuelve contra su PATH_INSTRUCCIONES).
 *        El caller espera la respuesta con recibir_respuesta_ok(). Retorna 0 si OK.
 */
int enviar_crear_job(int fd, uint32_t jid, char* path_script);

/** Envía FINALIZAR_JOB: { jid }. El caller espera recibir_respuesta_ok(). Retorna 0 si OK. */
int enviar_finalizar_job(int fd, uint32_t jid);

/** Envía RESERVAR_MEMORIA: { jid, tamanio }. Retorna 0 si OK. */
int enviar_reservar_memoria(int fd, uint32_t jid, uint32_t tamanio);

/** Envía RESPUESTA_ALLOC: { direccion_logica }. Retorna 0 si OK. */
int enviar_respuesta_alloc(int fd, uint32_t direccion_logica);

/**
 * @brief Recibe respuesta de RESERVAR_MEMORIA / SYS_ALLOC.
 * @param direccion_logica_out Se setea a la dirección lógica si llegó RESPUESTA_ALLOC.
 * @return 0 si llegó RESPUESTA_ALLOC, -2 si llegó RESPUESTA_ERROR (sin espacio en Offload),
 *         -1 ante desconexión/error de red u otro opcode.
 */
int recibir_respuesta_alloc(int fd, uint32_t* direccion_logica_out);

/** Envía LIBERAR_MEMORIA: { jid, direccion_logica }. Retorna 0 si OK. */
int enviar_liberar_memoria(int fd, uint32_t jid, uint32_t direccion_logica);

/** Envía CARGAR_PAGINA: { jid, nro_pagina }. Retorna 0 si OK. */
int enviar_cargar_pagina(int fd, uint32_t jid, uint32_t nro_pagina);

/** Envía ESCRIBIR_MEMORIA: { jid, dir_fisica, tamanio, bytes }. Retorna 0 si OK. */
int enviar_escribir_memoria(int fd, uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, const void* bytes);

/** Envía LEER_MEMORIA: { jid, dir_fisica, tamanio }. Retorna 0 si OK. */
int enviar_leer_memoria(int fd, uint32_t jid, uint32_t dir_fisica, uint32_t tamanio);

/**
 * @brief Recibe RESPUESTA_LECTURA: { uint32 tamanio, void* bytes } y copia en `destino`.
 * @return 0 si llegó RESPUESTA_LECTURA con `tamanio == tamanio_esperado`, -1 en caso contrario.
 */
int recibir_respuesta_lectura(int fd, void* destino, uint32_t tamanio_esperado);

/** Envía DESLOCKEAR_PAGINAS: { jid }. Retorna 0 si OK. */
int enviar_deslockear_paginas(int fd, uint32_t jid);

// ------------------------- Checkpoints: Core -> Planificador -------------------------

/**
 * @struct t_sys_checkpoint
 * @brief Syscall de Checkpoint ya deserializada (lado Planificador).
 *        Para SYS_DELETE_CHECKPOINT, tamanio_total y cant_rangos valen 0 y rangos es NULL.
 */
typedef struct {
    t_cod_op tipo;           //!< SYS_SAVE_CHECKPOINT | SYS_LOAD_CHECKPOINT | SYS_DELETE_CHECKPOINT
    uint32_t jid;
    t_contexto ctx;          //!< Contexto con el PC ya incrementado por el Core
    char* nombre;            //!< malloc
    uint32_t tamanio_total;  //!< Bytes a guardar / cargar
    uint32_t cant_rangos;
    t_rango_fisico* rangos;  //!< malloc, o NULL si cant_rangos == 0
} t_sys_checkpoint;

/** Envía SYS_SAVE_CHECKPOINT: { jid, ctx, nombre, tamanio_total, cant_rangos, rangos }. Retorna 0 si OK. */
int enviar_sys_save_checkpoint(int fd, uint32_t jid, t_contexto* ctx, char* nombre, uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

/** Envía SYS_LOAD_CHECKPOINT: { jid, ctx, nombre, tamanio_total, cant_rangos, rangos }. Retorna 0 si OK. */
int enviar_sys_load_checkpoint(int fd, uint32_t jid, t_contexto* ctx, char* nombre, uint32_t tamanio_total, uint32_t cant_rangos, t_rango_fisico* rangos);

/** Envía SYS_DELETE_CHECKPOINT: { jid, ctx, nombre }. Retorna 0 si OK. */
int enviar_sys_delete_checkpoint(int fd, uint32_t jid, t_contexto* ctx, char* nombre);

/**
 * @brief Deserializa una syscall de Checkpoint de un paquete ya recibido (el
 *        Planificador demultiplexa por opcode y le pasa el paquete).
 * @return Struct recién creada (liberar con sys_checkpoint_destruir), o NULL si
 *         el opcode no es SYS_SAVE/LOAD/DELETE_CHECKPOINT.
 */
t_sys_checkpoint* recibir_sys_checkpoint(t_paquete* paquete);

void sys_checkpoint_destruir(t_sys_checkpoint* syscall);

// ------------------------- Checkpoints: Planificador <-> Storage -------------------------

/**
 * @struct t_pedido_storage
 * @brief Pedido del Planificador ya deserializado (lado Storage).
 *        Para STORAGE_LOAD y STORAGE_DELETE, tamanio vale 0 y contenido es NULL.
 */
typedef struct {
    t_cod_op tipo;    //!< STORAGE_SAVE | STORAGE_LOAD | STORAGE_DELETE
    char* nombre;     //!< malloc
    uint32_t tamanio; //!< Bytes de contenido (sólo STORAGE_SAVE)
    void* contenido;  //!< malloc, o NULL si tamanio == 0
} t_pedido_storage;

/** Envía STORAGE_SAVE: { nombre, tamanio, bytes }. Retorna 0 si OK. */
int enviar_storage_save(int fd, char* nombre, uint32_t tamanio, const void* contenido);

/** Envía STORAGE_LOAD: { nombre }. Retorna 0 si OK. */
int enviar_storage_load(int fd, char* nombre);

/** Envía STORAGE_DELETE: { nombre }. Retorna 0 si OK. */
int enviar_storage_delete(int fd, char* nombre);

/**
 * @brief Deserializa un pedido del Planificador de un paquete ya recibido (lado Storage).
 * @return Struct recién creada (liberar con pedido_storage_destruir), o NULL si
 *         el opcode no es STORAGE_SAVE/LOAD/DELETE.
 */
t_pedido_storage* recibir_pedido_storage(t_paquete* paquete);

void pedido_storage_destruir(t_pedido_storage* pedido);

/** Envía STORAGE_CONTENIDO: { tamanio, bytes }. Respuesta a STORAGE_LOAD. Retorna 0 si OK. */
int enviar_storage_contenido(int fd, uint32_t tamanio, const void* contenido);

/**
 * @brief Envía una respuesta sin payload: RESPUESTA_OK, STORAGE_SIN_ESPACIO,
 *        STORAGE_DIRECTORIO_LLENO o STORAGE_INEXISTENTE. Retorna 0 si OK.
 */
int enviar_respuesta_storage(int fd, t_cod_op respuesta);

/**
 * @brief Espera la respuesta del Storage a un pedido (lado Planificador).
 * @param tamanio_out    Si llegó STORAGE_CONTENIDO, se setea al tamaño. Puede ser NULL para SAVE/DELETE.
 * @param contenido_out  Si llegó STORAGE_CONTENIDO, buffer malloc'eado (NULL si tamaño 0). El caller hace free.
 * @return El opcode recibido (RESPUESTA_OK, STORAGE_CONTENIDO, STORAGE_SIN_ESPACIO,
 *         STORAGE_DIRECTORIO_LLENO, STORAGE_INEXISTENTE), o -1 ante desconexión u opcode inesperado.
 */
int recibir_respuesta_storage(int fd, uint32_t* tamanio_out, void** contenido_out);

#endif /* UTILS_PROTOCOLO_H_ */