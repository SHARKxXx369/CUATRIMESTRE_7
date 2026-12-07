// sensores.c — versión ESP-IDF de los mismos sensores que el sketch Arduino.
#include "sensores.h"
#include "bme280.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "sensores";
static const int PIN_DOUT[NCELDAS] = PINES_DOUT;
static const int PIN_SCK[NCELDAS]  = PINES_SCK;

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t cali;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile uint32_t pulsos = 0, ultimo_pulso_us = 0;
static uint32_t t_adc = 0, t_bme = 0;
static i2c_master_dev_handle_t bme = NULL;
static bme280_cal_t bme_cal;

/* ---------------- HX711 ---------------- */
static bool hx_listo(int c) { return gpio_get_level(PIN_DOUT[c]) == 0; }

// 24 bits + 1 pulso (canal A, ganancia 128). Con interrupciones bloqueadas:
// si SCK queda en alto > 60 us el HX711 se apaga.
static int32_t hx_leer(int c) {
  uint32_t v = 0;
  portENTER_CRITICAL(&mux);
  for (int k = 0; k < 24; k++) {
    gpio_set_level(PIN_SCK[c], 1);
    esp_rom_delay_us(1);
    v = (v << 1) | (uint32_t)gpio_get_level(PIN_DOUT[c]);
    gpio_set_level(PIN_SCK[c], 0);
    esp_rom_delay_us(1);
  }
  gpio_set_level(PIN_SCK[c], 1);
  esp_rom_delay_us(1);
  gpio_set_level(PIN_SCK[c], 0);
  portEXIT_CRITICAL(&mux);
  if (v & 0x800000) v |= 0xFF000000;   // signo de 24 bits
  return (int32_t)v;
}

bool sensores_hx_promedio(void *ctx, int c, int n, double *raw) {
  (void)ctx;
  double suma = 0;
  for (int k = 0; k < n; k++) {
    int64_t t0 = esp_timer_get_time();
    while (!hx_listo(c)) {
      if (esp_timer_get_time() - t0 > 500000) return false;
      vTaskDelay(pdMS_TO_TICKS(2));
    }
    suma += hx_leer(c);
  }
  *raw = suma / n;
  return true;
}

/* ---------------- ADC (FZ0430 y ACS758) ---------------- */
static void adc_init(void) {
  adc_oneshot_unit_init_cfg_t u = {.unit_id = ADC_UNIT_1};
  ESP_ERROR_CHECK(adc_oneshot_new_unit(&u, &adc));
  adc_oneshot_chan_cfg_t c = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
  adc_channel_t canal;
  adc_unit_t unidad;
  const int pines[2] = {PIN_ADC_VOLT, PIN_ADC_CORR};
  for (int i = 0; i < 2; i++) {
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(pines[i], &unidad, &canal));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, canal, &c));
    gpio_set_pull_mode(pines[i], GPIO_FLOATING);   // sin pull-up/pull-down: no alterar el divisor
  }
  adc_cali_curve_fitting_config_t k = {.unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_12};
  ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&k, &cali));
}

static bool adc_mv(int pin, float *mv) {
  adc_channel_t canal;
  adc_unit_t unidad;
  if (adc_oneshot_io_to_channel(pin, &unidad, &canal) != ESP_OK) return false;
  int32_t suma = 0;
  for (int k = 0; k < ADC_MUESTRAS; k++) {
    int v;
    if (adc_oneshot_get_calibrated_result(adc, cali, canal, &v) != ESP_OK) return false;
    suma += v;
  }
  *mv = (float)suma / ADC_MUESTRAS;
  return true;
}

/* ---------------- RPM (TCRT5000: DO baja al pasar la marca reflejante) ---------------- */
static void IRAM_ATTR isr_rpm(void *arg) {
  (void)arg;
  uint32_t t = (uint32_t)esp_timer_get_time();
  if (t - ultimo_pulso_us > RPM_ANTIRREBOTE_US) { pulsos = pulsos + 1; ultimo_pulso_us = t; }
}

