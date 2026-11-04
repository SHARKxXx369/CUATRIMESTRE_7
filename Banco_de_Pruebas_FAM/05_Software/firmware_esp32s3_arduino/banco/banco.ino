#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include "esp_wifi.h"
#include "HX711.h"
#include <LittleFS.h>
#include <math.h>

const char* SSID = "ESP32S3_TEST";
const char* PASSWORD = "CAMBIA_ESTA_CLAVE";

WebServer server(80);
Preferences prefs;

// Pines HX711
const int SCK_PIN = 1;
const int DOUT_C1 = 2;
const int DOUT_C2 = 42;
const int DOUT_C3 = 41;

HX711 scale1, scale2, scale3;

// Factores (por defecto si no hay nada guardado en NVS)
float factor1 = -22822.33;
float factor2 = -22378.17;
float factor3 = -22674.34;

// Control de registro
bool streaming = false;
unsigned long startTime = 0;
unsigned long lastSample = 0;
const int SAMPLE_INTERVAL = 50; // cada cuánto se escribe una línea al CSV (ms)

// Archivo de grabación interna
File dataFile;
const char* FILE_PATH = "/telemetria.csv";
bool fsOk = false;

// Lecturas vigentes (única fuente de verdad: la usan tanto el monitor
// en vivo como el CSV, así el archivo siempre refleja lo que realmente
// se está leyendo, no lo que alcanzó a llegar por WiFi).
float lecturaC1 = 0, lecturaC2 = 0, lecturaC3 = 0, lecturaTotal = 0, lecturaEmpuje = 0;
bool listoC1 = false, listoC2 = false, listoC3 = false;
unsigned long muestrasGuardadas = 0;

// Filtro anti-picos: descarta saltos aislados de ruido eléctrico
// (relevante mientras las 3 celdas compartan el mismo pin SCK).
float ultimoW1 = 0, ultimoW2 = 0, ultimoW3 = 0;
const float SALTO_MAX_KG = 5.0;

float filtrarPico(float valorNuevo, float &ultimoValor) {
  if (fabs(valorNuevo - ultimoValor) > SALTO_MAX_KG) return ultimoValor;
  ultimoValor = valorNuevo;
  return valorNuevo;
}

// Detección de cortes de señal por celda durante un ensayo
const unsigned long UMBRAL_CORTE_MS = 500;
unsigned long ultimaFrescaC1 = 0, ultimaFrescaC2 = 0, ultimaFrescaC3 = 0;
bool gapC1 = false, gapC2 = false, gapC3 = false;
unsigned int cortesC1 = 0, cortesC2 = 0, cortesC3 = 0;

// Reconexiones de WiFi
unsigned long ultimoCheckWifi = 0;
const unsigned long INTERVALO_CHECK_WIFI = 5000;
unsigned int wifiReconexionesDurante = 0;

// Escritura por lotes: en vez de forzar flush() en cada muestra (lento,
// mete jitter al muestreo), se agrupan N muestras entre cada flush.
// En el peor caso (corte de energía) se pierde como máximo esa ventana,
// no el ensayo completo. Para grabaciones "indefinidas" también se
// vigila el espacio libre en flash, para detenerse de forma segura
// en vez de seguir "grabando" en silencio sin escribir nada real.
const int FLUSH_CADA_N_MUESTRAS = 10; // ~0.5 s de margen con SAMPLE_INTERVAL=50ms
int muestrasDesdeFlush = 0;
int erroresEscrituraConsecutivos = 0;
String avisoPendiente = ""; // se muestra una vez en /monitor y luego se limpia
const size_t ESPACIO_MINIMO_BYTES = 100 * 1024; // aviso si quedan menos de 100KB

