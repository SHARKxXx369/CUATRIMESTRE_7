/*
  BANCO DE PRUEBAS PARA MOTORES BRUSHLESS - ESP32-S3-DevKitC-1 · versión 3 (modular)

  Archivos:
    banco_config.h        pines, límites y tiempos
    banco_core.c/.h       lógica en C puro: seguridad, rampa, barrido, cálculos, API web
    sensores.cpp/.h       HX711, ADC (FZ0430, ACS758), BME280, RPM
    almacen.cpp/.h        LittleFS (CSV) y NVS (calibración)
    red_web.cpp/.h        Access Point y servidor
    pagina.h              página web

  banco_core.*, banco_config.h y pagina.h son COPIAS generadas por
  05_codigo_fuente_y_pruebas/build.py desde 01_firmware_ESP32/comun y pagina.html: edita allá.

  Requisitos: core "esp32 by Espressif" 3.x, placa "ESP32S3 Dev Module",
  librería "HX711" (bogde), Partition Scheme con LittleFS/SPIFFS.
*/
#include "banco_core.h"
#include "sensores.h"
#include "almacen.h"
#include "red_web.h"

static banco_t banco;

static void esc_us(int us) { ledcWrite(PIN_ESC, (uint32_t)us * 16383UL / 20000UL); }   // 50 Hz, 14 bits (máximo del S3)

void setup() {
  Serial.begin(115200);

  // ESC primero: señal mínima desde el arranque para que el ESC arme seguro
  ledcAttach(PIN_ESC, 50, 14);
  esc_us(ESC_MIN_US);

  almacen_init();
  banco_cfg_t cfg;
  almacen_cargar_cfg(&cfg);
  banco_init(&banco, &ALMACEN_HOOKS, NULL, &cfg, millis());

  sensores_init(&banco);
  if (!banco_tarar(&banco, 0)) Serial.println("Aviso: alguna celda no respondio a la tara inicial.");

  red_iniciar_ap();
  web_init(&banco);
  Serial.println("Banco listo.");
}

void loop() {
  uint32_t ahora = millis();
  web_servicio(&banco, ahora);
  sensores_leer(&banco, ahora);
  esc_us(banco_esc_us(banco_paso(&banco, ahora)));
}
