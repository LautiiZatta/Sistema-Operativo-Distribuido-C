#include "mmu.h"
#include "comunicaciones.h"
#include "inicializar.h"

#include <utils/serializacion.h>

#include <stdlib.h>

static uint32_t tam_pagina = 0;  // se setea una vez al arrancar y después sólo se lee

/** Recibe la respuesta de la Placa. NULL si se cayó la conexión. */
static t_paquete* recibir_de_placa(void) {
    t_paquete* paquete = NULL;
    if (paquete_recibir(fd_placa, &paquete) != RECEPCION_OK) {
        log_error(logger, "Se perdió la conexión con la Placa");
        return NULL;
    }
    return paquete;
}

bool mmu_inicializar(void) {
    t_paquete* pedido = paquete_crear(OBTENER_TAM_PAGINA);
    int enviado = paquete_enviar(pedido, fd_placa);
    paquete_destruir(pedido);
    if (enviado != 0) {
        return false;
    }

    t_paquete* respuesta = recibir_de_placa();
    if (respuesta == NULL) {
        return false;
    }
    if (respuesta->codigo_operacion == RESPUESTA_TAM_PAGINA) {
        tam_pagina = buffer_leer_uint32(respuesta->buffer);
    }
    paquete_destruir(respuesta);

    if (tam_pagina == 0) {
        log_error(logger, "La Placa no informó un tamaño de página válido");
        return false;
    }
    log_debug(logger, "Tamaño de página: %u", tam_pagina);
    return true;
}

uint32_t mmu_tam_pagina(void) {
    return tam_pagina;
}

/** OBTENER_MARCO de una página. La página queda lockeada si hay marco. */
static t_resultado_mmu obtener_marco(uint32_t jid, uint32_t pagina, uint32_t* marco) {
    t_paquete* pedido = paquete_crear(OBTENER_MARCO);
    paquete_agregar_uint32(pedido, jid);
    paquete_agregar_uint32(pedido, pagina);
    int enviado = paquete_enviar(pedido, fd_placa);
    paquete_destruir(pedido);
    if (enviado != 0) {
        return MMU_ERROR_CONEXION;
    }

    t_paquete* respuesta = recibir_de_placa();
    if (respuesta == NULL) {
        return MMU_ERROR_CONEXION;
    }
    t_resultado_mmu resultado;
    switch (respuesta->codigo_operacion) {
    case RESPUESTA_MARCO:
        *marco = buffer_leer_uint32(respuesta->buffer);
        resultado = MMU_OK;
        break;
    case RESPUESTA_PAGE_FAULT:
        resultado = MMU_PAGE_FAULT;
        break;
    case RESPUESTA_ERROR:
        resultado = MMU_DIRECCION_INVALIDA;
        break;
    default:
        log_error(logger, "Respuesta inesperada de la Placa a OBTENER_MARCO: %u", respuesta->codigo_operacion);
        resultado = MMU_ERROR_CONEXION;
        break;
    }
    paquete_destruir(respuesta);
    return resultado;
}

t_resultado_mmu mmu_traducir(uint32_t jid, uint32_t dl, uint32_t tamanio,
                             t_traduccion* traduccion, uint32_t* pagina_fallida) {
    traduccion->rangos = NULL;
    traduccion->cant_rangos = 0;
    traduccion->tamanio = 0;
    if (tamanio == 0) {
        return MMU_OK;
    }

    uint32_t primera = dl / tam_pagina;
    uint32_t ultima = (uint32_t) (((uint64_t) dl + tamanio - 1) / tam_pagina);
    uint32_t cant = ultima - primera + 1;
    t_rango_fisico* rangos = malloc(sizeof(t_rango_fisico) * cant);

    uint32_t direccion = dl;
    uint32_t restante = tamanio;
    for (uint32_t i = 0; i < cant; i++) {
        uint32_t pagina = direccion / tam_pagina;
        uint32_t desplazamiento = direccion % tam_pagina;
        uint32_t tam_tramo = tam_pagina - desplazamiento;
        if (tam_tramo > restante) {
            tam_tramo = restante;
        }

        uint32_t marco = 0;
        t_resultado_mmu resultado = obtener_marco(jid, pagina, &marco);
        if (resultado != MMU_OK) {
            if (resultado == MMU_PAGE_FAULT && pagina_fallida != NULL) {
                *pagina_fallida = pagina;
            }
            free(rangos);
            return resultado;
        }

        rangos[i].dir_fisica = marco * tam_pagina + desplazamiento;
        rangos[i].tamanio = tam_tramo;
        log_debug(logger, "JID %u - DL %u -> Página %u, Desplazamiento %u -> Marco %u (DF %u, %u bytes)",
                  jid, direccion, pagina, desplazamiento, marco, rangos[i].dir_fisica, tam_tramo);

        direccion += tam_tramo;
        restante -= tam_tramo;
    }

    traduccion->rangos = rangos;
    traduccion->cant_rangos = cant;
    traduccion->tamanio = tamanio;
    return MMU_OK;
}

