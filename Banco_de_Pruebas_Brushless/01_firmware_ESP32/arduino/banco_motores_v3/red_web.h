// red_web.h — Access Point y servidor web (Arduino).
#pragma once
#include "banco_core.h"

bool red_iniciar_ap();
void web_init(banco_t *b);
void web_servicio(banco_t *b, uint32_t ahora_ms);   // llamar en cada loop
