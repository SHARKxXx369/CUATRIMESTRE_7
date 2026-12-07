// sensores.cpp — HX711 (librería bogde), ADC (divisor FZ0430 y ACS758), BME280 y RPM (TCRT5000) por interrupción.
#include <Arduino.h>
#include <Wire.h>
#include "HX711.h"
#include "sensores.h"
#include "bme280.h"

static const int PIN_DOUT[NCELDAS] = PINES_DOUT;
static const int PIN_SCK[NCELDAS]  = PINES_SCK;

static HX711 hx[NCELDAS];
static volatile uint32_t pulsos = 0, ultimo_pulso_us = 0;
static uint32_t t_adc = 0, t_bme = 0;
static uint8_t bme_addr = 0;
static bme280_cal_t bme_cal;

static void IRAM_ATTR isr_rpm() {
  uint32_t t = micros();
  if (t - ultimo_pulso_us > RPM_ANTIRREBOTE_US) { pulsos = pulsos + 1; ultimo_pulso_us = t; }
}

static bool i2c_leer(uint8_t a, uint8_t reg, uint8_t *d, int n) {
  Wire.beginTransmission(a);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0 || Wire.requestFrom((int)a, n) != n) return false;
  for (int k = 0; k < n; k++) d[k] = Wire.read();
  return true;
}

static bool i2c_escribir(uint8_t a, uint8_t reg, uint8_t v) {
  Wire.beginTransmission(a);
  Wire.write(reg);
  Wire.write(v);
  return Wire.endTransmission() == 0;
}

static void bme_init() {
  const uint8_t dir[2] = {BME_ADDR_0, BME_ADDR_1};
  for (int i = 0; i < 2 && !bme_addr; i++) {
    uint8_t id = 0, c1[BME280_LEN_CAL1], c2[BME280_LEN_CAL2];
    if (!i2c_leer(dir[i], 0xD0, &id, 1)) continue;
    if (id != BME280_ID) { Serial.printf("0x%02X no es BME280 (id 0x%02X)\n", dir[i], id); continue; }
    if (!i2c_leer(dir[i], 0x88, c1, sizeof c1) || !i2c_leer(dir[i], 0xE1, c2, sizeof c2)) continue;
    bme280_cal(&bme_cal, c1, c2);
    i2c_escribir(dir[i], 0xF2, 0x01);   // humedad x1 (debe ir antes de ctrl_meas)
    i2c_escribir(dir[i], 0xF5, 0xA0);   // reposo 1 s
    i2c_escribir(dir[i], 0xF4, 0x27);   // T x1, P x1, modo normal
    bme_addr = dir[i];
  }
  Serial.println(bme_addr ? "BME280: OK" : "BME280: NO RESPONDE");
}

// Promedio crudo con timeout (la librería bloquea para siempre si la celda no está).
bool sensores_hx_promedio(void *, int celda, int n, double *raw) {
  double suma = 0;
  for (int k = 0; k < n; k++) {
    uint32_t t0 = millis();
    while (!hx[celda].is_ready()) {
      if (millis() - t0 > 500) return false;
      delay(2);
    }
    suma += hx[celda].read();
  }
  *raw = suma / n;
  return true;
}

void sensores_init(banco_t *b) {
  for (int i = 0; i < NCELDAS; i++) {
    hx[i].begin(PIN_DOUT[i], PIN_SCK[i]);
    pinMode(PIN_DOUT[i], INPUT_PULLUP);   // desconectado = nunca "listo", no basura
  }

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  analogSetAttenuation(ADC_11db);
  pinMode(PIN_ADC_VOLT, INPUT);
  pinMode(PIN_ADC_CORR, INPUT);

  bme_init();

  pinMode(PIN_RPM, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_RPM), isr_rpm, FALLING);
}

void sensores_leer(banco_t *b, uint32_t ahora) {
  for (int i = 0; i < NCELDAS; i++) {
    bool r = hx[i].is_ready();
    banco_hx(b, i, r, r ? hx[i].read() : 0, ahora);
  }

  if (ahora - t_adc >= ADC_PERIODO_MS) {
    t_adc = ahora;
    uint32_t mv_v = 0, mv_i = 0;
    for (int k = 0; k < ADC_MUESTRAS; k++) {
      mv_v += analogReadMilliVolts(PIN_ADC_VOLT);
      mv_i += analogReadMilliVolts(PIN_ADC_CORR);
    }
    banco_adc(b, true, (float)mv_v / ADC_MUESTRAS, (float)mv_i / ADC_MUESTRAS);
  }

  if (bme_addr && ahora - t_bme >= BME_PERIODO_MS) {
    t_bme = ahora;
    uint8_t d[BME280_LEN_DATOS];
    if (i2c_leer(bme_addr, 0xF7, d, sizeof d)) {
      float t, h, pr;
      bme280_compensar(&bme_cal, d, &t, &h, &pr);
      banco_ambiente(b, t, h, pr, ahora);
    }
  }

  noInterrupts();
  uint32_t p = pulsos, t = ultimo_pulso_us;
  interrupts();
  banco_rpm(b, p, t, micros());
}
