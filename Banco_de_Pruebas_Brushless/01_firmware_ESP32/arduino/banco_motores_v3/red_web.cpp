// red_web.cpp — el AP y el servidor solo pasan las peticiones a banco_http().
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include "esp_wifi.h"
#include "red_web.h"
#include "almacen.h"
#include "pagina.h"

static WebServer server(80);
static banco_t *B;
static char buf[6144];          // /resultados con 64 puntos cabe holgado
static String valor;
static uint32_t t_check = 0;

bool red_iniciar_ap() {
  WiFi.persistent(false);
  WiFi.mode(WIFI_OFF);
  delay(200);
  WiFi.mode(WIFI_AP);
  delay(100);
  esp_wifi_set_max_tx_power(44);   // ~11 dBm, reduce picos de corriente
  WiFi.setSleep(false);
  for (int k = 1; k <= 5; k++) {
    if (WiFi.softAP(BANCO_SSID, BANCO_PASSWORD, BANCO_CANAL_WIFI, false, 4)) {
      Serial.print("AP listo. IP: ");
      Serial.println(WiFi.softAPIP());
      return true;
    }
    delay(500);
  }
  Serial.println("ERROR: no se pudo iniciar el AP.");
  return false;
}

static const char *arg(void *, const char *k) {
  if (!server.hasArg(k)) return NULL;
  valor = server.arg(k);
  return valor.c_str();
}

static void api() {
  size_t n = banco_http(B, server.uri().c_str(), arg, NULL, buf, sizeof buf, millis());
  server.sendHeader("Cache-Control", "no-store");
  if (n) server.send(200, "application/json", buf);
  else server.send(404, "text/plain", "No encontrado");
}

static void descargar() {
  int id = server.arg("f") == "bar" ? ARCH_BARRIDO : ARCH_TELEMETRIA;
  const char *ruta = almacen_ruta(id);
  if (!banco_descarga_permitida(B, id)) { server.send(400, "text/plain", "Deten la grabacion antes de descargar."); return; }
  if (!almacen_fs_ok || !LittleFS.exists(ruta)) { server.send(404, "text/plain", "No hay ningun archivo grabado todavia."); return; }
  File f = LittleFS.open(ruta, "r");
  if (!f) { server.send(500, "text/plain", "No se pudo abrir el archivo."); return; }
  server.sendHeader("Content-Disposition", id ? "attachment; filename=barrido_banco.csv" : "attachment; filename=telemetria_banco.csv");
  server.streamFile(f, "text/csv");
  f.close();
}

void web_init(banco_t *b) {
  B = b;
  server.on("/", [] { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/descargar", descargar);
  server.onNotFound(api);       // /monitor /estado /cmd ... los resuelve banco_http
  server.begin();
}

void web_servicio(banco_t *b, uint32_t ahora) {
  server.handleClient();
  if (ahora - t_check > 5000) {
    t_check = ahora;
    if (WiFi.getMode() != WIFI_AP) {
      Serial.println("AP caido, reintentando...");
      banco_evento_wifi(b);
      red_iniciar_ap();
    }
  }
}
