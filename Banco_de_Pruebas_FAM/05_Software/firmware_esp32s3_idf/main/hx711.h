/*
 * Driver para varias HX711 leídas de forma simultánea.
 *
 * Cada canal tiene su propio DOUT y su SCK, que puede ser propio o compartido
 * con otros canales. Todos los canales pedidos se leen con un único tren de
 * 25 pulsos, muestreando el DOUT de cada chip en cada pulso. Así funciona
 * igual con SCK independiente (PCB) o compartido (cableado de protoboard):
 * con SCK compartido no se pueden leer los chips uno por uno, porque los
 * pulsos de uno desplazarían los bits de los demás.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#define HX711_MAX_CANALES 4

typedef struct {
    gpio_num_t pin_sck[HX711_MAX_CANALES];
    gpio_num_t pin_dout[HX711_MAX_CANALES];
    int num_canales;
} hx711_bus_t;

/* Configura los GPIO. SCK queda en bajo (chips activos). */
esp_err_t hx711_iniciar(const hx711_bus_t *bus);

/* Máscara de bits con los canales que tienen un dato listo (DOUT en bajo). */
uint32_t hx711_canales_listos(const hx711_bus_t *bus);

/*
 * Lee a la vez los canales de "mascara" (canal A, ganancia 128 para la
 * siguiente conversión). Solo genera pulsos en los SCK de esos canales.
 * crudo[i] solo se escribe para los canales de la máscara.
 */
void hx711_leer(const hx711_bus_t *bus, uint32_t mascara, int32_t crudo[]);
