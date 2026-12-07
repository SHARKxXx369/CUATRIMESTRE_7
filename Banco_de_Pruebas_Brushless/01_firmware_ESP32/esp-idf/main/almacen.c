// almacen.c — SPIFFS para los CSV, NVS para calibración y ajustes.
// Las claves de NVS son las mismas que usaba Preferences en Arduino ("calib"/f1, brazo...),
// así que la calibración hecha con el sketch se conserva al cambiar a este firmware.
#include "almacen.h"
#include <stdio.h>
#include <sys/stat.h>
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_spiffs.h"
#include "nvs_flash.h"
#include "sensores.h"

static const char *TAG = "almacen";
static const char *RUTA[2] = {"/fs/telemetria.csv", "/fs/barrido.csv"};
static const char *NVS_F[NCELDAS] = {"f1", "f2", "f3"};
static FILE *arch[2];
static nvs_handle_t nvs;
bool almacen_fs_ok = false;

const char *almacen_ruta(int id) { return RUTA[id ? 1 : 0]; }

static unsigned long tam(const char *ruta) {
  struct stat st;
  return (almacen_fs_ok && stat(ruta, &st) == 0) ? (unsigned long)st.st_size : 0;
}

static bool a_abrir(void *ctx, int id) {
  (void)ctx;
  if (!almacen_fs_ok) return false;
  if (arch[id]) fclose(arch[id]);
  arch[id] = fopen(RUTA[id], "w");
  return arch[id] != NULL;
}
static bool a_escribir(void *ctx, int id, const char *s, size_t n) {
  (void)ctx;
  return arch[id] && fwrite(s, 1, n, arch[id]) == n;
}
static void a_flush(void *ctx, int id) { (void)ctx; if (arch[id]) fflush(arch[id]); }
static void a_cerrar(void *ctx, int id) { (void)ctx; if (arch[id]) { fclose(arch[id]); arch[id] = NULL; } }
static bool a_borrar(void *ctx, int id) { (void)ctx; return almacen_fs_ok && remove(RUTA[id]) == 0; }

// Preferences guarda float como blob de 4 bytes e int como i32: se respeta.
static void put_f(const char *k, float v) { nvs_set_blob(nvs, k, &v, sizeof v); }
static float get_f(const char *k, float def) {
  float v;
  size_t n = sizeof v;
  return nvs_get_blob(nvs, k, &v, &n) == ESP_OK && n == sizeof v ? v : def;
}
static int get_i(const char *k, int def) {
  int32_t v;
  return nvs_get_i32(nvs, k, &v) == ESP_OK ? (int)v : def;
}

static void cfg_guardar(void *ctx, const banco_cfg_t *c) {
  (void)ctx;
  put_f("brazo", c->brazo_cm);
  nvs_set_i32(nvs, "ppr", c->ppr);
  put_f("kv", c->k_v);
  put_f("ki", c->k_i);
  put_f("imax", c->imax);
  put_f("vmin", c->vmin);
  nvs_set_i32(nvs, "inv", c->inv);
  nvs_set_i32(nvs, "sin_i", c->sin_i);
  for (int i = 0; i < NCELDAS; i++) put_f(NVS_F[i], c->factor[i]);
  nvs_commit(nvs);
}

static char ip[16] = "192.168.4.1";
static void info(void *ctx, banco_info_t *o) {
  (void)ctx;
  esp_netif_ip_info_t ii;
  esp_netif_t *n = esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  if (n && esp_netif_get_ip_info(n, &ii) == ESP_OK) snprintf(ip, sizeof ip, IPSTR, IP2STR(&ii.ip));
  size_t total = 0, usado = 0;
  if (almacen_fs_ok) esp_spiffs_info("storage", &total, &usado);
  o->ip = ip;
  o->wifi_ok = n != NULL;
  o->fs_ok = almacen_fs_ok;
  o->libres_bytes = total - usado;
  o->tel_bytes = tam(RUTA[0]);
  o->bar_bytes = tam(RUTA[1]);
}

const banco_hooks_t ALMACEN_HOOKS = {
  sensores_hx_promedio, a_abrir, a_escribir, a_flush, a_cerrar, a_borrar, cfg_guardar, info
};

void almacen_init(void) {
  esp_err_t e = nvs_flash_init();
  if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    nvs_flash_erase();
    e = nvs_flash_init();
  }
  ESP_ERROR_CHECK(e);
  ESP_ERROR_CHECK(nvs_open("calib", NVS_READWRITE, &nvs));

  esp_vfs_spiffs_conf_t c = {.base_path = "/fs", .partition_label = "storage", .max_files = 4, .format_if_mount_failed = true};
  almacen_fs_ok = esp_vfs_spiffs_register(&c) == ESP_OK;
  if (!almacen_fs_ok) ESP_LOGE(TAG, "No se pudo montar SPIFFS: no se podra grabar.");
}

void almacen_cargar_cfg(banco_cfg_t *c) {
  banco_cfg_defecto(c);
  float brazo = get_f("brazo", c->brazo_cm);
  if (brazo != 5.0f) c->brazo_cm = brazo;   // 5.0 = defecto erróneo de v2
  c->ppr  = get_i("ppr", c->ppr);
  c->k_v  = get_f("kv", c->k_v);
  c->k_i  = get_f("ki", c->k_i);
  c->imax = get_f("imax", c->imax);
  c->vmin = get_f("vmin", c->vmin);
  c->inv  = get_i("inv", c->inv);
  c->sin_i = get_i("sin_i", c->sin_i);
  for (int i = 0; i < NCELDAS; i++) c->factor[i] = get_f(NVS_F[i], c->factor[i]);
}
