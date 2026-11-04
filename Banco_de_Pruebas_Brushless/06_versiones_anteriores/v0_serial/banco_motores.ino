/*
  BANCO DE PRUEBAS PARA MOTORES BRUSHLESS - ESP32
  Mide: RPM, voltaje, corriente, potencia, empuje y torque.

  Requisitos (Arduino IDE):
    - Core "esp32 by Espressif" 3.x
    - Librería "HX711" de Bogdan Necula (bogde)

  Comandos por el monitor serie (115200, "Nueva línea"):
    t <0-100>      throttle en % (limitado por THROTTLE_MAX_PCT)
    x              paro: throttle a 0
    z              tara de las 3 celdas (con motor detenido y sin carga extra)
    cal <ch> <g>   calibra la celda ch (0=empuje, 1=torque A, 2=torque B)
                   con una masa conocida en gramos puesta sobre ella.
                   Haz 'z' antes, sin carga.
    ina <0|1>      cambia el INA226 activo (0 = shunt 2 mΩ, 1 = shunt 10 mΩ)
*/

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <HX711.h>

// ====================== PINES ======================
const int PIN_HX_DT[3]  = {16, 18, 23};  // 0 = empuje, 1 = torque A, 2 = torque B
const int PIN_HX_SCK[3] = {17, 19, 25};
const int PIN_SDA = 21;
const int PIN_SCL = 22;
const int PIN_ESC = 13;   // señal PWM al ESC
const int PIN_RPM = 27;   // salida digital del sensor MH

// ====================== CONFIGURACIÓN ======================
// INA226: dirección y shunt de cada módulo (pads A0/A1 para cambiar dirección)
const uint8_t INA_ADDR[2]  = {0x40, 0x41};
const float   SHUNT_OHM[2] = {0.002f, 0.010f};
int inaActivo = 0;

// Torque: BRAZO_M = distancia del eje del motor a cada celda de torque (d/2), en metros
const float BRAZO_M = 0.05f;            // <-- AJUSTAR a tu diseño

// RPM: pulsos por revolución (nº de aspas o marcas que cortan el sensor)
const int PULSOS_POR_REV = 2;           // <-- AJUSTAR

// ESC
const int ESC_MIN_US = 1000;
const int ESC_MAX_US = 2000;
const float THROTTLE_MAX_PCT = 50.0f;   // límite de seguridad inicial, súbelo con cuidado
const float RAMPA_PCT_POR_TICK = 2.0f;  // subida máxima por cada 100 ms (20 %/s)

const float G = 9.80665f;

// ====================== VARIABLES ======================
HX711 hx[3];
Preferences prefs;

float gramos[3] = {0, 0, 0};
float vBus = 0, corriente = 0;
float rpm = 0;
float thrCmd = 0, thrAct = 0;

volatile uint32_t pulsos = 0;
volatile uint32_t ultimoPulsoUs = 0;

uint32_t tLog = 0, tRpm = 0;
uint32_t pulsosPrev = 0;

// ====================== RPM (interrupción) ======================
void IRAM_ATTR isrRpm() {
  uint32_t t = micros();
  if (t - ultimoPulsoUs > 200) {   // anti-rebote 200 µs
    pulsos++;
    ultimoPulsoUs = t;
  }
}

// ====================== ESC ======================
void escUs(int us) {
  uint32_t duty = (uint32_t)us * 65535UL / 20000UL;  // 50 Hz, 16 bits
  ledcWrite(PIN_ESC, duty);
}

void escPct(float pct) {
  int us = ESC_MIN_US + (int)((ESC_MAX_US - ESC_MIN_US) * pct / 100.0f);
  escUs(us);
}

// ====================== INA226 (registros directos) ======================
bool inaWrite(uint8_t addr, uint8_t reg, uint16_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write((uint8_t)(val >> 8));
  Wire.write((uint8_t)(val & 0xFF));
  return Wire.endTransmission() == 0;
}

bool inaRead(uint8_t addr, uint8_t reg, int16_t &out) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)addr, 2) != 2) return false;
  uint8_t hi = Wire.read();
  uint8_t lo = Wire.read();
  out = (int16_t)((hi << 8) | lo);
  return true;
}

bool inaInit(uint8_t addr) {
  // 0x4527: promedio de 16 muestras, conversión 1.1 ms, modo continuo
  return inaWrite(addr, 0x00, 0x4527);
}

void leerIna() {
  int16_t raw;
  uint8_t a = INA_ADDR[inaActivo];
  if (inaRead(a, 0x02, raw)) vBus = raw * 0.00125f;                       // 1.25 mV/LSB
  if (inaRead(a, 0x01, raw)) corriente = (raw * 0.0000025f) / SHUNT_OHM[inaActivo]; // 2.5 µV/LSB
}

// ====================== CELDAS ======================
void leerCeldas() {
  for (int i = 0; i < 3; i++) {
    if (hx[i].is_ready()) gramos[i] = hx[i].get_units(1);
  }
}

