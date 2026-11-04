#include "hx711.h"

#include "freertos/FreeRTOS.h"
#include "esp_rom_sys.h"

/*
 * Si SCK se queda en alto más de 60 us la HX711 entra en power-down, por eso
 * el tren de pulsos se genera con las interrupciones deshabilitadas.
 */
static portMUX_TYPE s_spinlock = portMUX_INITIALIZER_UNLOCKED;

#define BITS_DATO            24
#define PULSOS_GANANCIA_128  1   /* pulso 25: canal A, ganancia 128 */

/* Pines SCK distintos que hay que mover para leer los canales de la máscara. */
static int sck_de_mascara(const hx711_bus_t *bus, uint32_t mascara, gpio_num_t sck[])
{
    int n = 0;
    for (int i = 0; i < bus->num_canales; i++) {
        if (!(mascara & (1u << i))) {
            continue;
        }
        bool repetido = false;
        for (int j = 0; j < n; j++) {
            repetido |= (sck[j] == bus->pin_sck[i]);
        }
        if (!repetido) {
            sck[n++] = bus->pin_sck[i];
        }
    }
    return n;
}

static inline void pulsos_sck(const gpio_num_t sck[], int n, uint32_t nivel)
{
    for (int k = 0; k < n; k++) {
        gpio_set_level(sck[k], nivel);
    }
}

esp_err_t hx711_iniciar(const hx711_bus_t *bus)
{
    if (bus->num_canales < 1 || bus->num_canales > HX711_MAX_CANALES) {
        return ESP_ERR_INVALID_ARG;
    }

    uint64_t mascara_sck = 0;
    uint64_t mascara_dout = 0;
    for (int i = 0; i < bus->num_canales; i++) {
        mascara_sck |= 1ULL << bus->pin_sck[i];
        mascara_dout |= 1ULL << bus->pin_dout[i];
    }
    if (mascara_sck & mascara_dout) {
        return ESP_ERR_INVALID_ARG;     /* un pin no puede ser SCK y DOUT */
    }

    const gpio_config_t sck = {
        .pin_bit_mask = mascara_sck,
        .mode = GPIO_MODE_OUTPUT,
    };
    esp_err_t err = gpio_config(&sck);
    if (err != ESP_OK) {
        return err;
    }
    for (int i = 0; i < bus->num_canales; i++) {
        gpio_set_level(bus->pin_sck[i], 0);
    }

    /* Pull-up: una celda desconectada se ve como "nunca lista" en vez de
     * entregar ruido de un pin flotante. */
    const gpio_config_t dout = {
        .pin_bit_mask = mascara_dout,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    return gpio_config(&dout);
}

uint32_t hx711_canales_listos(const hx711_bus_t *bus)
{
    uint32_t listos = 0;
    for (int i = 0; i < bus->num_canales; i++) {
        if (gpio_get_level(bus->pin_dout[i]) == 0) {
            listos |= 1u << i;
        }
    }
    return listos;
}

void hx711_leer(const hx711_bus_t *bus, uint32_t mascara, int32_t crudo[])
{
    gpio_num_t sck[HX711_MAX_CANALES];
    const int num_sck = sck_de_mascara(bus, mascara, sck);
    uint32_t valor[HX711_MAX_CANALES] = {0};

    portENTER_CRITICAL(&s_spinlock);
    for (int bit = 0; bit < BITS_DATO; bit++) {
        pulsos_sck(sck, num_sck, 1);
        esp_rom_delay_us(1);
        for (int i = 0; i < bus->num_canales; i++) {
            valor[i] = (valor[i] << 1) | (uint32_t)gpio_get_level(bus->pin_dout[i]);
        }
        pulsos_sck(sck, num_sck, 0);
        esp_rom_delay_us(1);
    }
    for (int p = 0; p < PULSOS_GANANCIA_128; p++) {
        pulsos_sck(sck, num_sck, 1);
        esp_rom_delay_us(1);
        pulsos_sck(sck, num_sck, 0);
        esp_rom_delay_us(1);
    }
    portEXIT_CRITICAL(&s_spinlock);

    /* Complemento a 2 de 24 bits -> int32 */
    for (int i = 0; i < bus->num_canales; i++) {
        if (!(mascara & (1u << i))) {
            continue;
        }
        if (valor[i] & 0x800000u) {
            valor[i] |= 0xFF000000u;
        }
        crudo[i] = (int32_t)valor[i];
    }
}
