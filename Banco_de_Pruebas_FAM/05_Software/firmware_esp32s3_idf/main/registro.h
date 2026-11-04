/*
 * Grabación de ensayos en la flash interna (LittleFS).
 *
 * Cada ensayo se guarda en su propio CSV (E001_nombre.csv, E002...), así un
 * ensayo nuevo nunca sobrescribe al anterior. Las muestras llegan por una
 * cola a una tarea escritora, de modo que la escritura en flash (que puede
 * tardar decenas de ms) no frena el muestreo.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "esp_err.h"
#include "celdas.h"

#define REGISTRO_MAX_NOMBRE 48

typedef struct {
    bool grabando;
    char archivo[REGISTRO_MAX_NOMBRE];  /* ensayo actual o último grabado */
    uint32_t muestras;                  /* líneas escritas en el CSV */
    uint32_t descartadas;               /* muestras perdidas por cola llena */
    uint32_t duracion_ms;
} registro_estado_t;

/* Monta el sistema de archivos y arranca la tarea escritora. */
esp_err_t registro_iniciar(void);
bool registro_disponible(void);
esp_err_t registro_espacio(size_t *total, size_t *usado);

/* Callback para celdas_iniciar(): encola la muestra si hay un ensayo activo. */
void registro_agregar_muestra(const celdas_muestra_t *muestra);

/*
 * nombre: texto opcional del usuario (se limpia a [A-Za-z0-9_-]).
 * Errores: ESP_ERR_INVALID_STATE (ya grabando), ESP_ERR_NOT_SUPPORTED (sin
 * sistema de archivos), ESP_ERR_NO_MEM (flash llena), ESP_FAIL (no se pudo
 * crear el archivo).
 */
esp_err_t registro_iniciar_ensayo(const char *nombre);

/* Vacía la cola, cierra el CSV y devuelve el resumen en "estado". */
esp_err_t registro_detener_ensayo(registro_estado_t *estado);

void registro_obtener_estado(registro_estado_t *estado);

/*
 * Último aviso generado por la grabación (p. ej. detención automática por
 * flash llena). Devuelve un id que cambia con cada aviso nuevo (0 = ninguno).
 */
uint32_t registro_obtener_aviso(char *texto, size_t len);

/* Archivos guardados. */
typedef void (*registro_cb_archivo_t)(const char *nombre, size_t bytes, void *ctx);
esp_err_t registro_listar(registro_cb_archivo_t cb, void *ctx);

/* ESP_ERR_INVALID_ARG: nombre inválido; ESP_ERR_INVALID_STATE: en grabación. */
esp_err_t registro_borrar(const char *nombre);
esp_err_t registro_abrir(const char *nombre, FILE **archivo);