void tararCeldas() {
  Serial.println("# Tarando...");
  for (int i = 0; i < 3; i++) hx[i].tare(10);
  Serial.println("# Tara lista");
}

void calibrar(int ch, float masaG) {
  if (ch < 0 || ch > 2 || masaG <= 0) {
    Serial.println("# Uso: cal <0-2> <gramos>");
    return;
  }
  float val = hx[ch].get_value(10);   // lectura cruda menos offset
  float factor = val / masaG;
  if (factor == 0) {
    Serial.println("# Error: lectura 0, revisa conexión y que la masa esté puesta");
    return;
  }
  hx[ch].set_scale(factor);
  char clave[8];
  snprintf(clave, sizeof(clave), "cal%d", ch);
  prefs.putFloat(clave, factor);
  Serial.printf("# Celda %d calibrada, factor = %.4f\n", ch, factor);
}

// ====================== SERIAL ======================
void procesarSerial() {
  if (!Serial.available()) return;
  String s = Serial.readStringUntil('\n');
  s.trim();
  if (s.length() == 0) return;

  if (s == "x") {
    thrCmd = 0;
    thrAct = 0;
    escPct(0);
    Serial.println("# PARO");
  } else if (s == "z") {
    tararCeldas();
  } else if (s.startsWith("t ")) {
    float v = s.substring(2).toFloat();
    thrCmd = constrain(v, 0.0f, THROTTLE_MAX_PCT);
    Serial.printf("# Throttle objetivo: %.1f %%\n", thrCmd);
  } else if (s.startsWith("cal ")) {
    int ch = -1;
    float m = 0;
    sscanf(s.c_str() + 4, "%d %f", &ch, &m);
    calibrar(ch, m);
  } else if (s.startsWith("ina ")) {
    int n = s.substring(4).toInt();
    if (n == 0 || n == 1) {
      inaActivo = n;
      Serial.printf("# INA226 activo: 0x%02X, shunt %.4f ohm\n", INA_ADDR[n], SHUNT_OHM[n]);
    }
  } else {
    Serial.println("# Comando no reconocido");
  }
}

// ====================== SETUP ======================
void setup() {
  Serial.begin(115200);
  delay(300);

  // ESC: armado con señal mínima
  ledcAttach(PIN_ESC, 50, 16);
  escPct(0);

  // I2C + INA226
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  for (int i = 0; i < 2; i++) {
    bool ok = inaInit(INA_ADDR[i]);
    Serial.printf("# INA226 0x%02X: %s\n", INA_ADDR[i], ok ? "OK" : "NO RESPONDE");
  }

  // HX711 + calibración guardada
  prefs.begin("banco", false);
  for (int i = 0; i < 3; i++) {
    hx[i].begin(PIN_HX_DT[i], PIN_HX_SCK[i]);
    char clave[8];
    snprintf(clave, sizeof(clave), "cal%d", i);
    float f = prefs.getFloat(clave, 1.0f);
    if (f == 0) f = 1.0f;
    hx[i].set_scale(f);
  }
  tararCeldas();

  // RPM
  pinMode(PIN_RPM, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_RPM), isrRpm, RISING);

  // Armado del ESC
  Serial.println("# Armando ESC (3 s)...");
  delay(3000);

  Serial.println("t_ms,throttle_pct,rpm,V,I_A,P_elec_W,empuje_N,torque_Nm,P_mec_W,eficiencia_pct,g_empuje,g_torqueA,g_torqueB");
  tLog = tRpm = millis();
}

// ====================== LOOP ======================
void loop() {
  procesarSerial();
  leerCeldas();

  uint32_t ahora = millis();

  // RPM cada 250 ms
  if (ahora - tRpm >= 250) {
    uint32_t p = pulsos;
    uint32_t dp = p - pulsosPrev;
    pulsosPrev = p;
    rpm = (dp / (float)PULSOS_POR_REV) * 60000.0f / (ahora - tRpm);
    tRpm = ahora;
  }

  // Registro y rampa cada 100 ms
  if (ahora - tLog >= 100) {
    tLog = ahora;

    // Rampa de throttle
    if (thrCmd > thrAct) thrAct = min(thrCmd, thrAct + RAMPA_PCT_POR_TICK);
    else thrAct = thrCmd;
    escPct(thrAct);

    leerIna();

    float empujeN  = gramos[0] / 1000.0f * G;
    float torqueNm = ((gramos[1] - gramos[2]) / 1000.0f * G) * BRAZO_M;  // si sale negativo, invierte A y B
    float pElec    = vBus * corriente;
    float omega    = rpm * 2.0f * PI / 60.0f;
    float pMec     = torqueNm * omega;
    float efic     = (pElec > 1.0f) ? (pMec / pElec * 100.0f) : 0.0f;

    Serial.printf("%lu,%.1f,%.0f,%.3f,%.3f,%.2f,%.3f,%.4f,%.2f,%.1f,%.1f,%.1f,%.1f\n",
                  ahora, thrAct, rpm, vBus, corriente, pElec,
                  empujeN, torqueNm, pMec, efic,
                  gramos[0], gramos[1], gramos[2]);
  }
}
