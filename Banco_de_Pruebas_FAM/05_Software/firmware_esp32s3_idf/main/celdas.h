/*
 * Celdas de carga: muestreo continuo, tara, calibración y filtro anti-picos.
 *
 * Una tarea dedicada es la única que toca las HX711. Tarar y calibrar se le
 * piden por una cola, así nunca hay dos lecturas del bus al mismo tiempo.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define CELDAS_NUM 3

/* Una muestra sincronizada de las 3 celdas (lo que se graba en el CSV). */
typedef struct {
    uint32_t t_ms;              /* tiempo desde el arranque */
    float kg[CELDAS_NUM];
    float total_kg;
    float empuje_n;
    uint8_t validas;            /* bit i = la celda i entregó dato nuevo */
} celdas_muestra_t;

/* Estado vigente para el monitor en vivo. */
typedef struct {
    float kg[CELDAS_NUM];
    float total_kg;
    float empuje_n;
    bool en_linea[CELDAS_NUM];  /* dato reciente (< BANCO_UMBRAL_CORTE_MS) */
    float frecuencia_hz;        /* muestras sincronizadas por segundo */
} celdas_lectura_t;

/* Se llama desde la tarea de muestreo con cada muestra nueva; debe ser rápida. */
typedef void (*celdas_cb_muestra_t)(const celdas_muestra_t *muestra);

/* Configura las HX711, carga factores de NVS, arranca el muestreo y tara. */
esp_err_t celdas_iniciar(celdas_cb_muestra_t cb);

void celdas_obtener_lectura(celdas_lectura_t *lectura);
void celdas_obtener_factores(float factores[CELDAS_NUM]);

/* Cortes de señal (celda sin datos) desde el último reinicio del contador. */
void celdas_obtener_cortes(uint32_t cortes[CELDAS_NUM]);
void celdas_reiniciar_cortes(void);

/*
 * celda = 1..3, o 0 para las tres. Bloquea mientras promedia lecturas.
 * ESP_ERR_TIMEOUT: alguna celda no respondió.
 */
esp_err_t celdas_tarar(int celda);

/*
 * Con el peso conocido colocado sobre la celda (1..3), calcula y guarda en
 * NVS el nuevo factor. Requiere haber tarado esa celda sin carga antes.
 * ESP_ERR_INVALID_STATE: la lectura casi no cambió (¿se colocó el peso?).
 */
esp_err_t celdas_calibrar(int celda, float peso_kg, float *factor_nuevo);
