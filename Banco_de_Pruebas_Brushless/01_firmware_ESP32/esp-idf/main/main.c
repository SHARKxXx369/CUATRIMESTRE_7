/*
  BANCO DE PRUEBAS PARA MOTORES BRUSHLESS — firmware ESP-IDF (ESP32-S3-DevKitC-1)

  Mismo núcleo (../comun/banco_core.c) que el sketch Arduino y el SITL.
  Tarea "control" (núcleo 1, cada 1 ms): sensores -> banco_paso -> ESC.
  Tarea de httpd (de ESP-IDF): peticiones -> banco_http.
  Un mutex protege a banco_t entre las dos.
*/
#include "almacen.h"
#include "banco_core.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "red_web.h"
#include "sensores.h"

static const char *TAG = "banco";
static banco_t banco;
static SemaphoreHandle_t candado;

static uint32_t ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

// 50 Hz, 14 bits (máximo del S3): periodo de 20000 us = 16384 cuentas
static void esc_us(int us) {
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)us * 16383UL / 20000UL);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static void esc_init(void) {
  ledc_timer_config_t t = {.speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_14_BIT,
                           .timer_num = LEDC_TIMER_0, .freq_hz = 50, .clk_cfg = LEDC_AUTO_CLK};
  ESP_ERROR_CHECK(ledc_timer_config(&t));
  ledc_channel_config_t c = {.gpio_num = PIN_ESC, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
                             .timer_sel = LEDC_TIMER_0, .duty = (uint32_t)ESC_MIN_US * 16383UL / 20000UL};
  ESP_ERROR_CHECK(ledc_channel_config(&c));
}

static void tarea_control(void *arg) {
  (void)arg;
  TickType_t t = xTaskGetTickCount();
  for (;;) {
    xSemaphoreTake(candado, portMAX_DELAY);
    uint32_t ahora = ms();
    sensores_leer(&banco, ahora);
    float thr = banco_paso(&banco, ahora);
    xSemaphoreGive(candado);
    esc_us(banco_esc_us(thr));
    vTaskDelayUntil(&t, 1);
  }
}

void app_main(void) {
  esc_init();   // primero: señal mínima para que el ESC arme seguro

  almacen_init();
  banco_cfg_t cfg;
  almacen_cargar_cfg(&cfg);
  banco_init(&banco, &ALMACEN_HOOKS, NULL, &cfg, ms());

  sensores_init(&banco);
  if (!banco_tarar(&banco, 0)) ESP_LOGW(TAG, "Alguna celda no respondio a la tara inicial.");

  candado = xSemaphoreCreateMutex();
  red_iniciar_ap();
  web_iniciar(&banco, candado);
  xTaskCreatePinnedToCore(tarea_control, "control", 6144, NULL, 5, NULL, 1);
  ESP_LOGI(TAG, "Banco listo.");
}