// ---------------------------------------------------------------
// Interfaz HTML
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
        .estado-bar { font-size: 0.85em; color: #aaa; margin-bottom: 10px; }
        .estado-bar b { color: #fff; }
        .grid3 { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 10px; margin: 15px 0; }
        .cell-card { background: #2c2c2c; padding: 12px 8px; border-radius: 8px; text-align: center; }
        .cell-title { font-weight: bold; color: #00bcd4; display: flex; align-items: center; justify-content: center; gap: 6px; }
        .dot { width: 10px; height: 10px; border-radius: 50%; display: inline-block; background: #f44336; }
        .dot.ok { background: #4caf50; }
        .cell-val { font-size: 1.4em; margin: 6px 0; }
        .btn { background-color: #00bcd4; color: black; border: none; padding: 12px 20px; font-size: 15px; font-weight: bold; border-radius: 6px; cursor: pointer; margin: 5px; }
        .btn-small { padding: 7px 10px; font-size: 12px; margin: 3px 2px; }
        .btn-danger { background-color: #f44336; color: white; }
        .btn-success { background-color: #4caf50; color: white; }
        .btn-warn { background-color: #ff9800; color: white; }
        .btn:hover { opacity: 0.9; }
        input[type=number] { width: 70px; padding: 6px; border-radius: 6px; border: none; margin-bottom: 6px; text-align: center; }
        .log { font-size: 0.8em; color: #aaa; text-align: left; max-height: 160px; overflow-y: auto; background: #181818; border-radius: 8px; padding: 8px; margin-top: 10px; }
        .log div { margin-bottom: 3px; }
        .separator { border: none; border-top: 1px solid #333; margin: 16px 0; }
    </style>
</head>
<body>
    <div class="card">
        <h1>BANCO DE PRUEBAS</h1>
        <p>Grabación Autónoma en Memoria Flash</p>

        <div class="val-box" id="empuje">0.00 N</div>
        <div style="font-size: 1.2em; color: #aaa;" id="total_kg">Total: 0.000 kg</div>
        <div class="estado-bar">Estado: <b id="estadoGrabacion">Detenido</b> &nbsp;|&nbsp; Muestras guardadas: <b id="muestras">0</b></div>

        <div>
            <button class="btn" onclick="enviarCmd('tarar')">Tarar Todo</button>
            <button class="btn btn-success" onclick="enviarCmd('start')">Iniciar Ensayo</button>
            <button class="btn btn-danger" onclick="enviarCmd('stop')">Detener Ensayo</button>
            <br>
            <button class="btn btn-warn" onclick="window.location.href='/descargar'">Descargar Memoria (CSV)</button>
        </div>
    </div>

    <div class="card">
        <h2>Celdas de Carga</h2>
        <div class="grid3">
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot1"></span>C1</div>
                <div class="cell-val" id="c1">0.000</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',1)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso1" placeholder="kg"><br>
                <button class="btn btn-small btn-warn" onclick="calibrar(1)">Calibrar</button>
            </div>
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot2"></span>C2</div>
                <div class="cell-val" id="c2">0.000</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',2)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso2" placeholder="kg"><br>
                <button class="btn btn-small btn-warn" onclick="calibrar(2)">Calibrar</button>
            </div>
            <div class="cell-card">
                <div class="cell-title"><span class="dot" id="dot3"></span>C3</div>
                <div class="cell-val" id="c3">0.000</div>
                <button class="btn btn-small" onclick="enviarCmd('tarar',3)">Tarar</button>
                <hr class="separator">
                <input type="number" step="0.001" id="peso3" placeholder="kg"><br>
                <button class="btn btn-small btn-warn" onclick="calibrar(3)">Calibrar</button>
            </div>
        </div>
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
                    log('Factores iniciales -> C1: ' + data.f1.toFixed(2) + ', C2: ' + data.f2.toFixed(2) + ', C3: ' + data.f3.toFixed(2));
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

        function calibrar(celda) {
            const peso = parseFloat(document.getElementById('peso' + celda).value);
            if (!peso || peso <= 0) { log('Ingresa un peso válido en kg para C' + celda); return; }
            log('Calibrando C' + celda + ' con ' + peso + ' kg...');
            fetch('/calibrar?celda=' + celda + '&peso=' + peso)
                .then(r => r.json())
                .then(data => log(data.mensaje))
                .catch(err => log('Error de calibración: ' + err));
        }

        setInterval(() => {
            fetch('/monitor')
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
                    document.getElementById('estadoGrabacion').innerText = data.streaming ? 'Grabando' : 'Detenido';
                    document.getElementById('muestras').innerText = data.muestras;
                    if (data.aviso) log(data.aviso);
                }).catch(() => {});
        }, 200);

        window.addEventListener('load', cargarEstadoInicial);
    </script>
</body>
</html>
)rawliteral";

// ---------------------------------------------------------------
// Muestreo autónomo: corre en cada vuelta de loop(), independiente
// de si hay un cliente WiFi conectado o pidiendo datos.
// ---------------------------------------------------------------
void actualizarLecturas() {
  bool r1 = scale1.is_ready();
  bool r2 = scale2.is_ready();
  bool r3 = scale3.is_ready();
  unsigned long ahora = millis();

  if (r1) {
    lecturaC1 = filtrarPico(scale1.get_units(1), ultimoW1);
    ultimaFrescaC1 = ahora;
    gapC1 = false;
  } else if (streaming && !gapC1 && (ahora - ultimaFrescaC1 > UMBRAL_CORTE_MS)) {
    gapC1 = true;
    cortesC1++;
  }

  if (r2) {
    lecturaC2 = filtrarPico(scale2.get_units(1), ultimoW2);
    ultimaFrescaC2 = ahora;
    gapC2 = false;
  } else if (streaming && !gapC2 && (ahora - ultimaFrescaC2 > UMBRAL_CORTE_MS)) {
    gapC2 = true;
    cortesC2++;
  }

  if (r3) {
    lecturaC3 = filtrarPico(scale3.get_units(1), ultimoW3);
    ultimaFrescaC3 = ahora;
    gapC3 = false;
  } else if (streaming && !gapC3 && (ahora - ultimaFrescaC3 > UMBRAL_CORTE_MS)) {
    gapC3 = true;
    cortesC3++;
  }

  listoC1 = r1; listoC2 = r2; listoC3 = r3;
  lecturaTotal = lecturaC1 + lecturaC2 + lecturaC3;
  lecturaEmpuje = lecturaTotal * 9.80665;
}

// Escribe al CSV usando las lecturas vigentes (las mismas que ve el
// monitor en vivo), no datos reconstruidos del lado del navegador.
// Usa un buffer fijo (snprintf) en vez de concatenar Strings: evita
// fragmentar el heap en una grabación larga con el servidor web activo
// al mismo tiempo, que era lo que probablemente disparaba el aborto
// automático de forma prematura.
void registrarMuestra() {
  if (!dataFile) return;
  unsigned long t = millis() - startTime;

  char linea[96];
  int len = snprintf(linea, sizeof(linea), "%lu,%.3f,%.3f,%.3f,%.3f,%.2f\n",
                      t, lecturaC1, lecturaC2, lecturaC3, lecturaTotal, lecturaEmpuje);
  size_t escritos = dataFile.write((const uint8_t*)linea, len);

  if (escritos == (size_t)len) {
    muestrasGuardadas++; // solo cuenta si realmente se escribio completo
    erroresEscrituraConsecutivos = 0;
  } else {
    erroresEscrituraConsecutivos++;
    size_t libres = LittleFS.totalBytes() - LittleFS.usedBytes();
    Serial.printf("Fallo de escritura #%d (esperados %d, escritos %u). Libres en flash: %u bytes. Heap libre: %u\n",
                  erroresEscrituraConsecutivos, len, (unsigned)escritos, (unsigned)libres, ESP.getFreeHeap());

    // Solo abortamos si de verdad se confirma que la flash esta casi llena.
    // Si hay espacio de sobra, un par de fallos son un hipo transitorio,
    // no un motivo para cortar el ensayo.
    if (erroresEscrituraConsecutivos >= 3 && libres < 4096) {
      streaming = false;
      dataFile.flush();
      dataFile.close();
      avisoPendiente = "ERROR: la grabacion se detuvo automaticamente, la memoria flash dejo de aceptar escrituras (esta casi llena). Descarga lo grabado antes de iniciar un nuevo ensayo.";
    } else if (erroresEscrituraConsecutivos >= 15) {
      // Hay espacio pero las escrituras siguen fallando: algo real esta mal
      // (no es falta de espacio). Se aborta igual, pero con mensaje distinto.
      streaming = false;
      dataFile.flush();
      dataFile.close();
      avisoPendiente = "ERROR: fallos repetidos al escribir en flash, sin ser por falta de espacio. Revisa el monitor serie para mas detalle.";
    }
  }

  // Flush por lotes en vez de en cada muestra: suaviza el ritmo de muestreo
  // y reduce el desgaste de la flash en grabaciones largas.
  muestrasDesdeFlush++;
  if (muestrasDesdeFlush >= FLUSH_CADA_N_MUESTRAS) {
    dataFile.flush();
    muestrasDesdeFlush = 0;
  }
}

// ---------------------------------------------------------------
// Controladores Servidor Web
// ---------------------------------------------------------------
void handleRoot() {
  server.send(200, "text/html", INDEX_HTML);
}

void handleMonitor() {
  String json = "{";
  json += "\"c1\":" + String(lecturaC1, 3) + ",";
  json += "\"c2\":" + String(lecturaC2, 3) + ",";
  json += "\"c3\":" + String(lecturaC3, 3) + ",";
  json += "\"total\":" + String(lecturaTotal, 3) + ",";
  json += "\"empuje\":" + String(lecturaEmpuje, 2) + ",";
  json += "\"r1\":" + String(listoC1 ? "true" : "false") + ",";
  json += "\"r2\":" + String(listoC2 ? "true" : "false") + ",";
  json += "\"r3\":" + String(listoC3 ? "true" : "false") + ",";
  json += "\"streaming\":" + String(streaming ? "true" : "false") + ",";
  json += "\"muestras\":" + String(muestrasGuardadas) + ",";
  json += "\"aviso\":\"" + avisoPendiente + "\"";
  json += "}";
  avisoPendiente = ""; // se muestra una sola vez
  server.send(200, "application/json", json);
}

void handleEstado() {
  String json = "{";
  json += "\"ip\":\"" + WiFi.softAPIP().toString() + "\",";
  json += "\"wifi_ok\":" + String(WiFi.getMode() == WIFI_AP ? "true" : "false") + ",";
  json += "\"fs_ok\":" + String(fsOk ? "true" : "false") + ",";
  json += "\"f1\":" + String(factor1, 2) + ",";
  json += "\"f2\":" + String(factor2, 2) + ",";
  json += "\"f3\":" + String(factor3, 2);
  json += "}";
  server.send(200, "application/json", json);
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
          dataFile.println("Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N");
          dataFile.flush();
          startTime = millis();
          lastSample = millis();
          muestrasGuardadas = 0;
          wifiReconexionesDurante = 0;
          cortesC1 = cortesC2 = cortesC3 = 0;
          gapC1 = gapC2 = gapC3 = false;
          ultimaFrescaC1 = ultimaFrescaC2 = ultimaFrescaC3 = millis();
          streaming = true;
          ok = true;
          mensaje = "Grabacion iniciada correctamente en " + String(FILE_PATH);

          size_t libres = LittleFS.totalBytes() - LittleFS.usedBytes();
          if (libres < ESPACIO_MINIMO_BYTES) {
            mensaje += " Advertencia: quedan solo " + String(libres / 1024) + " KB libres en flash; en una grabacion larga podria llenarse.";
          }
        } else {
          mensaje = "ERROR: no se pudo crear el archivo en flash. Revisa Tools > Partition Scheme en Arduino IDE (debe incluir espacio para SPIFFS/LittleFS).";
        }
      }

    } else if (op == "stop") {
      streaming = false;
      unsigned long duracionMs = millis() - startTime;
      if (dataFile) { dataFile.flush(); dataFile.close(); }
      ok = true;
      mensaje = "Ensayo detenido. " + String(muestrasGuardadas) + " muestras guardadas (" + String(duracionMs / 1000.0, 1) + " s).";
      if (wifiReconexionesDurante > 0) {
        mensaje += " Se detectaron " + String(wifiReconexionesDurante) + " reconexion(es) de WiFi durante el ensayo; los datos en flash no se vieron afectados.";
      }
      if (cortesC1 > 0) mensaje += " Aviso: C1 tuvo " + String(cortesC1) + " corte(s) de senal.";
      if (cortesC2 > 0) mensaje += " Aviso: C2 tuvo " + String(cortesC2) + " corte(s) de senal.";
      if (cortesC3 > 0) mensaje += " Aviso: C3 tuvo " + String(cortesC3) + " corte(s) de senal.";
      if (wifiReconexionesDurante == 0 && cortesC1 == 0 && cortesC2 == 0 && cortesC3 == 0) {
        mensaje += " Ensayo leido de forma exitosa, sin cortes detectados.";
      }

    } else if (op == "tarar") {
      if (celda == 1) scale1.tare();
      else if (celda == 2) scale2.tare();
      else if (celda == 3) scale3.tare();
      else { scale1.tare(); scale2.tare(); scale3.tare(); }
      ok = true;
      mensaje = celda ? ("Tara aplicada a C" + String(celda)) : "Tara aplicada a las 3 celdas.";
    }
  }

  String json = "{\"ok\":" + String(ok ? "true" : "false") + ",\"mensaje\":\"" + mensaje + "\"}";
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
  server.sendHeader("Content-Disposition", "attachment; filename=telemetria_empuje.csv");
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

  if (celda < 1 || celda > 3 || peso <= 0) {
    server.send(400, "application/json", "{\"ok\":false,\"mensaje\":\"Parametros invalidos: celda debe ser 1, 2 o 3, y el peso mayor a 0.\"}");
    return;
  }

  HX711* s = nullptr;
  float* factor = nullptr;
  const char* nvsKey = nullptr;
  if (celda == 1) { s = &scale1; factor = &factor1; nvsKey = "f1"; }
  else if (celda == 2) { s = &scale2; factor = &factor2; nvsKey = "f2"; }
  else { s = &scale3; factor = &factor3; nvsKey = "f3"; }

  // Espera acotada: el HX711 solo esta "listo" en ventanas cortas.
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
  s->set_scale(nuevoFactor);
  *factor = nuevoFactor;
  prefs.putFloat(nvsKey, nuevoFactor);

  String json = "{\"ok\":true,\"factor\":" + String(nuevoFactor, 3) +
                ",\"mensaje\":\"Celda " + String(celda) + " calibrada. Nuevo factor: " + String(nuevoFactor, 2) + "\"}";
  server.send(200, "application/json", json);
}

// ---------------------------------------------------------------
// Inicialización robusta del Access Point, con reintentos.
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

  fsOk = LittleFS.begin(true);
  if (!fsOk) {
    Serial.println("ERROR montando LittleFS. La grabacion en flash no funcionara.");
  }

  prefs.begin("calib", false);
  factor1 = prefs.getFloat("f1", factor1);
  factor2 = prefs.getFloat("f2", factor2);
  factor3 = prefs.getFloat("f3", factor3);

  scale1.begin(DOUT_C1, SCK_PIN);
  scale2.begin(DOUT_C2, SCK_PIN);
  scale3.begin(DOUT_C3, SCK_PIN);
  scale1.set_scale(factor1);
  scale2.set_scale(factor2);
  scale3.set_scale(factor3);
  scale1.tare(); scale2.tare(); scale3.tare();

  if (!iniciarAP()) {
    Serial.println("Continuando sin WiFi por ahora; se reintentara en segundo plano.");
  }

  server.on("/", handleRoot);
  server.on("/monitor", handleMonitor);
  server.on("/estado", handleEstado);
  server.on("/cmd", handleCmd);
  server.on("/calibrar", handleCalibrar);
  server.on("/descargar", handleDescargarCSV);
  server.begin();

  Serial.println("Servidor Web y Celdas de Carga listos.");
  Serial.printf("Factores iniciales -> C1: %.2f, C2: %.2f, C3: %.2f\n", factor1, factor2, factor3);
}

void loop() {
  server.handleClient();

  // Muestreo autónomo: siempre corre, haya o no cliente conectado.
  actualizarLecturas();

  if (streaming && (millis() - lastSample >= (unsigned long)SAMPLE_INTERVAL)) {
    lastSample = millis();
    registrarMuestra();
  }

  if (millis() - ultimoCheckWifi > INTERVALO_CHECK_WIFI) {
    ultimoCheckWifi = millis();
    if (WiFi.getMode() != WIFI_AP) {
      Serial.println("WiFi AP no activo. Reintentando...");
      wifiReconexionesDurante++;
      iniciarAP();
    }
  }
}
