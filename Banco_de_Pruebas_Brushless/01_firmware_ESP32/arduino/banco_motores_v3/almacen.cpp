// almacen.cpp — LittleFS (CSV) + Preferences (calibración y ajustes).
#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <WiFi.h>
#include "almacen.h"
#include "sensores.h"

bool almacen_fs_ok = false;
static Preferences prefs;
static File arch[2];
static const char *RUTA[2] = {"/telemetria.csv", "/barrido.csv"};
static const char *NVS_F[NCELDAS] = {"f1", "f2", "f3"};

const char *almacen_ruta(int id) { return RUTA[id ? 1 : 0]; }

static unsigned long tam(const char *ruta) {
  if (!almacen_fs_ok || !LittleFS.exists(ruta)) return 0;
  File f = LittleFS.open(ruta, "r");
  unsigned long n = f ? f.size() : 0;
  if (f) f.close();
  return n;
}

static bool a_abrir(void *, int id) {
  if (!almacen_fs_ok) return false;
  if (arch[id]) arch[id].close();
  arch[id] = LittleFS.open(RUTA[id], "w");
  return (bool)arch[id];
}
static bool a_escribir(void *, int id, const char *s, size_t n) {
  return arch[id] && arch[id].write((const uint8_t *)s, n) == n;
}
static void a_flush(void *, int id) { if (arch[id]) arch[id].flush(); }
static void a_cerrar(void *, int id) { if (arch[id]) { arch[id].flush(); arch[id].close(); } }
static bool a_borrar(void *, int id) {
  return almacen_fs_ok && LittleFS.exists(RUTA[id]) && LittleFS.remove(RUTA[id]);
}

static void cfg_guardar(void *, const banco_cfg_t *c) {
  prefs.putFloat("brazo", c->brazo_cm);
  prefs.putInt("ppr", c->ppr);
  prefs.putFloat("kv", c->k_v);
  prefs.putFloat("ki", c->k_i);
  prefs.putFloat("imax", c->imax);
  prefs.putFloat("vmin", c->vmin);
  prefs.putInt("inv", c->inv);
  prefs.putInt("sin_i", c->sin_i);
  for (int i = 0; i < NCELDAS; i++) prefs.putFloat(NVS_F[i], c->factor[i]);
}

static String ip;
static void info(void *, banco_info_t *o) {
  ip = WiFi.softAPIP().toString();
  o->ip = ip.c_str();
  o->wifi_ok = WiFi.getMode() == WIFI_AP;
  o->fs_ok = almacen_fs_ok;
  o->libres_bytes = almacen_fs_ok ? LittleFS.totalBytes() - LittleFS.usedBytes() : 0;
  o->tel_bytes = tam(RUTA[0]);
  o->bar_bytes = tam(RUTA[1]);
}

const banco_hooks_t ALMACEN_HOOKS = {
  sensores_hx_promedio, a_abrir, a_escribir, a_flush, a_cerrar, a_borrar, cfg_guardar, info
};

bool almacen_init() {
  almacen_fs_ok = LittleFS.begin(true);
  if (!almacen_fs_ok) Serial.println("ERROR montando LittleFS: no se podra grabar.");
  prefs.begin("calib", false);   // mismo espacio que v2: conserva calibraciones
  return almacen_fs_ok;
}

void almacen_cargar_cfg(banco_cfg_t *c) {
  banco_cfg_defecto(c);
  // v2 guardaba brazo=5.0 por defecto; si no se cambió nunca, se corrige al valor del CAD
  float brazo = prefs.getFloat("brazo", c->brazo_cm);
  if (brazo != 5.0f) c->brazo_cm = brazo;
  c->ppr  = prefs.getInt("ppr", c->ppr);
  c->k_v  = prefs.getFloat("kv", c->k_v);
  c->k_i  = prefs.getFloat("ki", c->k_i);
  c->imax = prefs.getFloat("imax", c->imax);
  c->vmin = prefs.getFloat("vmin", c->vmin);
  c->inv  = prefs.getInt("inv", c->inv);
  c->sin_i = prefs.getInt("sin_i", c->sin_i);
  for (int i = 0; i < NCELDAS; i++) c->factor[i] = prefs.getFloat(NVS_F[i], c->factor[i]);
}