static void bme_init(i2c_master_bus_handle_t bus) {
  const uint8_t dir[2] = {BME_ADDR_0, BME_ADDR_1};
  for (int i = 0; i < 2 && !bme; i++) {
    if (i2c_master_probe(bus, dir[i], 10) != ESP_OK) continue;
    i2c_device_config_t d = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = dir[i], .scl_speed_hz = 400000};
    i2c_master_dev_handle_t h;
    if (i2c_master_bus_add_device(bus, &d, &h) != ESP_OK) continue;
    uint8_t r = 0xD0, id = 0, c1[BME280_LEN_CAL1], c2[BME280_LEN_CAL2];
    bool ok = i2c_master_transmit_receive(h, &r, 1, &id, 1, 10) == ESP_OK && id == BME280_ID;
    if (!ok) { ESP_LOGW(TAG, "0x%02X no es BME280 (id 0x%02X)", dir[i], id); continue; }
    r = 0x88;
    ok = i2c_master_transmit_receive(h, &r, 1, c1, sizeof c1, 10) == ESP_OK;
    r = 0xE1;
    ok = ok && i2c_master_transmit_receive(h, &r, 1, c2, sizeof c2, 10) == ESP_OK;
    if (!ok) continue;
    bme280_cal(&bme_cal, c1, c2);
    const uint8_t cfg[3][2] = {{0xF2, 0x01}, {0xF5, 0xA0}, {0xF4, 0x27}};   // hum x1, reposo 1 s, T/P x1 normal
    for (int k = 0; k < 3; k++) i2c_master_transmit(h, cfg[k], 2, 10);
    bme = h;
  }
  ESP_LOGI(TAG, "BME280: %s", bme ? "OK" : "NO RESPONDE");
}

void sensores_init(banco_t *b) {
  for (int c = 0; c < NCELDAS; c++) {
    gpio_set_direction(PIN_DOUT[c], GPIO_MODE_INPUT);
    gpio_set_pull_mode(PIN_DOUT[c], GPIO_PULLUP_ONLY);   // desconectado = nunca "listo", no basura
    gpio_set_direction(PIN_SCK[c], GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_SCK[c], 0);
  }

  i2c_master_bus_config_t bus_cfg = {
    .i2c_port = I2C_NUM_0, .sda_io_num = PIN_SDA, .scl_io_num = PIN_SCL,
    .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
    .flags.enable_internal_pullup = true,
  };
  i2c_master_bus_handle_t bus;
  ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &bus));
  adc_init();
  bme_init(bus);

  gpio_config_t io = {.pin_bit_mask = 1ULL << PIN_RPM, .mode = GPIO_MODE_INPUT,
                      .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_NEGEDGE};
  gpio_config(&io);
  gpio_install_isr_service(0);
  gpio_isr_handler_add(PIN_RPM, isr_rpm, NULL);
}

void sensores_leer(banco_t *b, uint32_t ahora) {
  for (int c = 0; c < NCELDAS; c++) {
    bool r = hx_listo(c);
    banco_hx(b, c, r, r ? hx_leer(c) : 0, ahora);
  }

  if (ahora - t_adc >= ADC_PERIODO_MS) {
    t_adc = ahora;
    float mv_v = 0, mv_i = 0;
    bool ok = adc_mv(PIN_ADC_VOLT, &mv_v) && adc_mv(PIN_ADC_CORR, &mv_i);
    banco_adc(b, ok, mv_v, mv_i);
  }

  if (bme && ahora - t_bme >= BME_PERIODO_MS) {
    t_bme = ahora;
    uint8_t r = 0xF7, d[BME280_LEN_DATOS];
    if (i2c_master_transmit_receive(bme, &r, 1, d, sizeof d, 10) == ESP_OK) {
      float t, h, pr;
      bme280_compensar(&bme_cal, d, &t, &h, &pr);
      banco_ambiente(b, t, h, pr, ahora);
    }
  }

  portENTER_CRITICAL(&mux);
  uint32_t p = pulsos, t = ultimo_pulso_us;
  portEXIT_CRITICAL(&mux);
  banco_rpm(b, p, t, (uint32_t)esp_timer_get_time());
}
