#ifndef STORAGE_JOURNAL_H_
#define STORAGE_JOURNAL_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/list.h>
#include "directory.h"

typedef struct {
    uint32_t entrada;
    uint32_t valor;
} t_mod_fat;

typedef struct {
    uint32_t bloque;
    uint8_t* contenido;  /* siempre tam_bloque bytes */
    uint32_t tam;
} t_mod_write;

/* Conjunto de modificaciones de una operacion (Guardar o Eliminar). */
typedef struct {
    uint32_t id;
    char     nombre[DIR_NOMBRE_LEN + 1];  /* checkpoint, para logs */
    bool     tiene_dir;
    uint32_t dir_idx;
    t_entrada_directorio dir_entrada;
    t_list*  fats;    /* t_mod_fat*  */
    t_list*  writes;  /* t_mod_write* */
} t_asiento;

t_asiento* asiento_crear(uint32_t id, const char* nombre);
void asiento_set_dir(t_asiento* a, uint32_t idx, t_entrada_directorio entrada);
void asiento_add_fat(t_asiento* a, uint32_t entrada, uint32_t valor);
void asiento_add_write(t_asiento* a, uint32_t bloque, void* contenido, uint32_t tam);
void asiento_destruir(t_asiento* a);

uint32_t journal_proximo_id(void);
void journal_escribir(t_asiento* a);        /* STARTED + OPS + COMMITED (retardo+fflush+fsync) */
void journal_marcar_applied(t_asiento* a);  /* APPLIED */
void journal_recuperar(void);               /* al iniciar: re-aplica committed-sin-applied */

#endif /* STORAGE_JOURNAL_H_ */
