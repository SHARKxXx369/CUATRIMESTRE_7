#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "esp_wifi.h"
#include "HX711.h"

const char* SSID = "ESP32S3_TEST";
const char* PASSWORD = "CAMBIA_ESTA_CLAVE";

WebServer server(80);
Preferences prefs;

// Pines físicos HX711
const int SCK_PIN = 1;
const int DOUT_C1 = 2;
const int DOUT_C2 = 42;
const int DOUT_C3 = 41;

HX711 scale1, scale2, scale3;

// Factores de calibración (valores por defecto si no hay nada guardado en NVS)
float factor1 = -22822.33;
float factor2 = -22378.17;
float factor3 = -22674.34;

bool streaming = false;
unsigned long startTime = 0;

// ---------------------------------------------------------------
// Interfaz Web HTML
// ---------------------------------------------------------------
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Banco de Pruebas de Empuje</title>
    <style>
        body { font-family: Arial, sans-serif; background-color: #121212; color: #ffffff; text-align: center; margin: 0; padding: 20px; }
        .card { background-color: #1e1e1e; border-radius: 12px; padding: 20px; max-width: 560px; margin: 0 auto 16px auto; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
        h1 { color: #00bcd4; margin-bottom: 5px; }
        h2 { color: #00bcd4; font-size: 1.1em; margin: 0 0 10px 0; text-align: left; }
        .val-box { font-size: 2.5em; font-weight: bold; color: #4caf50; margin: 15px 0; }
        .grid3 { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 10px; margin: 15px 0; }
        .cell-card { background: #2c2c2c; padding: 12px 8px; border-radius: 8px; text-align: center; }
        .cell-title { font-weight: bold; color: #00bcd4; display: flex; align-items: center; justify-content: center; gap: 6px; }
        .dot { width: 10px; height: 10px; border-radius: 50%; display: inline-block; background: #f44336; }
        .dot.ok { background: #4caf50; }
        .cell-val { font-size: 1.4em; margin: 6px 0; }
        .cell-factor { font-size: 0.75em; color: #888; margin-bottom: 8px; word-break: break-all; }
        .btn { background-color: #00bcd4; color: black; border: none; padding: 12px 20px; font-size: 15px; font-weight: bold; border-radius: 6px; cursor: pointer; margin: 5px; }
        .btn-small { padding: 7px 10px; font-size: 12px; margin: 3px 2px; }
        .btn-danger { background-color: #f44336; color: white; }
        .btn-success { background-color: #4caf50; color: white; }
        .btn-warn { background-color: #ff9800; color: white; }
        .btn:hover { opacity: 0.9; }
        .btn:disabled { opacity: 0.4; cursor: not-allowed; }
        input[type=number] { width: 70px; padding: 6px; border-radius: 6px; border: none; margin-bottom: 6px; text-align: center; }
        .log { font-size: 0.8em; color: #aaa; text-align: left; max-height: 120px; overflow-y: auto; background: #181818; border-radius: 8px; padding: 8px; margin-top: 10px; }
        .log div { margin-bottom: 3px; }
        .separator { border: none; border-top: 1px solid #333; margin: 16px 0; }
    </style>
</head>
<body>
    <div class="card">
        <h1>BANCO DE PRUEBAS</h1>
        <p>Telemetría de Empuje en Tiempo Real</p>

        <div class="val-box" id="empuje">0.00 N</div>
        <div style="font-size: 1.2em; color: #aaa;" id="total_kg">Total: 0.000 kg</div>

        <div>
            <button class="btn" onclick="enviarCmd('tarar')">Tarar Todo</button>
            <button class="btn btn-success" onclick="enviarCmd('start')">Iniciar Registro</button>
            <button class="btn btn-danger" onclick="enviarCmd('stop')">Detener</button>
            <button class="btn btn-warn" onclick="descargarCSV()">Descargar CSV</button>
        </div>
    </div>

    <div class="card">
        <h2>Celdas de Carga</h2>
        <div class="grid3">
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot1"></span>C1</div>
                <div class="cell-val" id="c1">0.000</div>
                <div class="cell-factor" id="f1">factor: -</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',1)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso1" placeholder="kg">
                <br>
                <button class="btn btn-small btn-warn" onclick="calibrar(1)">Calibrar</button>
            </div>
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot2"></span>C2</div>
                <div class="cell-val" id="c2">0.000</div>
                <div class="cell-factor" id="f2">factor: -</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',2)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso2" placeholder="kg">
                <br>
                <button class="btn btn-small btn-warn" onclick="calibrar(2)">Calibrar</button>
            </div>
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot3"></span>C3</div>
                <div class="cell-val" id="c3">0.000</div>
                <div class="cell-factor" id="f3">factor: -</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',3)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso3" placeholder="kg">
                <br>
                <button class="btn btn-small btn-warn" onclick="calibrar(3)">Calibrar</button>
            </div>
        </div>
        <div style="font-size:0.75em;color:#888;">
            Punto verde = celda respondiendo. Para calibrar: tara la celda sin peso, coloca un peso conocido, escribe el valor en kg y presiona Calibrar.
        </div>
        <div class="log" id="log"></div>
    </div>

    <script>
        let registroCSV = "Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N\n";
        let grabando = false;

        function log(msg) {
            const el = document.getElementById('log');
            const line = document.createElement('div');
            const hora = new Date().toLocaleTimeString();
            line.textContent = `[${hora}] ${msg}`;
            el.prepend(line);
        }

        function enviarCmd(opcion, celda) {
            let url = '/cmd?op=' + opcion;
            if (celda) url += '&celda=' + celda;
            fetch(url)
                .then(r => r.text())
                .then(txt => {
                    if (opcion === 'start') { grabando = true; registroCSV = "Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N\n"; log('Registro iniciado'); }
                    if (opcion === 'stop') { grabando = false; log('Registro detenido'); }
                    if (opcion === 'tarar') { log(celda ? ('Tara enviada a C' + celda) : 'Tara enviada a todas las celdas'); }
                })
                .catch(err => log('Error de comando: ' + err));
        }

        function calibrar(celda) {
            const input = document.getElementById('peso' + celda);
            const peso = parseFloat(input.value);
            if (!peso || peso <= 0) {
                log('Ingresa un peso válido en kg para C' + celda);
                return;
            }
            log('Calibrando C' + celda + ' con ' + peso + ' kg...');
            fetch('/calibrar?celda=' + celda + '&peso=' + peso)
                .then(r => r.json())
                .then(data => {
                    if (data.ok) {
                        log('C' + celda + ' calibrada. Nuevo factor: ' + data.factor.toFixed(2));
                    } else {
                        log('Fallo al calibrar C' + celda + ': ' + (data.error || 'desconocido'));
                    }
                })
                .catch(err => log('Error de calibración: ' + err));
        }

        setInterval(() => {
            fetch('/datos')
                .then(response => response.json())
                .then(data => {
                    document.getElementById('c1').innerText = data.c1.toFixed(3);
                    document.getElementById('c2').innerText = data.c2.toFixed(3);
                    document.getElementById('c3').innerText = data.c3.toFixed(3);
                    document.getElementById('total_kg').innerText = "Total: " + data.total.toFixed(3) + " kg";
                    document.getElementById('empuje').innerText = data.empuje.toFixed(2) + " N";

                    document.getElementById('dot1').className = 'dot' + (data.r1 ? ' ok' : '');
                    document.getElementById('dot2').className = 'dot' + (data.r2 ? ' ok' : '');
                    document.getElementById('dot3').className = 'dot' + (data.r3 ? ' ok' : '');

                    document.getElementById('f1').innerText = 'factor: ' + data.f1.toFixed(1);
                    document.getElementById('f2').innerText = 'factor: ' + data.f2.toFixed(1);
                    document.getElementById('f3').innerText = 'factor: ' + data.f3.toFixed(1);

                    if (grabando && data.streaming) {
                        registroCSV += `${data.t},${data.c1},${data.c2},${data.c3},${data.total},${data.empuje}\n`;
                    }
                }).catch(err => console.log(err));
        }, 100);

        function descargarCSV() {
            let blob = new Blob([registroCSV], { type: 'text/csv' });
            let a = document.createElement('a');
            a.href = URL.createObjectURL(blob);
            a.download = 'telemetria_empuje.csv';
            a.click();
        }
    </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", INDEX_HTML);
}

void handleDatos() {
  bool r1 = scale1.is_ready();
  bool r2 = scale2.is_ready();
  bool r3 = scale3.is_ready();

  float w1 = r1 ? scale1.get_units(1) : 0.0;
  float w2 = r2 ? scale2.get_units(1) : 0.0;
  float w3 = r3 ? scale3.get_units(1) : 0.0;

  float total = w1 + w2 + w3;
  float empuje = total * 9.80665;
  unsigned long t = streaming ? (millis() - startTime) : 0;

  String json = "{";
  json += "\"t\":" + String(t) + ",";
  json += "\"c1\":" + String(w1, 3) + ",";
  json += "\"c2\":" + String(w2, 3) + ",";
  json += "\"c3\":" + String(w3, 3) + ",";
  json += "\"total\":" + String(total, 3) + ",";
  json += "\"empuje\":" + String(empuje, 2) + ",";
  json += "\"r1\":" + String(r1 ? "true" : "false") + ",";
  json += "\"r2\":" + String(r2 ? "true" : "false") + ",";
  json += "\"r3\":" + String(r3 ? "true" : "false") + ",";
  json += "\"f1\":" + String(factor1, 2) + ",";
  json += "\"f2\":" + String(factor2, 2) + ",";
  json += "\"f3\":" + String(factor3, 2) + ",";
  json += "\"streaming\":" + String(streaming ? "true" : "false");
  json += "}";

  server.send(200, "application/json", json);
}

void handleCmd() {
  if (server.hasArg("op")) {
    String op = server.arg("op");
    int celda = server.hasArg("celda") ? server.arg("celda").toInt() : 0;

    if (op == "start") {
      streaming = true;
      startTime = millis();
    } else if (op == "stop") {
      streaming = false;
    } else if (op == "tarar") {
      if (celda == 1) scale1.tare();
      else if (celda == 2) scale2.tare();
      else if (celda == 3) scale3.tare();
      else { scale1.tare(); scale2.tare(); scale3.tare(); } // sin "celda" -> tara todas
    }
  }
  server.send(200, "text/plain", "OK");
}

// ---------------------------------------------------------------
// Recalibración de una celda individual:
// 1) Se asume que la celda ya fue tarada (sin peso) antes de llamar esto.
// 2) Se coloca un peso conocido y se envía /calibrar?celda=N&peso=kg
// 3) Se calcula el nuevo factor y se guarda en NVS (persiste tras reinicio).
// ---------------------------------------------------------------
void handleCalibrar() {
  String json;

  if (!server.hasArg("celda") || !server.hasArg("peso")) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"faltan parametros\"}");
    return;
  }

  int celda = server.arg("celda").toInt();
  float peso = server.arg("peso").toFloat();

  if (peso <= 0 || (celda != 1 && celda != 2 && celda != 3)) {
    server.send(400, "application/json", "{\"ok\":false,\"error\":\"parametros invalidos\"}");
    return;
  }

  HX711* s = nullptr;
  float* factor = nullptr;
  const char* nvsKey = nullptr;

  if (celda == 1) { s = &scale1; factor = &factor1; nvsKey = "f1"; }
  else if (celda == 2) { s = &scale2; factor = &factor2; nvsKey = "f2"; }
  else { s = &scale3; factor = &factor3; nvsKey = "f3"; }

  // El HX711 solo reporta "listo" en ventanas cortas (~10 muestras/seg).
  // En vez de revisar una sola vez, esperamos hasta 1 segundo a que
  // llegue esa ventana antes de declarar que la celda no responde.
  unsigned long esperaInicio = millis();
  while (!s->is_ready() && (millis() - esperaInicio) < 1000) {
    delay(10);
  }

  if (!s->is_ready()) {
    server.send(200, "application/json", "{\"ok\":false,\"error\":\"celda no responde\"}");
    return;
  }

  // Se pone la escala en 1 temporalmente para leer el valor "crudo" (ya con offset de tara restado)
  s->set_scale(1.0);
  delay(50);
  double raw = s->get_units(10); // promedio de 10 lecturas

  float nuevoFactor = raw / peso;
  s->set_scale(nuevoFactor);
  *factor = nuevoFactor;

  prefs.putFloat(nvsKey, nuevoFactor);

  json = "{\"ok\":true,\"factor\":" + String(nuevoFactor, 3) + ",\"raw\":" + String((float)raw, 2) + "}";
  server.send(200, "application/json", json);
}

// ---------------------------------------------------------------
// Inicialización robusta del Access Point, con reintentos y
// ajustes que reducen el pico de corriente del radio WiFi
// ---------------------------------------------------------------
bool iniciarAP() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(200);

  WiFi.mode(WIFI_AP);
  delay(100);

  esp_wifi_set_max_tx_power(44); // ~11 dBm, reduce picos de corriente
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

void setup() {
  Serial.begin(115200);
  delay(300);

  // Cargar factores de calibración guardados (si existen)
  prefs.begin("calib", false);
  factor1 = prefs.getFloat("f1", factor1);
  factor2 = prefs.getFloat("f2", factor2);
  factor3 = prefs.getFloat("f3", factor3);

  // Inicializar hardware HX711
  scale1.begin(DOUT_C1, SCK_PIN);
  scale2.begin(DOUT_C2, SCK_PIN);
  scale3.begin(DOUT_C3, SCK_PIN);

  scale1.set_scale(factor1);
  scale2.set_scale(factor2);
  scale3.set_scale(factor3);

  scale1.tare();
  scale2.tare();
  scale3.tare();

  if (!iniciarAP()) {
    Serial.println("Continuando sin WiFi por ahora; se reintentará en segundo plano.");
  }

  server.on("/", handleRoot);
  server.on("/datos", handleDatos);
  server.on("/cmd", handleCmd);
  server.on("/calibrar", handleCalibrar);
  server.begin();

  Serial.println("Servidor Web y Celdas de Carga listos.");
}

unsigned long ultimoCheckWifi = 0;
const unsigned long INTERVALO_CHECK_WIFI = 5000;

void loop() {
  server.handleClient();

  if (millis() - ultimoCheckWifi > INTERVALO_CHECK_WIFI) {
    ultimoCheckWifi = millis();
    if (WiFi.getMode() != WIFI_AP) {
      Serial.println("WiFi AP no activo. Reintentando...");
      iniciarAP();
    }
  }
}
