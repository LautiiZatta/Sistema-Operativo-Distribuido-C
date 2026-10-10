#ifndef CORE_CICLO_INSTRUCCION_H_
#define CORE_CICLO_INSTRUCCION_H_

/**
 * @file ciclo_instruccion.h
 * @brief Hilo de ciclo (D-CC2-1/D-CC2-3): espera un Job y ejecuta
 *        Fetch -> Decode -> Execute -> Check Interrupt hasta que sale del Core.
 */

/**
 * @brief Loop principal del ciclo de instrucción. Bloquea en sem_dispatch entre
 *        Jobs y retorna cuando el Core se detiene (desconexión o error fatal).
 */
void ciclo_instruccion_ejecutar(void);

#endif /* CORE_CICLO_INSTRUCCION_H_ */
