// sensores.h — HX711 (bit-bang), ADC, BME280 (i2c_master) y RPM (ISR GPIO). Solo lectura cruda.
#pragma once
#include "banco_core.h"

void sensores_init(banco_t *b);
void sensores_leer(banco_t *b, uint32_t ahora_ms);   // en cada ciclo de control
bool sensores_hx_promedio(void *ctx, int celda, int n, double *raw);
