#ifndef STORAGE_FILESYSTEM_H_
#define STORAGE_FILESYSTEM_H_

#include <stdint.h>
#include "journal.h"

typedef enum {
    FS_OK,
    FS_NO_EXISTE,
    FS_SIN_ESPACIO,
    FS_DIR_LLENO,
} t_resultado_fs;

void inicializar_filesystem(void);
void finalizar_filesystem(void);

/* Operaciones de Checkpoint (las usa el servidor y la consola). */
t_resultado_fs filesystem_guardar(const char* nombre, void* contenido, uint32_t tam);
t_resultado_fs filesystem_cargar(const char* nombre, void** contenido_out, uint32_t* tam_out);
t_resultado_fs filesystem_eliminar(const char* nombre);

/* Aplica un asiento al filesystem (idempotente). Lo usa el journal (build + recuperacion). */
void fs_aplicar_asiento(t_asiento* a);

/* Comandos locales. */
void filesystem_info(void);
void filesystem_listar(void);
void filesystem_cat(const char* nombre, uint32_t cant_bytes);

#endif /* STORAGE_FILESYSTEM_H_ */