void mmu_traduccion_liberar(t_traduccion* traduccion) {
    if (traduccion == NULL) {
        return;
    }
    free(traduccion->rangos);
    traduccion->rangos = NULL;
    traduccion->cant_rangos = 0;
    traduccion->tamanio = 0;
}

/** Un LEER_MEMORIA: copia la respuesta en `destino`. */
static t_resultado_mmu leer_rango(uint32_t jid, t_rango_fisico* rango, void* destino) {
    if (enviar_leer_memoria(fd_placa, jid, rango->dir_fisica, rango->tamanio) != 0) {
        return MMU_ERROR_CONEXION;
    }
    t_paquete* respuesta = recibir_de_placa();
    if (respuesta == NULL) {
        return MMU_ERROR_CONEXION;
    }

    t_resultado_mmu resultado = MMU_DIRECCION_INVALIDA;
    if (respuesta->codigo_operacion == RESPUESTA_LECTURA) {
        uint32_t tam = buffer_leer_uint32(respuesta->buffer);
        if (tam == rango->tamanio) {
            buffer_leer(respuesta->buffer, destino, tam);
            resultado = MMU_OK;
        }
    } else if (respuesta->codigo_operacion != RESPUESTA_ERROR) {
        resultado = MMU_ERROR_CONEXION;
    }
    paquete_destruir(respuesta);
    return resultado;
}

/** Un ESCRIBIR_MEMORIA y espera OK/ERROR. */
static t_resultado_mmu escribir_rango(uint32_t jid, t_rango_fisico* rango, const void* origen) {
    if (enviar_escribir_memoria(fd_placa, jid, rango->dir_fisica, rango->tamanio, origen) != 0) {
        return MMU_ERROR_CONEXION;
    }
    t_paquete* respuesta = recibir_de_placa();
    if (respuesta == NULL) {
        return MMU_ERROR_CONEXION;
    }
    t_resultado_mmu resultado;
    switch (respuesta->codigo_operacion) {
    case RESPUESTA_OK:
        resultado = MMU_OK;
        break;
    case RESPUESTA_ERROR:
        resultado = MMU_DIRECCION_INVALIDA;
        break;
    default:
        resultado = MMU_ERROR_CONEXION;
        break;
    }
    paquete_destruir(respuesta);
    return resultado;
}

t_resultado_mmu mmu_leer(uint32_t jid, t_traduccion* traduccion, void* destino) {
    uint32_t offset = 0;
    for (uint32_t i = 0; i < traduccion->cant_rangos; i++) {
        t_rango_fisico* rango = &traduccion->rangos[i];
        t_resultado_mmu resultado = leer_rango(jid, rango, (uint8_t*) destino + offset);
        if (resultado != MMU_OK) {
            return resultado;
        }
        log_info(logger, "## JID: %u - Acción: Lectura - Dirección Física: %u - Tamaño: %u",
                 jid, rango->dir_fisica, rango->tamanio);
        offset += rango->tamanio;
    }
    return MMU_OK;
}

t_resultado_mmu mmu_escribir(uint32_t jid, t_traduccion* traduccion, const void* origen) {
    uint32_t offset = 0;
    for (uint32_t i = 0; i < traduccion->cant_rangos; i++) {
        t_rango_fisico* rango = &traduccion->rangos[i];
        t_resultado_mmu resultado = escribir_rango(jid, rango, (const uint8_t*) origen + offset);
        if (resultado != MMU_OK) {
            return resultado;
        }
        log_info(logger, "## JID: %u - Acción: Escritura - Dirección Física: %u - Tamaño: %u",
                 jid, rango->dir_fisica, rango->tamanio);
        offset += rango->tamanio;
    }
    return MMU_OK;
}

bool mmu_deslockear_paginas(uint32_t jid) {
    if (enviar_deslockear_paginas(fd_placa, jid) != 0) {
        return false;
    }
    if (recibir_respuesta_ok(fd_placa) != 0) {
        log_error(logger, "La Placa no confirmó el deslockeo de páginas del JID %u", jid);
        return false;
    }
    return true;
}
