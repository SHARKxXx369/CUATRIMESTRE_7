/*
  BANCO DE PRUEBAS PARA MOTORES BRUSHLESS - ESP32 (DevKit 30 pines)  ·  versión 2

  Celdas:  C1 = empuje | C2 y C3 = torque (diferencial)
  Mide:    empuje, torque, RPM, voltaje, corriente, potencias y eficiencia.
  Control: throttle del ESC desde la página, con armado, paro, failsafe y límites.
  Nuevo:   barrido automático de throttle (curva característica), gráficas en la página,
           límites de corriente y voltaje, gestión de archivos.

  Requisitos (Arduino IDE):
    - Core "esp32 by Espressif" 3.x, placa "ESP32 Dev Module"
    - Librería "HX711" de Bogdan Necula (bogde)
    - Partition Scheme con espacio para LittleFS/SPIFFS (p. ej. "Default 4MB with spiffs")
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Wire.h>
#include "esp_wifi.h"
#include "HX711.h"
#include <LittleFS.h>
#include <math.h>

const char* SSID = "BANCO_MOTORES";
const char* PASSWORD = "12345678";

WebServer server(80);
Preferences prefs;

// ====================== PINES (ESP32 DevKit 30 pines) ======================
// Evitados a propósito: 0, 2, 12, 15 (arranque), 1 y 3 (USB serie), 6 a 11 (flash).
const int NCELDAS = 3;
const int PIN_DOUT[NCELDAS] = {16, 18, 23};   // C1 empuje, C2 torque A, C3 torque B
const int PIN_SCK[NCELDAS]  = {17, 19, 25};   // un SCK propio por celda
const int PIN_SDA = 21;
const int PIN_SCL = 22;
const int PIN_ESC = 13;    // señal PWM al ESC
const int PIN_RPM = 27;    // salida del sensor de RPM (Hall o MH)

// ====================== CONFIGURACIÓN ======================
const uint8_t INA_ADDR[2]  = {0x40, 0x41};
const float   SHUNT_OHM[2] = {0.002f, 0.010f};

const int   ESC_MIN_US = 1000;
const int   ESC_MAX_US = 2000;
const float THROTTLE_MAX_PCT = 50.0f;           // límite de seguridad, súbelo con cuidado
const float RAMPA_PCT_POR_TICK = 2.0f;          // por cada 100 ms (20 %/s)
const unsigned long TIMEOUT_WEB_MS = 3000;      // sin contacto con la página => motor detenido

const float G = 9.80665f;

// Parámetros ajustables desde la página (se guardan en memoria)
float brazoCm = 5.0f;    // distancia del eje del motor a cada celda de torque
int   pulsosRev = 1;     // pulsos por vuelta del sensor de RPM
int   inaActivo = 0;     // 0 o 1: cuál INA226 está en serie con el ESC
float imaxA = 30.0f;     // corriente máxima (0 = sin límite)
float vminV = 0.0f;      // voltaje mínimo bajo carga (0 = sin límite)
int   invTorque = 0;     // 1 = invierte el signo del torque

// ====================== CELDAS ======================
HX711 scale[NCELDAS];
float factor[NCELDAS] = {-22822.33f, -22378.17f, -22674.34f};
const char* NVS_KEY[NCELDAS] = {"f1", "f2", "f3"};

float kg[NCELDAS] = {0, 0, 0};
bool  listo[NCELDAS] = {false, false, false};

float ultimoKg[NCELDAS] = {0, 0, 0};
int   rechazos[NCELDAS] = {0, 0, 0};
const float SALTO_MAX_KG = 5.0f;

float filtrarPico(int i, float nuevo) {
  if (fabsf(nuevo - ultimoKg[i]) > SALTO_MAX_KG && rechazos[i] < 3) {
    rechazos[i]++;
    return ultimoKg[i];
  }
  rechazos[i] = 0;
  ultimoKg[i] = nuevo;
  return nuevo;
}

const unsigned long UMBRAL_CORTE_MS = 500;
unsigned long ultimaFresca[NCELDAS] = {0, 0, 0};
bool gap[NCELDAS] = {false, false, false};
unsigned int cortes[NCELDAS] = {0, 0, 0};

// ====================== ELÉCTRICO / RPM / MOTOR ======================
bool  inaOk[2] = {false, false};
float vBus = 0, corriente = 0;
float rpm = 0;
float thrCmd = 0, thrAct = 0;
bool  armado = false;

volatile uint32_t pulsos = 0;
volatile uint32_t ultimoPulsoUs = 0;
uint32_t pulsosPrev = 0;

float lecturaEmpuje = 0;   // N
float torqueNm = 0;
float pElec = 0, pMec = 0, efic = 0, gPorW = 0;

unsigned long tIna = 0, tRpm = 0, tRampa = 0;
unsigned long ultimoContactoWeb = 0;
unsigned long tSobrecorriente = 0, tSubvoltaje = 0;

// ====================== GRABACIÓN ======================
bool streaming = false;
unsigned long startTime = 0;
unsigned long lastSample = 0;
const int SAMPLE_INTERVAL = 50;   // ms entre líneas del CSV (20 por segundo)

File dataFile;
const char* FILE_PATH = "/telemetria.csv";
const char* FILE_BAR  = "/barrido.csv";
bool fsOk = false;
unsigned long muestrasGuardadas = 0;

unsigned long ultimoCheckWifi = 0;
const unsigned long INTERVALO_CHECK_WIFI = 5000;
unsigned int wifiReconexionesDurante = 0;

const int FLUSH_CADA_N_MUESTRAS = 10;
int muestrasDesdeFlush = 0;
int erroresEscrituraConsecutivos = 0;
String avisoPendiente = "";
const size_t ESPACIO_MINIMO_BYTES = 100 * 1024;

// ====================== BARRIDO AUTOMÁTICO ======================
const int MAX_PTS = 64;
float pts[MAX_PTS][10];   // [thr, rpm, V, I, Pelec, empuje N, torque, Pmec, efic, gf/W]
int   nPts = 0;
bool  swOn = false, swRec = false;
float swFrom = 0, swTo = 0, swStep = 0, swCur = 0;
unsigned long swDwell = 0, swT0 = 0, tSw = 0;
int   swIdx = 0, swTot = 0;
double swAcc[9];
int   swN = 0;

// ---------------------------------------------------------------
// Interfaz HTML (se genera desde pagina.html)
// ---------------------------------------------------------------
const char INDEX_HTML[] PROGMEM = R"rawliteral(@@HTML@@)rawliteral";

// ---------------------------------------------------------------
// RPM (interrupción)
// ---------------------------------------------------------------
void IRAM_ATTR isrRpm() {
  uint32_t t = micros();
  if (t - ultimoPulsoUs > 200) {   // anti-rebote 200 µs
    pulsos++;
    ultimoPulsoUs = t;
  }
}

// ---------------------------------------------------------------
// ESC
// ---------------------------------------------------------------
void escPct(float pct) {
  int us = ESC_MIN_US + (int)((ESC_MAX_US - ESC_MIN_US) * pct / 100.0f);
  uint32_t duty = (uint32_t)us * 65535UL / 20000UL;   // 50 Hz, 16 bits
  ledcWrite(PIN_ESC, duty);
}

// ---------------------------------------------------------------
// Grabación continua
// ---------------------------------------------------------------
bool iniciarGrabacion(String &mensaje) {
  if (!fsOk) { mensaje = "ERROR: la memoria flash no esta disponible, no se puede grabar."; return false; }
  if (dataFile) dataFile.close();
  dataFile = LittleFS.open(FILE_PATH, "w");
  if (!dataFile) { mensaje = "ERROR: no se pudo crear el archivo en flash. Revisa Tools > Partition Scheme en Arduino IDE."; return false; }
  dataFile.println("Tiempo_ms,Throttle_pct,RPM,V,I_A,P_elec_W,C1_kg,C2_kg,C3_kg,Empuje_N,Torque_Nm,P_mec_W,Eficiencia_pct,Empuje_gf_por_W");
  dataFile.flush();
  startTime = millis();
  lastSample = millis();
  muestrasGuardadas = 0;
  muestrasDesdeFlush = 0;
  wifiReconexionesDurante = 0;
  for (int i = 0; i < NCELDAS; i++) { cortes[i] = 0; gap[i] = false; ultimaFresca[i] = millis(); }
  streaming = true;
  mensaje = "Grabacion iniciada.";
  size_t libres = LittleFS.totalBytes() - LittleFS.usedBytes();
  if (libres < ESPACIO_MINIMO_BYTES) mensaje += " Advertencia: quedan solo " + String(libres / 1024) + " KB libres.";
  return true;
}

String detenerGrabacion() {
  streaming = false;
  unsigned long duracionMs = millis() - startTime;
  if (dataFile) { dataFile.flush(); dataFile.close(); }
  String m = "Grabacion detenida: " + String(muestrasGuardadas) + " muestras (" + String(duracionMs / 1000.0, 1) + " s).";
  bool sinCortes = true;
  for (int i = 0; i < NCELDAS; i++) {
    if (cortes[i] > 0) { m += " Aviso: C" + String(i + 1) + " tuvo " + String(cortes[i]) + " corte(s) de senal."; sinCortes = false; }
  }
  if (wifiReconexionesDurante > 0) m += " Hubo " + String(wifiReconexionesDurante) + " reconexion(es) de WiFi.";
  if (sinCortes && wifiReconexionesDurante == 0) m += " Sin cortes detectados.";
  return m;
}

// ---------------------------------------------------------------
// Barrido: guardado y aborto
// ---------------------------------------------------------------
void guardarBarridoCSV() {
  if (!fsOk || nPts == 0) return;
  File f = LittleFS.open(FILE_BAR, "w");
  if (!f) return;
  f.println("Throttle_pct,RPM,V,I_A,P_elec_W,Empuje_N,Torque_Nm,P_mec_W,Eficiencia_pct,Empuje_gf_por_W");
  char linea[160];
  for (int i = 0; i < nPts; i++) {
    int len = snprintf(linea, sizeof(linea), "%.0f,%.0f,%.3f,%.3f,%.1f,%.3f,%.4f,%.1f,%.1f,%.2f\n",
                       pts[i][0], pts[i][1], pts[i][2], pts[i][3], pts[i][4],
                       pts[i][5], pts[i][6], pts[i][7], pts[i][8], pts[i][9]);
    f.write((const uint8_t*)linea, len);
  }
  f.close();
}

void abortarBarrido(const String &motivo) {
  if (!swOn) return;
  swOn = false;
  guardarBarridoCSV();
  if (swRec && streaming) detenerGrabacion();
  avisoPendiente = motivo + " Puntos conservados: " + String(nPts) + ".";
}

// Detiene el motor, lo desarma y aborta cualquier barrido.
void pararMotor(const String &motivo = "") {
  thrCmd = 0;
  thrAct = 0;
  escPct(0);
  armado = false;
  if (swOn) abortarBarrido(motivo.length() ? motivo : String("Barrido abortado."));
  else if (motivo.length()) avisoPendiente = motivo;
}

// ---------------------------------------------------------------
// INA226 (registros directos)
// ---------------------------------------------------------------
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

void inaInit() {
  for (int i = 0; i < 2; i++) {
    // 0x4527: promedio de 16 muestras, conversión 1.1 ms, modo continuo
    inaOk[i] = inaWrite(INA_ADDR[i], 0x00, 0x4527);
    Serial.printf("INA226 0x%02X: %s\n", INA_ADDR[i], inaOk[i] ? "OK" : "NO RESPONDE");
  }
}

void leerIna() {
  int16_t raw;
  uint8_t a = INA_ADDR[inaActivo];
  bool ok1 = inaRead(a, 0x02, raw);
  if (ok1) vBus = raw * 0.00125f;                                   // 1.25 mV/LSB
  bool ok2 = inaRead(a, 0x01, raw);
  if (ok2) corriente = (raw * 0.0000025f) / SHUNT_OHM[inaActivo];  // 2.5 µV/LSB
  inaOk[inaActivo] = ok1 && ok2;
}

// ---------------------------------------------------------------
// Muestreo
// ---------------------------------------------------------------
void actualizarLecturas() {
  unsigned long ahora = millis();
  for (int i = 0; i < NCELDAS; i++) {
    bool r = scale[i].is_ready();
    if (r) {
      kg[i] = filtrarPico(i, scale[i].get_units(1));
      ultimaFresca[i] = ahora;
      gap[i] = false;
    } else if (streaming && !gap[i] && (ahora - ultimaFresca[i] > UMBRAL_CORTE_MS)) {
      gap[i] = true;
      cortes[i]++;
    }
    listo[i] = r;
  }
}

void actualizarDerivados() {
  lecturaEmpuje = kg[0] * G;                                            // N
  torqueNm = ((kg[1] - kg[2]) * G) * (brazoCm / 100.0f) * (invTorque ? -1.0f : 1.0f);   // N·m
  float omega = rpm * 2.0f * PI / 60.0f;
  pElec = vBus * corriente;
  pMec = fabsf(torqueNm * omega);
  efic = (pElec > 1.0f) ? (pMec / pElec * 100.0f) : 0.0f;
  gPorW = (pElec > 1.0f) ? (kg[0] * 1000.0f / pElec) : 0.0f;           // gf/W
}

// ---------------------------------------------------------------
// Barrido: máquina de estados (se llama en cada vuelta de loop)
// ---------------------------------------------------------------
void servicioBarrido(unsigned long ahora) {
  if (!swOn) return;
  unsigned long el = ahora - swT0;

  // segunda mitad del escalón: se promedia (la primera mitad deja que el motor se estabilice)
  if (el >= swDwell / 2 && (ahora - tSw) >= 50) {
    tSw = ahora;
    swAcc[0] += rpm;      swAcc[1] += vBus;          swAcc[2] += corriente;
    swAcc[3] += pElec;    swAcc[4] += lecturaEmpuje; swAcc[5] += torqueNm;
    swAcc[6] += pMec;     swAcc[7] += efic;          swAcc[8] += gPorW;
    swN++;
  }

  if (el >= swDwell) {
    if (swN > 0 && nPts < MAX_PTS) {
      pts[nPts][0] = swCur;
      for (int k = 0; k < 9; k++) pts[nPts][k + 1] = (float)(swAcc[k] / swN);
      nPts++;
    }
    swIdx++;
    swCur += swStep;
    if (swCur > swTo + 0.001f) {
      swOn = false;
      thrCmd = 0;
      armado = false;
      guardarBarridoCSV();
      if (swRec && streaming) detenerGrabacion();
      avisoPendiente = "Barrido terminado: " + String(nPts) + " puntos guardados.";
    } else {
      thrCmd = swCur;
      swT0 = ahora;
      swN = 0;
      for (int k = 0; k < 9; k++) swAcc[k] = 0;
    }
  }
}

// ---------------------------------------------------------------
// Grabación al CSV
// ---------------------------------------------------------------
void registrarMuestra() {
  if (!dataFile) return;
  unsigned long t = millis() - startTime;

  char linea[200];
  int len = snprintf(linea, sizeof(linea),
                     "%lu,%.0f,%.0f,%.3f,%.3f,%.1f,%.3f,%.3f,%.3f,%.3f,%.4f,%.1f,%.1f,%.1f\n",
                     t, thrAct, rpm, vBus, corriente, pElec,
                     kg[0], kg[1], kg[2], lecturaEmpuje, torqueNm, pMec, efic, gPorW);
  size_t escritos = dataFile.write((const uint8_t*)linea, len);

  if (escritos == (size_t)len) {
    muestrasGuardadas++;
    erroresEscrituraConsecutivos = 0;
  } else {
    erroresEscrituraConsecutivos++;
    size_t libres = LittleFS.totalBytes() - LittleFS.usedBytes();
    Serial.printf("Fallo de escritura #%d (esperados %d, escritos %u). Libres: %u bytes. Heap: %u\n",
                  erroresEscrituraConsecutivos, len, (unsigned)escritos, (unsigned)libres, ESP.getFreeHeap());
    if (erroresEscrituraConsecutivos >= 3 && libres < 4096) {
      streaming = false;
      dataFile.flush();
      dataFile.close();
      avisoPendiente = "ERROR: la grabacion se detuvo, la memoria flash esta casi llena. Descarga y borra archivos.";
    } else if (erroresEscrituraConsecutivos >= 15) {
      streaming = false;
      dataFile.flush();
      dataFile.close();
      avisoPendiente = "ERROR: fallos repetidos al escribir en flash. Revisa el monitor serie.";
    }
  }

  muestrasDesdeFlush++;
  if (muestrasDesdeFlush >= FLUSH_CADA_N_MUESTRAS) {
    dataFile.flush();
    muestrasDesdeFlush = 0;
  }
}

// ---------------------------------------------------------------
// Utilidades de archivos
// ---------------------------------------------------------------
size_t tamanoArchivo(const char* ruta) {
  if (!fsOk || !LittleFS.exists(ruta)) return 0;
  File f = LittleFS.open(ruta, "r");
  if (!f) return 0;
  size_t n = f.size();
  f.close();
  return n;
}

// ---------------------------------------------------------------
// Controladores del servidor web
// ---------------------------------------------------------------
#define TF(b) ((b) ? "true" : "false")

void enviarJson(const String &json) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void handleRoot() {
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleMonitor() {
  ultimoContactoWeb = millis();   // la página consulta cada 200 ms: sirve de "latido"

  float swPct = 0;
  if (swOn && swTot > 0) {
    float frac = fminf(1.0f, (float)(millis() - swT0) / (float)swDwell);
    swPct = fminf(100.0f, (swIdx + frac) / swTot * 100.0f);
  }

  char buf[720];
  snprintf(buf, sizeof(buf),
           "{\"c1\":%.3f,\"c2\":%.3f,\"c3\":%.3f,\"empuje\":%.2f,\"torque\":%.4f,"
           "\"rpm\":%.0f,\"v\":%.2f,\"i\":%.2f,\"pe\":%.1f,\"pm\":%.1f,\"ef\":%.1f,\"gw\":%.2f,"
           "\"thr\":%.1f,\"thrCmd\":%.1f,\"thr_max\":%.0f,\"armado\":%s,"
           "\"r1\":%s,\"r2\":%s,\"r3\":%s,\"ina\":%s,\"streaming\":%s,\"muestras\":%lu,"
           "\"sw\":%s,\"swThr\":%.0f,\"swN\":%d,\"swTot\":%d,\"swPct\":%.1f,\"aviso\":\"",
           kg[0], kg[1], kg[2], lecturaEmpuje, torqueNm,
           rpm, vBus, corriente, pElec, pMec, efic, gPorW,
           thrAct, thrCmd, THROTTLE_MAX_PCT, TF(armado),
           TF(listo[0]), TF(listo[1]), TF(listo[2]), TF(inaOk[inaActivo]), TF(streaming), muestrasGuardadas,
           TF(swOn), swCur, swIdx + 1, swTot, swPct);

  String json(buf);
  json += avisoPendiente;
  json += "\"}";
  avisoPendiente = "";
  enviarJson(json);
}

void handleEstado() {
  ultimoContactoWeb = millis();
  size_t libres = fsOk ? (LittleFS.totalBytes() - LittleFS.usedBytes()) : 0;
  char buf[560];
  snprintf(buf, sizeof(buf),
           "{\"ip\":\"%s\",\"ssid\":\"%s\",\"wifi_ok\":%s,\"fs_ok\":%s,\"ina0_ok\":%s,\"ina1_ok\":%s,"
           "\"f1\":%.2f,\"f2\":%.2f,\"f3\":%.2f,\"thr_max\":%.0f,\"brazo\":%.1f,\"ppr\":%d,\"ina\":%d,"
           "\"imax\":%.1f,\"vmin\":%.1f,\"inv\":%d,\"shunt0\":%.3f,\"shunt1\":%.3f,"
           "\"libres_kb\":%u,\"tel_bytes\":%u,\"bar_bytes\":%u}",
           WiFi.softAPIP().toString().c_str(), SSID, TF(WiFi.getMode() == WIFI_AP), TF(fsOk),
           TF(inaOk[0]), TF(inaOk[1]),
           factor[0], factor[1], factor[2], THROTTLE_MAX_PCT, brazoCm, pulsosRev, inaActivo,
           imaxA, vminV, invTorque, SHUNT_OHM[0], SHUNT_OHM[1],
           (unsigned)(libres / 1024), (unsigned)tamanoArchivo(FILE_PATH), (unsigned)tamanoArchivo(FILE_BAR));
  enviarJson(buf);
}

void handleCmd() {
  bool ok = false;
  String mensaje = "Comando desconocido.";

  if (server.hasArg("op")) {
    String op = server.arg("op");
    int celda = server.hasArg("celda") ? server.arg("celda").toInt() : 0;

    if (op == "arm") {
      if (thrAct > 0) { mensaje = "No se puede armar con el motor girando."; }
      else { armado = true; thrCmd = 0; ok = true; mensaje = "Motor ARMADO. Control habilitado."; }

    } else if (op == "disarm") {
      pararMotor();
      ok = true;
      mensaje = "Motor desarmado.";

    } else if (op == "thr") {
      if (!armado) { mensaje = "Arma el motor antes de mover el throttle."; }
      else if (swOn) { mensaje = "Hay un barrido en curso: el control manual esta bloqueado."; }
      else {
        float v = server.arg("val").toFloat();
        thrCmd = constrain(v, 0.0f, THROTTLE_MAX_PCT);
        ok = true;
        mensaje = "";
      }

    } else if (op == "estop") {
      pararMotor("PARO: motor detenido y desarmado.");
      avisoPendiente = "";   // el mensaje ya se muestra con la respuesta
      ok = true;
      mensaje = "PARO: motor a 0 y desarmado.";

    } else if (op == "start") {
      ok = iniciarGrabacion(mensaje);

    } else if (op == "stop") {
      if (streaming) { mensaje = detenerGrabacion(); ok = true; }
      else { mensaje = "No hay grabacion en curso."; }

    } else if (op == "tarar") {
      if (thrAct > 0) {
        mensaje = "Detén el motor antes de tarar.";
      } else {
        if (celda >= 1 && celda <= NCELDAS) {
          scale[celda - 1].tare();
          ultimoKg[celda - 1] = 0;
          rechazos[celda - 1] = 0;
        } else {
          for (int i = 0; i < NCELDAS; i++) { scale[i].tare(); ultimoKg[i] = 0; rechazos[i] = 0; }
        }
        ok = true;
        mensaje = celda ? ("Tara aplicada a C" + String(celda)) : "Tara aplicada a las 3 celdas.";
      }

    } else if (op == "borrar") {
      String f = server.arg("f");
      const char* ruta = (f == "bar") ? FILE_BAR : FILE_PATH;
      if (streaming && f != "bar") { mensaje = "Detén la grabacion antes de borrar."; }
      else if (!fsOk || !LittleFS.exists(ruta)) { mensaje = "El archivo no existe."; }
      else { ok = LittleFS.remove(ruta); mensaje = ok ? "Archivo borrado." : "No se pudo borrar el archivo."; }
    }
  }

  String json = "{\"ok\":" + String(ok ? "true" : "false") + ",\"mensaje\":\"" + mensaje + "\"}";
  enviarJson(json);
}

void handleBarrido() {
  String op = server.arg("op");
  bool ok = false;
  String mensaje = "Operacion no valida.";

  if (op == "stop") {
    if (swOn) {
      thrCmd = 0;
      abortarBarrido("Barrido detenido.");
      avisoPendiente = "";
      ok = true;
      mensaje = "Barrido detenido. Puntos conservados: " + String(nPts) + ".";
    } else {
      mensaje = "No hay barrido en curso.";
    }

  } else if (op == "start") {
    float a = server.arg("from").toFloat();
    float b = server.arg("to").toFloat();
    float s = server.arg("step").toFloat();
    float d = server.arg("dwell").toFloat();
    if (!armado) mensaje = "Arma el motor antes de iniciar el barrido.";
    else if (swOn) mensaje = "Ya hay un barrido en curso.";
    else if (!(s >= 1.0f) || a < 0 || b < a) mensaje = "Parametros invalidos: desde <= hasta y paso >= 1.";
    else if (b > THROTTLE_MAX_PCT) mensaje = "El maximo permitido es " + String(THROTTLE_MAX_PCT, 0) + " %.";
    else if (d < 4.0f || d > 60.0f) mensaje = "El tiempo por escalon debe estar entre 4 y 60 s.";
    else {
      int tot = (int)floorf((b - a) / s + 1e-4f) + 1;
      if (tot > MAX_PTS) {
        mensaje = "Demasiados escalones (maximo " + String(MAX_PTS) + ").";
      } else {
        swFrom = a; swTo = b; swStep = s; swDwell = (unsigned long)(d * 1000.0f);
        swTot = tot; swIdx = 0; swCur = a; nPts = 0; swN = 0;
        for (int k = 0; k < 9; k++) swAcc[k] = 0;
        swRec = server.arg("rec") == "1";
        if (swRec && !streaming) { String m; if (!iniciarGrabacion(m)) swRec = false; }
        swOn = true;
        swT0 = millis();
        tSw = 0;
        thrCmd = swCur;
        ok = true;
        mensaje = "Barrido iniciado: " + String(tot) + " escalones.";
      }
    }
  }

  String json = "{\"ok\":" + String(ok ? "true" : "false") + ",\"mensaje\":\"" + mensaje + "\"}";
  enviarJson(json);
}

void handleResultados() {
  String json = "{\"on\":" + String(swOn ? "true" : "false") + ",\"n\":" + String(nPts) + ",\"pts\":[";
  char buf[170];
  for (int i = 0; i < nPts; i++) {
    snprintf(buf, sizeof(buf), "%s[%.0f,%.0f,%.3f,%.3f,%.1f,%.3f,%.4f,%.1f,%.1f,%.2f]",
             i ? "," : "", pts[i][0], pts[i][1], pts[i][2], pts[i][3], pts[i][4],
             pts[i][5], pts[i][6], pts[i][7], pts[i][8], pts[i][9]);
    json += buf;
  }
  json += "]}";
  enviarJson(json);
}

void handleConfig() {
  String mensaje = "Configuracion guardada.";
  bool ok = true;
  if (server.hasArg("brazo")) {
    float b = server.arg("brazo").toFloat();
    if (b > 0.1f && b < 200.0f) { brazoCm = b; prefs.putFloat("brazo", b); }
    else { mensaje = "Brazo fuera de rango (0.1 a 200 cm)."; ok = false; }
  }
  if (server.hasArg("ppr")) {
    int p = server.arg("ppr").toInt();
    if (p >= 1 && p <= 64) { pulsosRev = p; prefs.putInt("ppr", p); }
    else { mensaje = "Pulsos por vuelta fuera de rango (1 a 64)."; ok = false; }
  }
  if (server.hasArg("ina")) {
    int n = server.arg("ina").toInt();
    if (n == 0 || n == 1) { inaActivo = n; prefs.putInt("ina", n); }
    else { mensaje = "INA226 debe ser 0 o 1."; ok = false; }
  }
  if (server.hasArg("imax")) {
    float v = server.arg("imax").toFloat();
    if (v >= 0 && v <= 200) { imaxA = v; prefs.putFloat("imax", v); }
    else { mensaje = "Corriente maxima fuera de rango (0 a 200 A)."; ok = false; }
  }
  if (server.hasArg("vmin")) {
    float v = server.arg("vmin").toFloat();
    if (v >= 0 && v <= 40) { vminV = v; prefs.putFloat("vmin", v); }
    else { mensaje = "Voltaje minimo fuera de rango (0 a 40 V)."; ok = false; }
  }
  if (server.hasArg("inv")) {
    invTorque = server.arg("inv").toInt() ? 1 : 0;
    prefs.putInt("inv", invTorque);
  }
  enviarJson("{\"ok\":" + String(ok ? "true" : "false") + ",\"mensaje\":\"" + mensaje + "\"}");
}

void handleDescargarCSV() {
  bool bar = server.arg("f") == "bar";
  const char* ruta = bar ? FILE_BAR : FILE_PATH;
  if (!bar && streaming) {
    server.send(400, "text/plain", "No se puede descargar mientras se esta grabando. Detén la grabacion primero.");
    return;
  }
  if (!fsOk || !LittleFS.exists(ruta)) {
    server.send(404, "text/plain", "No hay ningun archivo grabado todavia.");
    return;
  }
  File f = LittleFS.open(ruta, "r");
  if (!f) {
    server.send(500, "text/plain", "No se pudo abrir el archivo.");
    return;
  }
  server.sendHeader("Content-Disposition", bar ? "attachment; filename=barrido_banco.csv" : "attachment; filename=telemetria_banco.csv");
  server.streamFile(f, "text/csv");
  f.close();
}

void handleCalibrar() {
  if (!server.hasArg("celda") || !server.hasArg("peso")) {
    enviarJson("{\"ok\":false,\"mensaje\":\"Faltan parametros celda o peso.\"}");
    return;
  }
  int celda = server.arg("celda").toInt();
  float peso = server.arg("peso").toFloat();

  if (celda < 1 || celda > NCELDAS || peso <= 0) {
    enviarJson("{\"ok\":false,\"mensaje\":\"Parametros invalidos: celda debe ser 1, 2 o 3, y el peso mayor a 0.\"}");
    return;
  }
  if (thrAct > 0) {
    enviarJson("{\"ok\":false,\"mensaje\":\"Detén el motor antes de calibrar.\"}");
    return;
  }

  int idx = celda - 1;
  HX711* s = &scale[idx];

  unsigned long esperaInicio = millis();
  while (!s->is_ready() && (millis() - esperaInicio) < 1000) delay(10);
  if (!s->is_ready()) {
    enviarJson("{\"ok\":false,\"mensaje\":\"Celda " + String(celda) + " no responde. Revisa el cableado.\"}");
    return;
  }

  s->set_scale(1.0);
  delay(50);
  double raw = s->get_units(10);
  float nuevoFactor = raw / peso;
  if (nuevoFactor == 0) {
    s->set_scale(factor[idx]);
    enviarJson("{\"ok\":false,\"mensaje\":\"Lectura 0: revisa que la masa este puesta y que hayas tarado antes.\"}");
    return;
  }
  s->set_scale(nuevoFactor);
  factor[idx] = nuevoFactor;
  prefs.putFloat(NVS_KEY[idx], nuevoFactor);
  ultimoKg[idx] = 0;
  rechazos[idx] = 0;

  enviarJson("{\"ok\":true,\"factor\":" + String(nuevoFactor, 3) +
             ",\"mensaje\":\"Celda " + String(celda) + " calibrada. Nuevo factor: " + String(nuevoFactor, 2) + "\"}");
}

// ---------------------------------------------------------------
// Access Point con reintentos
// ---------------------------------------------------------------
bool iniciarAP() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(200);
  WiFi.mode(WIFI_AP);
  delay(100);

  esp_wifi_set_max_tx_power(44);   // ~11 dBm, reduce picos de corriente
  WiFi.setSleep(false);

  bool ok = false;
  for (int intento = 1; intento <= 5 && !ok; intento++) {
    ok = WiFi.softAP(SSID, PASSWORD, 6, false, 4);
    Serial.printf("Intento %d de iniciar AP: %s\n", intento, ok ? "OK" : "FALLO");
    if (!ok) delay(500);
  }

  if (ok) {
    Serial.print("AP iniciado. IP: ");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("ERROR: no se pudo iniciar el AP tras varios intentos.");
  }
  return ok;
}

// ---------------------------------------------------------------
// Setup / Loop
// ---------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(300);

  // ESC primero: señal mínima desde el inicio para que el ESC arme
  ledcAttach(PIN_ESC, 50, 16);
  escPct(0);

  fsOk = LittleFS.begin(true);
  if (!fsOk) Serial.println("ERROR montando LittleFS. La grabacion en flash no funcionara.");

  prefs.begin("calib", false);   // mismo espacio que el código anterior: conserva tus calibraciones
  for (int i = 0; i < NCELDAS; i++) factor[i] = prefs.getFloat(NVS_KEY[i], factor[i]);
  brazoCm   = prefs.getFloat("brazo", brazoCm);
  pulsosRev = prefs.getInt("ppr", pulsosRev);
  inaActivo = prefs.getInt("ina", inaActivo);
  imaxA     = prefs.getFloat("imax", imaxA);
  vminV     = prefs.getFloat("vmin", vminV);
  invTorque = prefs.getInt("inv", invTorque);
  if (inaActivo < 0 || inaActivo > 1) inaActivo = 0;
  if (pulsosRev < 1) pulsosRev = 1;

  for (int i = 0; i < NCELDAS; i++) {
    scale[i].begin(PIN_DOUT[i], PIN_SCK[i]);
    scale[i].set_scale(factor[i]);
  }
  for (int i = 0; i < NCELDAS; i++) scale[i].tare();

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  inaInit();

  pinMode(PIN_RPM, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_RPM), isrRpm, FALLING);

  if (!iniciarAP()) Serial.println("Continuando sin WiFi por ahora; se reintentara en segundo plano.");

  server.on("/", handleRoot);
  server.on("/monitor", handleMonitor);
  server.on("/estado", handleEstado);
  server.on("/cmd", handleCmd);
  server.on("/barrido", handleBarrido);
  server.on("/resultados", handleResultados);
  server.on("/calibrar", handleCalibrar);
  server.on("/config", handleConfig);
  server.on("/descargar", handleDescargarCSV);
  server.begin();

  tIna = tRpm = tRampa = millis();
  Serial.println("Servidor Web, celdas, INA226 y ESC listos.");
}

void loop() {
  server.handleClient();
  actualizarLecturas();

  unsigned long ahora = millis();

  // Voltaje y corriente cada 25 ms
  if (ahora - tIna >= 25) {
    tIna = ahora;
    leerIna();
  }

  // RPM cada 250 ms
  if (ahora - tRpm >= 250) {
    uint32_t p = pulsos;
    uint32_t dp = p - pulsosPrev;
    pulsosPrev = p;
    rpm = (dp / (float)pulsosRev) * 60000.0f / (float)(ahora - tRpm);
    tRpm = ahora;
  }

  actualizarDerivados();
  servicioBarrido(ahora);

  // Rampa de throttle cada 100 ms (baja de inmediato, sube con rampa)
  if (ahora - tRampa >= 100) {
    tRampa = ahora;
    if (!armado) { thrCmd = 0; thrAct = 0; }
    else if (thrCmd > thrAct) thrAct = fminf(thrCmd, thrAct + RAMPA_PCT_POR_TICK);
    else thrAct = thrCmd;
    escPct(thrAct);
  }

  // Límite de corriente (sobrecorriente sostenida 300 ms)
  if (armado && thrAct > 0 && imaxA > 0 && inaOk[inaActivo] && corriente > imaxA) {
    if (tSobrecorriente == 0) tSobrecorriente = ahora;
    if (ahora - tSobrecorriente > 300) {
      pararMotor("SOBRECORRIENTE: " + String(corriente, 1) + " A supera el limite de " + String(imaxA, 1) + " A. Motor detenido.");
      tSobrecorriente = 0;
    }
  } else {
    tSobrecorriente = 0;
  }

  // Límite de voltaje mínimo bajo carga (500 ms)
  if (armado && thrAct > 5 && vminV > 0 && inaOk[inaActivo] && vBus < vminV) {
    if (tSubvoltaje == 0) tSubvoltaje = ahora;
    if (ahora - tSubvoltaje > 500) {
      pararMotor("VOLTAJE BAJO: " + String(vBus, 1) + " V bajo el minimo de " + String(vminV, 1) + " V. Motor detenido.");
      tSubvoltaje = 0;
    }
  } else {
    tSubvoltaje = 0;
  }

  // Failsafe: si la página deja de consultar, se detiene y desarma el motor
  if (armado && (ahora - ultimoContactoWeb) > TIMEOUT_WEB_MS) {
    pararMotor("FAILSAFE: se perdio el contacto con la pagina, motor detenido y desarmado.");
    Serial.println("FAILSAFE: sin contacto web, motor a 0.");
  }

  if (streaming && (ahora - lastSample >= (unsigned long)SAMPLE_INTERVAL)) {
    lastSample = ahora;
    registrarMuestra();
  }

  if (ahora - ultimoCheckWifi > INTERVALO_CHECK_WIFI) {
    ultimoCheckWifi = ahora;
    if (WiFi.getMode() != WIFI_AP) {
      Serial.println("WiFi AP no activo. Reintentando...");
      wifiReconexionesDurante++;
      iniciarAP();
    }
  }
}
