#ifndef PLACA_INSTRUCCIONES_H_
#define PLACA_INSTRUCCIONES_H_

#include <stdbool.h>
#include <stdint.h>

/**
 * @file instrucciones.h
 * @brief Memoria de instrucciones: por cada JID, las líneas de su archivo de
 *        pseudocódigo. Sin límite de capacidad (no usa la memoria de usuario).
 */

void instrucciones_iniciar(void);

/**
 * @brief Lee el archivo y lo asocia al JID. Si el path es relativo se resuelve
 *        contra PATH_INSTRUCCIONES.
 * @return false si el archivo no existe o el JID ya estaba cargado.
 */
bool instrucciones_cargar(uint32_t jid, char* path_script);

/** @return Copia malloc'eada de la instrucción, o NULL si el JID o el PC no existen. */
char* instrucciones_obtener(uint32_t jid, uint32_t pc);

void instrucciones_eliminar(uint32_t jid);

#endif /* PLACA_INSTRUCCIONES_H_ */
