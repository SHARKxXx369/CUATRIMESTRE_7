/*
  BANCO DE PRUEBAS PARA MOTORES BRUSHLESS — firmware ESP-IDF (ESP32-S3-DevKitC-1)

  Mismo núcleo (../comun/banco_core.c) que el sketch Arduino y el SITL.
  Tarea "control" (núcleo 1, cada 1 ms): sensores -> banco_paso -> ESC.
  Tarea de httpd (de ESP-IDF): peticiones -> banco_http.
  Un mutex protege a banco_t entre las dos.
*/
#include "almacen.h"
#include "banco_core.h"
#include "driver/gpio.h"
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
static int esc_us_actual = -1;   // último pulso escrito, para el diagnóstico

static void esc_us(int us) {
  if (us == esc_us_actual) return;   // solo se reescribe el PWM cuando cambia
  esc_us_actual = us;
  ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, (uint32_t)us * 16383UL / 20000UL);
  ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

/* Revisión del PWM: el pin del ESC también es entrada; cada flanco se mide con el
   temporizador, así se comprueba que la señal sale realmente del pin. */
static volatile int64_t t_subida = 0, t_subida_prev = 0;
static volatile uint32_t pwm_alto = 0, pwm_periodo = 0;
static void IRAM_ATTR isr_pwm(void *arg) {
  (void)arg;
  int64_t t = esp_timer_get_time();
  if (gpio_get_level(PIN_ESC)) {
    if (t_subida) pwm_periodo = (uint32_t)(t - t_subida);
    t_subida = t;
  } else if (t_subida) {
    pwm_alto = (uint32_t)(t - t_subida);
  }
}

static void esc_init(void) {
  ledc_timer_config_t t = {.speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_14_BIT,
                           .timer_num = LEDC_TIMER_0, .freq_hz = 50, .clk_cfg = LEDC_AUTO_CLK};
  ESP_ERROR_CHECK(ledc_timer_config(&t));
  ledc_channel_config_t c = {.gpio_num = PIN_ESC, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
                             .timer_sel = LEDC_TIMER_0, .duty = (uint32_t)ESC_MIN_US * 16383UL / 20000UL};
  ESP_ERROR_CHECK(ledc_channel_config(&c));
  gpio_input_enable(PIN_ESC);
  gpio_set_intr_type(PIN_ESC, GPIO_INTR_ANYEDGE);
}

static void tarea_control(void *arg) {
  (void)arg;
  TickType_t t = xTaskGetTickCount();
  for (;;) {
    xSemaphoreTake(candado, portMAX_DELAY);
    uint32_t ahora = ms();
    sensores_leer(&banco, ahora);
    // pulso medido; si no hubo flancos en 100 ms, el pin no está oscilando
    bool vivo = (esp_timer_get_time() - t_subida) < 100000;
    banco_pwm_medido(&banco, vivo ? (float)pwm_alto : 0.0f, vivo ? (float)pwm_periodo : 0.0f);
    float thr = banco_paso(&banco, ahora);
    xSemaphoreGive(candado);
    esc_us(banco_esc_us(thr));
    vTaskDelayUntil(&t, 1);
  }
}

// Cada 2 s escribe por el puerto serie el estado de todos los sensores (diagnóstico de cableado).
static void tarea_diagnostico(void *arg) {
  (void)arg;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(2000));
    xSemaphoreTake(candado, portMAX_DELAY);
    banco_t *b = &banco;
    uint32_t ahora = ms();
    char cel[NCELDAS][24];
    for (int i = 0; i < NCELDAS; i++) {
      bool ok = b->ultima_fresca[i] && (ahora - b->ultima_fresca[i]) <= UMBRAL_CORTE_MS;
      snprintf(cel[i], sizeof cel[i], ok ? "%.3f kg" : "SIN DATO", b->kg[i]);
    }
    bool amb = b->ambiente_visto && (ahora - b->t_ambiente) <= AMBIENTE_TIMEOUT_MS;
    ESP_LOGI("diag", "C1 %s | C2 %s | C3 %s | ADC V %.0f mV, I %.0f mV, cero %.0f, %s | V %.2f, I %.2f A | RPM %.0f (%lu pulsos) | BME %s %.1f C %.0f %% %.0f Pa | %s, thr %.1f %% -> ESC %d us (medido %.0f us / %.0f us)",
             cel[0], cel[1], cel[2], b->mv_v_crudo, b->mv_i_crudo, b->cero_listo ? b->cero_mv : 0.0f,
             b->adc_ok ? "OK" : "INVALIDO", b->v_bus, b->corriente, b->rpm, (unsigned long)b->pulsos_prev,
             amb ? "OK" : "SIN DATO", b->temp_c, b->hum_pct, b->pres_pa, b->armado ? "ARMADO" : "desarmado", b->thr_act, esc_us_actual, b->pwm_alto_us, b->pwm_periodo_us);
    xSemaphoreGive(candado);
  }
}

void app_main(void) {
  esc_init();   // primero: señal mínima para que el ESC arme seguro

  almacen_init();
  banco_cfg_t cfg;
  almacen_cargar_cfg(&cfg);
  banco_init(&banco, &ALMACEN_HOOKS, NULL, &cfg, ms());

  sensores_init(&banco);   // instala el servicio de interrupciones GPIO
  gpio_isr_handler_add(PIN_ESC, isr_pwm, NULL);
  if (!banco_tarar(&banco, 0)) ESP_LOGW(TAG, "Alguna celda no respondio a la tara inicial.");

  candado = xSemaphoreCreateMutex();
  red_iniciar_ap();
  web_iniciar(&banco, candado);
  xTaskCreatePinnedToCore(tarea_control, "control", 6144, NULL, 5, NULL, 1);
  xTaskCreatePinnedToCore(tarea_diagnostico, "diag", 4096, NULL, 1, NULL, 0);
  ESP_LOGI(TAG, "Banco listo.");
}
