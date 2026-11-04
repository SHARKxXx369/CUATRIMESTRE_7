/*
  BANCO DE PRUEBAS PARA MOTORES BRUSHLESS - ESP32 (DevKit 30 pines)
  Basado en el código anterior (AP WiFi + página web + grabación CSV en flash).

  Celdas:  C1 = empuje | C2 y C3 = torque (diferencial)
  Mide:    empuje, torque, RPM, voltaje, corriente, potencias y eficiencia.
  Control: throttle del ESC desde la página, con paro y failsafe.

  Requisitos (Arduino IDE):
    - Core "esp32 by Espressif" 3.x, placa "ESP32 Dev Module"
    - Librería "HX711" de Bogdan Necula (bogde)
    - Partition Scheme con espacio para LittleFS/SPIFFS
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
const char* PASSWORD = "CAMBIA_ESTA_CLAVE";

WebServer server(80);
Preferences prefs;

// ====================== PINES (ESP32 DevKit 30 pines) ======================
// Evitados a propósito: 0, 2, 12, 15 (arranque), 1 y 3 (USB serie), 6 a 11 (flash).
const int NCELDAS = 3;
const int PIN_DOUT[NCELDAS] = {16, 18, 23};   // C1 empuje, C2 torque A, C3 torque B
// Un SCK propio por celda evita interferencias entre HX711.
const int PIN_SCK[NCELDAS]  = {17, 19, 25};
const int PIN_SDA = 21;
const int PIN_SCL = 22;
const int PIN_ESC = 13;    // señal PWM al ESC
const int PIN_RPM = 27;    // salida del sensor de RPM (Hall o MH)

// ====================== CONFIGURACIÓN ======================
// INA226: dirección y shunt de cada módulo
const uint8_t INA_ADDR[2]  = {0x40, 0x41};
const float   SHUNT_OHM[2] = {0.002f, 0.010f};

// ESC y seguridad
const int   ESC_MIN_US = 1000;
const int   ESC_MAX_US = 2000;
const float THROTTLE_MAX_PCT = 50.0f;           // límite de seguridad, súbelo con cuidado
const float RAMPA_PCT_POR_TICK = 2.0f;          // por cada 100 ms (20 %/s)
const unsigned long TIMEOUT_WEB_MS = 3000;      // sin contacto con la página => throttle 0

const float G = 9.80665f;

// Parámetros ajustables desde la página (se guardan en memoria)
float brazoCm = 5.0f;    // distancia del eje del motor a cada celda de torque
int   pulsosRev = 1;     // pulsos por vuelta del sensor de RPM
int   inaActivo = 0;     // 0 o 1: cuál INA226 está en serie con el ESC

// ====================== CELDAS ======================
HX711 scale[NCELDAS];
float factor[NCELDAS] = {-22822.33f, -22378.17f, -22674.34f};  // por defecto si no hay nada en NVS
const char* NVS_KEY[NCELDAS] = {"f1", "f2", "f3"};

float kg[NCELDAS] = {0, 0, 0};
bool  listo[NCELDAS] = {false, false, false};

// Filtro anti-picos (acepta el salto si se repite 3 veces seguidas)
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

// Detección de cortes de señal por celda durante un ensayo
const unsigned long UMBRAL_CORTE_MS = 500;
unsigned long ultimaFresca[NCELDAS] = {0, 0, 0};
bool gap[NCELDAS] = {false, false, false};
unsigned int cortes[NCELDAS] = {0, 0, 0};

// ====================== ELÉCTRICO / RPM / MOTOR ======================
bool  inaOk[2] = {false, false};
float vBus = 0, corriente = 0;
float rpm = 0;
float thrCmd = 0, thrAct = 0;

volatile uint32_t pulsos = 0;
volatile uint32_t ultimoPulsoUs = 0;
uint32_t pulsosPrev = 0;

// Derivadas
float lecturaEmpuje = 0;   // N
float torqueNm = 0;
float pElec = 0, pMec = 0, efic = 0, gPorW = 0;

unsigned long tIna = 0, tRpm = 0, tRampa = 0;
unsigned long ultimoContactoWeb = 0;

// ====================== GRABACIÓN ======================
bool streaming = false;
unsigned long startTime = 0;
unsigned long lastSample = 0;
const int SAMPLE_INTERVAL = 50;   // ms entre líneas del CSV (el HX711 a 10 SPS solo da dato nuevo cada 100 ms)

File dataFile;
const char* FILE_PATH = "/telemetria.csv";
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

// ---------------------------------------------------------------
// Interfaz HTML
// ---------------------------------------------------------------
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Banco de Pruebas de Motores</title>
    <style>
        body { font-family: Arial, sans-serif; background-color: #121212; color: #ffffff; text-align: center; margin: 0; padding: 20px; }
        .card { background-color: #1e1e1e; border-radius: 12px; padding: 20px; max-width: 600px; margin: 0 auto 16px auto; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
        h1 { color: #00bcd4; margin-bottom: 5px; }
        h2 { color: #00bcd4; font-size: 1.1em; margin: 0 0 10px 0; text-align: left; }
        .estado-bar { font-size: 0.85em; color: #aaa; margin: 10px 0; }
        .estado-bar b { color: #fff; }
        .tiles { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 10px; margin: 15px 0; }
        .tile { background: #2c2c2c; padding: 10px 6px; border-radius: 8px; }
        .tile .lbl { font-size: 0.75em; color: #aaa; }
        .tile .val { font-size: 1.5em; font-weight: bold; color: #4caf50; margin-top: 4px; }
        .grid3 { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 10px; margin: 15px 0; }
        .cell-card { background: #2c2c2c; padding: 12px 8px; border-radius: 8px; text-align: center; }
        .cell-title { font-weight: bold; color: #00bcd4; display: flex; align-items: center; justify-content: center; gap: 6px; font-size: 0.9em; }
        .dot { width: 10px; height: 10px; border-radius: 50%; display: inline-block; background: #f44336; }
        .dot.ok { background: #4caf50; }
        .cell-val { font-size: 1.4em; margin: 6px 0; }
        .btn { background-color: #00bcd4; color: black; border: none; padding: 12px 20px; font-size: 15px; font-weight: bold; border-radius: 6px; cursor: pointer; margin: 5px; }
        .btn-small { padding: 7px 10px; font-size: 12px; margin: 3px 2px; }
        .btn-danger { background-color: #f44336; color: white; }
        .btn-success { background-color: #4caf50; color: white; }
        .btn-warn { background-color: #ff9800; color: white; }
        .btn-stop { background-color: #d50000; color: white; font-size: 20px; padding: 16px 30px; }
        .btn:hover { opacity: 0.9; }
        input[type=number] { width: 70px; padding: 6px; border-radius: 6px; border: none; margin-bottom: 6px; text-align: center; }
        input[type=range] { width: 80%; }
        .log { font-size: 0.8em; color: #aaa; text-align: left; max-height: 160px; overflow-y: auto; background: #181818; border-radius: 8px; padding: 8px; margin-top: 10px; }
        .log div { margin-bottom: 3px; }
        .separator { border: none; border-top: 1px solid #333; margin: 12px 0; }
        .aviso { color: #ff9800; font-size: 0.85em; }
        .cfg { text-align: left; font-size: 0.9em; }
        .cfg label { display: inline-block; width: 60%; }
    </style>
</head>
<body>
    <div class="card">
        <h1>BANCO DE PRUEBAS</h1>
        <p>Caracterización de motores brushless</p>

        <div class="tiles">
            <div class="tile"><div class="lbl">EMPUJE</div><div class="val" id="empuje">0.00 N</div></div>
            <div class="tile"><div class="lbl">TORQUE</div><div class="val" id="torque">0.000 N·m</div></div>
            <div class="tile"><div class="lbl">RPM</div><div class="val" id="rpm">0</div></div>
            <div class="tile"><div class="lbl">VOLTAJE</div><div class="val" id="v">0.00 V</div></div>
            <div class="tile"><div class="lbl">CORRIENTE</div><div class="val" id="i">0.00 A</div></div>
            <div class="tile"><div class="lbl">POT. ELÉCTRICA</div><div class="val" id="pe">0.0 W</div></div>
            <div class="tile"><div class="lbl">POT. MECÁNICA</div><div class="val" id="pm">0.0 W</div></div>
            <div class="tile"><div class="lbl">EFICIENCIA</div><div class="val" id="ef">0.0 %</div></div>
            <div class="tile"><div class="lbl">EMPUJE / POTENCIA</div><div class="val" id="gw">0.0 g/W</div></div>
        </div>

        <div class="estado-bar">Estado: <b id="estadoGrabacion">Detenido</b> &nbsp;|&nbsp; Muestras guardadas: <b id="muestras">0</b> &nbsp;|&nbsp; INA226: <b id="inaEstado">-</b></div>
        <div class="aviso">Mantén esta pestaña visible: si se pierde el contacto con la página, el motor se detiene solo.</div>

        <div>
            <button class="btn" onclick="enviarCmd('tarar')">Tarar Todo</button>
            <button class="btn btn-success" onclick="enviarCmd('start')">Iniciar Ensayo</button>
            <button class="btn btn-danger" onclick="enviarCmd('stop')">Detener Ensayo</button>
            <br>
            <button class="btn btn-warn" onclick="window.location.href='/descargar'">Descargar Memoria (CSV)</button>
        </div>
    </div>

    <div class="card">
        <h2>Motor (ESC)</h2>
        <div style="font-size:1.6em; margin:8px 0;">Throttle: <b id="thrLbl">0</b> %  <span style="font-size:0.5em;color:#aaa;">(real: <span id="thrReal">0</span> %)</span></div>
        <input type="range" id="thr" min="0" max="50" step="1" value="0" oninput="thrMover(this.value)">
        <br>
        <button class="btn" onclick="thrPaso(-1)">&minus; 1 %</button>
        <button class="btn" onclick="thrPaso(1)">+ 1 %</button>
        <button class="btn btn-stop" onclick="paro()">PARO</button>
        <div class="estado-bar">Control en vivo: el throttle se envía mientras mueves la barra (también con las flechas del teclado).</div>
    </div>

    <div class="card">
        <h2>Celdas de Carga</h2>
        <div class="grid3">
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot1"></span>C1 Empuje</div>
                <div class="cell-val" id="c1">0.000</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',1)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso1" placeholder="kg"><br>
                <button class="btn btn-small btn-warn" onclick="calibrar(1)">Calibrar</button>
            </div>
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot2"></span>C2 Torque A</div>
                <div class="cell-val" id="c2">0.000</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',2)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso2" placeholder="kg"><br>
                <button class="btn btn-small btn-warn" onclick="calibrar(2)">Calibrar</button>
            </div>
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot3"></span>C3 Torque B</div>
                <div class="cell-val" id="c3">0.000</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',3)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso3" placeholder="kg"><br>
                <button class="btn btn-small btn-warn" onclick="calibrar(3)">Calibrar</button>
            </div>
        </div>
    </div>

    <div class="card">
        <h2>Configuración</h2>
        <div class="cfg">
            <label>Brazo de torque (cm, eje a celda)</label><input type="number" step="0.1" id="cfgBrazo"><br>
            <label>Pulsos por vuelta (RPM)</label><input type="number" step="1" id="cfgPpr"><br>
            <label>INA226 activo (0 = 2 mΩ, 1 = 10 mΩ)</label><input type="number" step="1" min="0" max="1" id="cfgIna"><br>
        </div>
        <button class="btn btn-warn" onclick="guardarCfg()">Guardar</button>
        <div class="log" id="log"></div>
    </div>

    <script>
        function log(msg) {
            const el = document.getElementById('log');
            const line = document.createElement('div');
            const hora = new Date().toLocaleTimeString();
            line.textContent = `[${hora}] ${msg}`;
            el.prepend(line);
        }

        function cargarEstadoInicial() {
            fetch('/estado')
                .then(r => r.json())
                .then(data => {
                    log(data.wifi_ok ? ('WiFi listo. IP: ' + data.ip) : 'Advertencia: WiFi no inició correctamente.');
                    log(data.fs_ok ? 'Memoria flash lista para grabar.' : 'ERROR: memoria flash no disponible, no se podrá grabar.');
                    log('INA226 0x40: ' + (data.ina0_ok ? 'OK' : 'no responde') + ' | 0x41: ' + (data.ina1_ok ? 'OK' : 'no responde'));
                    log('Factores -> C1: ' + data.f1.toFixed(2) + ', C2: ' + data.f2.toFixed(2) + ', C3: ' + data.f3.toFixed(2));
                    document.getElementById('thr').max = data.thr_max;
                    document.getElementById('cfgBrazo').value = data.brazo;
                    document.getElementById('cfgPpr').value = data.ppr;
                    document.getElementById('cfgIna').value = data.ina;
                })
                .catch(() => log('No se pudo obtener el estado inicial de la placa.'));
        }

        function enviarCmd(opcion, celda) {
            let url = '/cmd?op=' + opcion;
            if (celda) url += '&celda=' + celda;
            fetch(url)
                .then(r => r.json())
                .then(data => log(data.mensaje))
                .catch(err => log('Error de comando: ' + err));
        }

        // Throttle en vivo: se envía el valor de la barra cada ~100 ms mientras se mueve
        // (solo el más reciente, sin acumular peticiones) y de nuevo al soltarla.
        let thrPendiente = null, thrEnviando = false, thrUltimo = 0;
        function thrMover(v) {
            document.getElementById('thrLbl').innerText = v;
            thrPendiente = parseInt(v);
            thrEnviar();
        }
        function thrPaso(d) {
            const el = document.getElementById('thr');
            const v = Math.max(0, Math.min(parseInt(el.max), parseInt(el.value) + d));
            el.value = v;
            thrMover(v);
        }
        function thrEnviar() {
            if (thrEnviando || thrPendiente === null) return;
            const espera = 100 - (Date.now() - thrUltimo);
            if (espera > 0) { setTimeout(thrEnviar, espera); return; }
            const v = thrPendiente;
            thrPendiente = null;
            thrEnviando = true;
            thrUltimo = Date.now();
            fetch('/cmd?op=thr&val=' + v)
                .then(r => r.json())
                .catch(() => log('Sin respuesta al enviar throttle (si persiste, el motor se detiene solo).'))
                .finally(() => { thrEnviando = false; thrEnviar(); });
        }

        function paro() {
            thrPendiente = null;
            document.getElementById('thr').value = 0;
            document.getElementById('thrLbl').innerText = 0;
            enviarCmd('estop');
        }

        function calibrar(celda) {
            const peso = parseFloat(document.getElementById('peso' + celda).value);
            if (!peso || peso <= 0) { log('Ingresa un peso válido en kg para C' + celda); return; }
            log('Calibrando C' + celda + ' con ' + peso + ' kg...');
            fetch('/calibrar?celda=' + celda + '&peso=' + peso)
                .then(r => r.json())
                .then(data => log(data.mensaje))
                .catch(err => log('Error de calibración: ' + err));
        }

        function guardarCfg() {
            const b = document.getElementById('cfgBrazo').value;
            const p = document.getElementById('cfgPpr').value;
            const n = document.getElementById('cfgIna').value;
            fetch('/config?brazo=' + b + '&ppr=' + p + '&ina=' + n)
                .then(r => r.json())
                .then(data => log(data.mensaje))
                .catch(err => log('Error al guardar configuración: ' + err));
        }

        let consultando = false;
        setInterval(() => {
            if (consultando) return;
            consultando = true;
            fetch('/monitor')
                .then(response => response.json())
                .then(data => {
                    document.getElementById('c1').innerText = data.c1.toFixed(3);
                    document.getElementById('c2').innerText = data.c2.toFixed(3);
                    document.getElementById('c3').innerText = data.c3.toFixed(3);
                    document.getElementById('empuje').innerText = data.empuje.toFixed(2) + " N";
                    document.getElementById('torque').innerText = data.torque.toFixed(3) + " N·m";
                    document.getElementById('rpm').innerText = data.rpm.toFixed(0);
                    document.getElementById('v').innerText = data.v.toFixed(2) + " V";
                    document.getElementById('i').innerText = data.i.toFixed(2) + " A";
                    document.getElementById('pe').innerText = data.pe.toFixed(1) + " W";
                    document.getElementById('pm').innerText = data.pm.toFixed(1) + " W";
                    document.getElementById('ef').innerText = data.ef.toFixed(1) + " %";
                    document.getElementById('gw').innerText = data.gw.toFixed(1) + " g/W";
                    document.getElementById('thrReal').innerText = data.thr.toFixed(0);
                    document.getElementById('dot1').className = 'dot' + (data.r1 ? ' ok' : '');
                    document.getElementById('dot2').className = 'dot' + (data.r2 ? ' ok' : '');
                    document.getElementById('dot3').className = 'dot' + (data.r3 ? ' ok' : '');
                    document.getElementById('inaEstado').innerText = data.ina ? 'OK' : 'sin respuesta';
                    document.getElementById('estadoGrabacion').innerText = data.streaming ? 'Grabando' : 'Detenido';
                    document.getElementById('muestras').innerText = data.muestras;
                    if (data.aviso) log(data.aviso);
                })
                .catch(() => {})
                .finally(() => { consultando = false; });
        }, 200);

        window.addEventListener('load', cargarEstadoInicial);
    </script>
</body>
</html>
)rawliteral";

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

void pararMotor() {
  thrCmd = 0;
  thrAct = 0;
  escPct(0);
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
  if (ok1) vBus = raw * 0.00125f;                                      // 1.25 mV/LSB
  bool ok2 = inaRead(a, 0x01, raw);
  if (ok2) corriente = (raw * 0.0000025f) / SHUNT_OHM[inaActivo];     // 2.5 µV/LSB
  inaOk[inaActivo] = ok1 && ok2;
}

// ---------------------------------------------------------------
// Muestreo autónomo: corre en cada vuelta de loop()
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
  lecturaEmpuje = kg[0] * G;                                  // N
  torqueNm = ((kg[1] - kg[2]) * G) * (brazoCm / 100.0f);      // N·m  (si sale negativo, intercambia C2 y C3)
  float omega = rpm * 2.0f * PI / 60.0f;
  pElec = vBus * corriente;
  pMec = fabsf(torqueNm * omega);
  efic = (pElec > 1.0f) ? (pMec / pElec * 100.0f) : 0.0f;
  gPorW = (pElec > 1.0f) ? (kg[0] * 1000.0f / pElec) : 0.0f;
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
    Serial.printf("Fallo de escritura #%d (esperados %d, escritos %u). Libres en flash: %u bytes. Heap libre: %u\n",
                  erroresEscrituraConsecutivos, len, (unsigned)escritos, (unsigned)libres, ESP.getFreeHeap());

    if (erroresEscrituraConsecutivos >= 3 && libres < 4096) {
      streaming = false;
      dataFile.flush();
      dataFile.close();
      avisoPendiente = "ERROR: la grabacion se detuvo automaticamente, la memoria flash esta casi llena. Descarga lo grabado antes de iniciar un nuevo ensayo.";
    } else if (erroresEscrituraConsecutivos >= 15) {
      streaming = false;
      dataFile.flush();
      dataFile.close();
      avisoPendiente = "ERROR: fallos repetidos al escribir en flash, sin ser por falta de espacio. Revisa el monitor serie.";
    }
  }

  muestrasDesdeFlush++;
  if (muestrasDesdeFlush >= FLUSH_CADA_N_MUESTRAS) {
    dataFile.flush();
    muestrasDesdeFlush = 0;
  }
}

// ---------------------------------------------------------------
// Controladores del servidor web
// ---------------------------------------------------------------
#define TF(b) ((b) ? "true" : "false")

void handleRoot() {
  server.send(200, "text/html", INDEX_HTML);
}

void handleMonitor() {
  ultimoContactoWeb = millis();   // la página consulta cada 200 ms: sirve de "latido"

  char buf[480];
  snprintf(buf, sizeof(buf),
           "{\"c1\":%.3f,\"c2\":%.3f,\"c3\":%.3f,\"empuje\":%.2f,\"torque\":%.4f,"
           "\"rpm\":%.0f,\"v\":%.2f,\"i\":%.2f,\"pe\":%.1f,\"pm\":%.1f,\"ef\":%.1f,\"gw\":%.1f,\"thr\":%.0f,"
           "\"r1\":%s,\"r2\":%s,\"r3\":%s,\"ina\":%s,\"streaming\":%s,\"muestras\":%lu,\"aviso\":\"",
           kg[0], kg[1], kg[2], lecturaEmpuje, torqueNm,
           rpm, vBus, corriente, pElec, pMec, efic, gPorW, thrAct,
           TF(listo[0]), TF(listo[1]), TF(listo[2]), TF(inaOk[inaActivo]), TF(streaming), muestrasGuardadas);

  String json(buf);
  json += avisoPendiente;
  json += "\"}";
  avisoPendiente = "";
  server.send(200, "application/json", json);
}

void handleEstado() {
  ultimoContactoWeb = millis();
  char buf[360];
  snprintf(buf, sizeof(buf),
           "{\"ip\":\"%s\",\"wifi_ok\":%s,\"fs_ok\":%s,\"ina0_ok\":%s,\"ina1_ok\":%s,"
           "\"f1\":%.2f,\"f2\":%.2f,\"f3\":%.2f,\"thr_max\":%.0f,\"brazo\":%.1f,\"ppr\":%d,\"ina\":%d}",
           WiFi.softAPIP().toString().c_str(), TF(WiFi.getMode() == WIFI_AP), TF(fsOk),
           TF(inaOk[0]), TF(inaOk[1]),
           factor[0], factor[1], factor[2], THROTTLE_MAX_PCT, brazoCm, pulsosRev, inaActivo);
  server.send(200, "application/json", buf);
}

void handleCmd() {
  bool ok = false;
  String mensaje = "Comando desconocido.";

  if (server.hasArg("op")) {
    String op = server.arg("op");
    int celda = server.hasArg("celda") ? server.arg("celda").toInt() : 0;

    if (op == "start") {
      if (!fsOk) {
        mensaje = "ERROR: la memoria flash no esta disponible, no se puede grabar.";
      } else {
        if (dataFile) dataFile.close();
        dataFile = LittleFS.open(FILE_PATH, "w");
        if (dataFile) {
          dataFile.println("Tiempo_ms,Throttle_pct,RPM,V,I_A,P_elec_W,C1_kg,C2_kg,C3_kg,Empuje_N,Torque_Nm,P_mec_W,Eficiencia_pct,Empuje_g_por_W");
          dataFile.flush();
          startTime = millis();
          lastSample = millis();
          muestrasGuardadas = 0;
          wifiReconexionesDurante = 0;
          for (int i = 0; i < NCELDAS; i++) {
            cortes[i] = 0;
            gap[i] = false;
            ultimaFresca[i] = millis();
          }
          streaming = true;
          ok = true;
          mensaje = "Grabacion iniciada correctamente en " + String(FILE_PATH);

          size_t libres = LittleFS.totalBytes() - LittleFS.usedBytes();
          if (libres < ESPACIO_MINIMO_BYTES) {
            mensaje += " Advertencia: quedan solo " + String(libres / 1024) + " KB libres en flash.";
          }
        } else {
          mensaje = "ERROR: no se pudo crear el archivo en flash. Revisa Tools > Partition Scheme en Arduino IDE.";
        }
      }

    } else if (op == "stop") {
      streaming = false;
      pararMotor();
      unsigned long duracionMs = millis() - startTime;
      if (dataFile) { dataFile.flush(); dataFile.close(); }
      ok = true;
      mensaje = "Ensayo detenido y motor a 0. " + String(muestrasGuardadas) + " muestras guardadas (" + String(duracionMs / 1000.0, 1) + " s).";
      if (wifiReconexionesDurante > 0) {
        mensaje += " Se detectaron " + String(wifiReconexionesDurante) + " reconexion(es) de WiFi durante el ensayo.";
      }
      bool sinCortes = true;
      for (int i = 0; i < NCELDAS; i++) {
        if (cortes[i] > 0) {
          mensaje += " Aviso: C" + String(i + 1) + " tuvo " + String(cortes[i]) + " corte(s) de senal.";
          sinCortes = false;
        }
      }
      if (wifiReconexionesDurante == 0 && sinCortes) {
        mensaje += " Ensayo leido de forma exitosa, sin cortes detectados.";
      }

    } else if (op == "tarar") {
      if (thrAct > 0) {
        mensaje = "Detén el motor antes de tarar.";
      } else {
        if (celda >= 1 && celda <= NCELDAS) {
          scale[celda - 1].tare();
          ultimoKg[celda - 1] = 0;
          rechazos[celda - 1] = 0;
        } else {
          for (int i = 0; i < NCELDAS; i++) {
            scale[i].tare();
            ultimoKg[i] = 0;
            rechazos[i] = 0;
          }
        }
        ok = true;
        mensaje = celda ? ("Tara aplicada a C" + String(celda)) : "Tara aplicada a las 3 celdas.";
      }

    } else if (op == "thr") {
      float v = server.arg("val").toFloat();
      thrCmd = constrain(v, 0.0f, THROTTLE_MAX_PCT);
      ok = true;
      mensaje = "Throttle objetivo: " + String(thrCmd, 0) + " % (sube con rampa)";

    } else if (op == "estop") {
      pararMotor();
      ok = true;
      mensaje = "PARO: motor a 0.";
    }
  }

  String json = "{\"ok\":" + String(ok ? "true" : "false") + ",\"mensaje\":\"" + mensaje + "\"}";
  server.send(200, "application/json", json);
}

void handleConfig() {
  String mensaje = "Configuracion guardada.";
  if (server.hasArg("brazo")) {
    float b = server.arg("brazo").toFloat();
    if (b > 0.1f && b < 200.0f) { brazoCm = b; prefs.putFloat("brazo", b); }
    else mensaje = "Brazo fuera de rango (0.1 a 200 cm).";
  }
  if (server.hasArg("ppr")) {
    int p = server.arg("ppr").toInt();
    if (p >= 1 && p <= 64) { pulsosRev = p; prefs.putInt("ppr", p); }
    else mensaje = "Pulsos por vuelta fuera de rango (1 a 64).";
  }
  if (server.hasArg("ina")) {
    int n = server.arg("ina").toInt();
    if (n == 0 || n == 1) { inaActivo = n; prefs.putInt("ina", n); }
    else mensaje = "INA226 debe ser 0 o 1.";
  }
  String json = "{\"ok\":true,\"mensaje\":\"" + mensaje + "\"}";
  server.send(200, "application/json", json);
}

void handleDescargarCSV() {
  if (streaming) {
    server.send(400, "text/plain", "No se puede descargar mientras se esta grabando un ensayo. Detenlo primero.");
    return;
  }
  if (!fsOk || !LittleFS.exists(FILE_PATH)) {
    server.send(404, "text/plain", "No hay ningun ensayo grabado todavia.");
    return;
  }
  File f = LittleFS.open(FILE_PATH, "r");
  if (!f) {
    server.send(500, "text/plain", "No se pudo abrir el archivo grabado.");
    return;
  }
  server.sendHeader("Content-Disposition", "attachment; filename=telemetria_banco.csv");
  server.streamFile(f, "text/csv");
  f.close();
}

void handleCalibrar() {
  if (!server.hasArg("celda") || !server.hasArg("peso")) {
    server.send(400, "application/json", "{\"ok\":false,\"mensaje\":\"Faltan parametros celda o peso.\"}");
    return;
  }

  int celda = server.arg("celda").toInt();
  float peso = server.arg("peso").toFloat();

  if (celda < 1 || celda > NCELDAS || peso <= 0) {
    server.send(400, "application/json", "{\"ok\":false,\"mensaje\":\"Parametros invalidos: celda debe ser 1, 2 o 3, y el peso mayor a 0.\"}");
    return;
  }
  if (thrAct > 0) {
    server.send(200, "application/json", "{\"ok\":false,\"mensaje\":\"Detén el motor antes de calibrar.\"}");
    return;
  }

  int idx = celda - 1;
  HX711* s = &scale[idx];

  unsigned long esperaInicio = millis();
  while (!s->is_ready() && (millis() - esperaInicio) < 1000) {
    delay(10);
  }
  if (!s->is_ready()) {
    String json = "{\"ok\":false,\"mensaje\":\"Celda " + String(celda) + " no responde. Revisa el cableado.\"}";
    server.send(200, "application/json", json);
    return;
  }

  s->set_scale(1.0);
  delay(50);
  double raw = s->get_units(10);
  float nuevoFactor = raw / peso;
  if (nuevoFactor == 0) {
    server.send(200, "application/json", "{\"ok\":false,\"mensaje\":\"Lectura 0: revisa que la masa este puesta y que hayas tarado antes.\"}");
    s->set_scale(factor[idx]);
    return;
  }
  s->set_scale(nuevoFactor);
  factor[idx] = nuevoFactor;
  prefs.putFloat(NVS_KEY[idx], nuevoFactor);
  ultimoKg[idx] = 0;
  rechazos[idx] = 0;

  String json = "{\"ok\":true,\"factor\":" + String(nuevoFactor, 3) +
                ",\"mensaje\":\"Celda " + String(celda) + " calibrada. Nuevo factor: " + String(nuevoFactor, 2) + "\"}";
  server.send(200, "application/json", json);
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
  if (!fsOk) {
    Serial.println("ERROR montando LittleFS. La grabacion en flash no funcionara.");
  }

  prefs.begin("calib", false);   // mismo espacio que el código anterior: conserva tus calibraciones
  for (int i = 0; i < NCELDAS; i++) factor[i] = prefs.getFloat(NVS_KEY[i], factor[i]);
  brazoCm   = prefs.getFloat("brazo", brazoCm);
  pulsosRev = prefs.getInt("ppr", pulsosRev);
  inaActivo = prefs.getInt("ina", inaActivo);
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

  if (!iniciarAP()) {
    Serial.println("Continuando sin WiFi por ahora; se reintentara en segundo plano.");
  }

  server.on("/", handleRoot);
  server.on("/monitor", handleMonitor);
  server.on("/estado", handleEstado);
  server.on("/cmd", handleCmd);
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

  // Rampa de throttle cada 100 ms (baja de inmediato, sube con rampa)
  if (ahora - tRampa >= 100) {
    tRampa = ahora;
    if (thrCmd > thrAct) thrAct = fminf(thrCmd, thrAct + RAMPA_PCT_POR_TICK);
    else thrAct = thrCmd;
    escPct(thrAct);
  }

  // Failsafe: si la página deja de consultar, se detiene el motor
  if (thrCmd > 0 && (ahora - ultimoContactoWeb) > TIMEOUT_WEB_MS) {
    pararMotor();
    avisoPendiente = "FAILSAFE: se perdio el contacto con la pagina, motor detenido.";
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
