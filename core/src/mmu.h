#ifndef CORE_MMU_H_
#define CORE_MMU_H_

#include <utils/protocolo.h>

#include <stdbool.h>
#include <stdint.h>

/**
 * @file mmu.h
 * @brief MMU del Core (CC3): traduce direcciones lógicas a físicas pidiéndole
 *        el marco de cada página a la Placa, y hace las lecturas/escrituras de
 *        memoria de usuario. Todo va por fd_placa, que sólo usa el hilo de ciclo.
 *
 * Dirección lógica = [nro_pagina | desplazamiento]:
 *   nro_pagina = dl / tam_pagina, desplazamiento = dl % tam_pagina,
 *   dir_fisica = marco * tam_pagina + desplazamiento.
 *
 * Cada marco obtenido queda lockeado en la Placa hasta mmu_deslockear_paginas().
 */

/**
 * @enum t_resultado_mmu
 * @brief Resultado de una traducción o acceso a memoria.
 */
typedef enum {
    MMU_OK,
    MMU_PAGE_FAULT,         //!< Alguna página no está en memoria (ver pagina_fallida).
    MMU_DIRECCION_INVALIDA, //!< La Placa respondió RESPUESTA_ERROR (página no asignada / rango inválido).
    MMU_ERROR_CONEXION,     //!< Se cayó la conexión con la Placa o llegó algo inesperado.
} t_resultado_mmu;

/**
 * @struct t_traduccion
 * @brief Rango lógico ya traducido: un t_rango_fisico por cada página involucrada.
 */
typedef struct {
    t_rango_fisico* rangos;  //!< malloc (NULL si cant_rangos == 0).
    uint32_t cant_rangos;
    uint32_t tamanio;        //!< Suma de los tamaños de los rangos.
} t_traduccion;

/**
 * @brief Pide el tamaño de página a la Placa (OBTENER_TAM_PAGINA) y lo guarda.
 *        Llamar una sola vez, después de conectar a la Placa.
 * @return false si no llegó la respuesta o el tamaño es 0.
 */
bool mmu_inicializar(void);

uint32_t mmu_tam_pagina(void);

/**
 * @brief Traduce [dl, dl + tamanio) partiéndolo por página. Pide un marco por
 *        cada página (que queda lockeado) y corta en el primer fallo.
 * @param pagina_fallida Si devuelve MMU_PAGE_FAULT, la página que no estaba.
 * @return MMU_OK y `traduccion` cargada (liberar con mmu_traduccion_liberar),
 *         o el error; en ese caso `traduccion` queda vacía.
 */
t_resultado_mmu mmu_traducir(uint32_t jid, uint32_t dl, uint32_t tamanio,
                             t_traduccion* traduccion, uint32_t* pagina_fallida);

void mmu_traduccion_liberar(t_traduccion* traduccion);

/**
 * @brief Lee `traduccion->tamanio` bytes en `destino`, un LEER_MEMORIA por rango
 *        (con el log obligatorio de Acción por cada acceso).
 */
t_resultado_mmu mmu_leer(uint32_t jid, t_traduccion* traduccion, void* destino);

/** Escribe `traduccion->tamanio` bytes desde `origen`, un ESCRIBIR_MEMORIA por rango. */
t_resultado_mmu mmu_escribir(uint32_t jid, t_traduccion* traduccion, const void* origen);

/** DESLOCKEAR_PAGINAS del Job y espera el OK. false si falló la comunicación. */
bool mmu_deslockear_paginas(uint32_t jid);

#endif /* CORE_MMU_H_ */
