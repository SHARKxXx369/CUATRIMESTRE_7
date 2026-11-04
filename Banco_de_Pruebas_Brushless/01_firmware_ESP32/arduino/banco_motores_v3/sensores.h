// sensores.h — HX711, ADC, BME280 y RPM (Arduino). Solo leen crudo; la conversión está en banco_core.
#pragma once
#include "banco_core.h"

void sensores_init(banco_t *b);
void sensores_leer(banco_t *b, uint32_t ahora_ms);   // llamar en cada loop
bool sensores_hx_promedio(void *ctx, int celda, int n, double *raw);
