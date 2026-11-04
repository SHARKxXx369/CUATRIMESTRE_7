// red_web.h — Access Point y servidor HTTP (ESP-IDF).
#pragma once
#include "banco_core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

void red_iniciar_ap(void);
void web_iniciar(banco_t *b, SemaphoreHandle_t candado);   // candado protege a banco_t
