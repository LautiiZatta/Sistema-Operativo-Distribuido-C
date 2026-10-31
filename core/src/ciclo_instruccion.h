#ifndef CORE_CICLO_INSTRUCCION_H_
#define CORE_CICLO_INSTRUCCION_H_

/**
 * @file ciclo_instruccion.h
 * @brief Hilo de ciclo (D-CC2-1/D-CC2-3): espera un Job y ejecuta
 *        Fetch -> Decode -> Execute -> Check Interrupt hasta que sale del Core.
 */

/**
 * @enum t_resultado_ciclo
 * @brief Qué pasó con el Job después de ejecutar una instrucción.
 */
typedef enum {
    CICLO_CONTINUA,   //!< Sigue ejecutando el mismo Job (se aplica PC++ y Check Interrupt).
    CICLO_JOB_SALE,   //!< El Job dejó el Core (EXIT, syscall bloqueante, Page Fault, error...).
    CICLO_FATAL,      //!< Error de comunicación: el Core se detiene.
} t_resultado_ciclo;

/**
 * @brief Loop principal del ciclo de instrucción. Bloquea en sem_dispatch entre
 *        Jobs y retorna cuando el Core se detiene (desconexión o error fatal).
 */
void ciclo_instruccion_ejecutar(void);

#endif /* CORE_CICLO_INSTRUCCION_H_ */
