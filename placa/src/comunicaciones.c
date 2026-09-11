#include "comunicaciones.h"
#include "inicializar.h"

#include <utils/servidor.h>

void iniciar_servidor_placa(void) {
    servidor_multihilo_cc1(config->puerto_escucha, "Placa", logger);
}