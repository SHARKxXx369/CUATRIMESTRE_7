// red_web.c — AP WPA2 y esp_http_server. Toda la API la resuelve banco_http().
#include "red_web.h"
#include <stdio.h>
#include <string.h>
#include "almacen.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"

static const char *TAG = "red";
extern const char pagina_ini[] asm("_binary_pagina_html_start");
extern const char pagina_fin[] asm("_binary_pagina_html_end");

static banco_t *B;
static SemaphoreHandle_t candado;
static char resp[8192];   // un solo hilo de httpd: basta un búfer

#if CONFIG_BANCO_WOKWI
/* Simulador: cliente de Wokwi-GUEST (canal 6 fijo acelera la conexión). */
static void al_conectar(void *a, esp_event_base_t base, int32_t id, void *datos) {
  (void)a;
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    esp_wifi_connect();
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    ip_event_got_ip_t *e = datos;
    ESP_LOGI(TAG, "Wokwi: IP " IPSTR " -> abre http://localhost:8180", IP2STR(&e->ip_info.ip));
  }
}

void red_iniciar_ap(void) {
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_sta();
  wifi_init_config_t ic = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&ic));
  esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, al_conectar, NULL);
  esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, al_conectar, NULL);
  wifi_config_t w = {.sta = {.ssid = "Wokwi-GUEST", .channel = 6}};
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &w));
  ESP_ERROR_CHECK(esp_wifi_start());
  esp_wifi_connect();
  ESP_LOGW(TAG, "MODO SIMULADOR: firmware solo para Wokwi, no cargar en la placa real");
}
#else
void red_iniciar_ap(void) {
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_ap();
  wifi_init_config_t ic = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&ic));
  wifi_config_t w = {.ap = {.ssid = BANCO_SSID, .ssid_len = sizeof(BANCO_SSID) - 1, .password = BANCO_PASSWORD,
                            .channel = BANCO_CANAL_WIFI, .max_connection = 4, .authmode = WIFI_AUTH_WPA2_PSK}};
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &w));
  ESP_ERROR_CHECK(esp_wifi_start());
  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_max_tx_power(44);   // ~11 dBm, reduce picos de corriente
  ESP_LOGI(TAG, "AP \"%s\" listo en 192.168.4.1", BANCO_SSID);
}
#endif

/* argumentos de la URL: cada valor va a su propio búfer porque banco_http
   puede tener varios a la vez (op + val, from + to + ...) */
typedef struct { const char *q; char v[8][24]; int n; } args_t;
static const char *arg(void *c, const char *k) {
  args_t *a = c;
  if (!a->q || a->n >= 8) return NULL;
  char *dst = a->v[a->n];
  if (httpd_query_key_value(a->q, k, dst, sizeof a->v[0]) != ESP_OK) return NULL;
  a->n++;
  return dst;
}

static uint32_t ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static esp_err_t descargar(httpd_req_t *req, const char *q) {
  char f[8] = "";
  if (q) httpd_query_key_value(q, "f", f, sizeof f);
  int id = strcmp(f, "bar") == 0 ? ARCH_BARRIDO : ARCH_TELEMETRIA;
  xSemaphoreTake(candado, portMAX_DELAY);
  bool permitido = banco_descarga_permitida(B, id);
  xSemaphoreGive(candado);
  if (!permitido) return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Deten la grabacion antes de descargar.");
  FILE *fp = almacen_fs_ok ? fopen(almacen_ruta(id), "r") : NULL;
  if (!fp) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "No hay ningun archivo grabado todavia.");
  httpd_resp_set_type(req, "text/csv");
  httpd_resp_set_hdr(req, "Content-Disposition", id ? "attachment; filename=barrido_banco.csv" : "attachment; filename=telemetria_banco.csv");
  char buf[1024];
  size_t n;
  esp_err_t e = ESP_OK;
  while (e == ESP_OK && (n = fread(buf, 1, sizeof buf, fp)) > 0) e = httpd_resp_send_chunk(req, buf, n);
  fclose(fp);
  return e == ESP_OK ? httpd_resp_send_chunk(req, NULL, 0) : e;
}

static esp_err_t manejador(httpd_req_t *req) {
  char ruta[32], query[256] = "";
  const char *sep = strchr(req->uri, '?');
  size_t lr = sep ? (size_t)(sep - req->uri) : strlen(req->uri);
  snprintf(ruta, sizeof ruta, "%.*s", (int)lr, req->uri);
  bool hay_q = httpd_req_get_url_query_str(req, query, sizeof query) == ESP_OK;

  if (!strcmp(ruta, "/")) {
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, pagina_ini, pagina_fin - pagina_ini - 1);   // -1: EMBED_TXTFILES agrega '\0'
  }
  if (!strcmp(ruta, "/descargar")) return descargar(req, hay_q ? query : NULL);

  args_t a = {.q = hay_q ? query : NULL};
  xSemaphoreTake(candado, portMAX_DELAY);
  size_t n = banco_http(B, ruta, arg, &a, resp, sizeof resp, ms());
  xSemaphoreGive(candado);
  if (!n) return httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "No encontrado");
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  return httpd_resp_send(req, resp, n);
}

void web_iniciar(banco_t *b, SemaphoreHandle_t c) {
  B = b;
  candado = c;
  httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
  cfg.uri_match_fn = httpd_uri_match_wildcard;
  cfg.stack_size = 8192;          // snprintf con float
  cfg.lru_purge_enable = true;    // el celular abre y cierra sockets seguido
  httpd_handle_t h;
  ESP_ERROR_CHECK(httpd_start(&h, &cfg));
  httpd_uri_t u = {.uri = "/*", .method = HTTP_GET, .handler = manejador};
  httpd_register_uri_handler(h, &u);
}
