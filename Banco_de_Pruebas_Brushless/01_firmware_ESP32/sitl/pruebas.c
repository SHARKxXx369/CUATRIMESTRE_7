/*
  pruebas.c — escenarios del SITL. Cada prueba arranca un banco nuevo.
  Compilar y correr:  python correr_sitl.py
*/
#include "sitl.h"
#include "bme280.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fallas = 0, total = 0;
#define CHECK(cond, ...) do { total++; if (!(cond)) { fallas++; printf("   FALLA L%d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
#define CERCA(a, b, tol) (fabs((double)(a) - (double)(b)) <= (tol))

/* ---------- validador JSON mínimo ---------- */
static const char *js_valor(const char *s);
static const char *js_esp(const char *s) { while (*s == ' ' || *s == '\n' || *s == '\t') s++; return s; }
static const char *js_str(const char *s) {
  if (*s++ != '"') return NULL;
  for (; *s && *s != '"'; s++) {
    if ((unsigned char)*s < 0x20) return NULL;
    if (*s == '\\' && !*++s) return NULL;
  }
  return *s == '"' ? s + 1 : NULL;
}
static const char *js_valor(const char *s) {
  s = js_esp(s);
  if (*s == '"') return js_str(s);
  if (*s == '{' || *s == '[') {
    char fin = *s == '{' ? '}' : ']';
    s = js_esp(s + 1);
    if (*s == fin) return s + 1;
    for (;;) {
      if (fin == '}') { s = js_str(js_esp(s)); if (!s) return NULL; s = js_esp(s); if (*s++ != ':') return NULL; }
      s = js_valor(s);
      if (!s) return NULL;
      s = js_esp(s);
      if (*s == ',') { s++; continue; }
      return *s == fin ? s + 1 : NULL;
    }
  }
  if (!strncmp(s, "true", 4)) return s + 4;
  if (!strncmp(s, "false", 5)) return s + 5;
  if (!strncmp(s, "null", 4)) return s + 4;
  char *e;
  strtod(s, &e);
  return e != s ? e : NULL;
}
static bool json_ok(const char *s) { if (!s) return false; s = js_valor(s); return s && !*js_esp(s); }

/* lee un número de un campo JSON plano: "clave":valor */
static double jnum(const char *js, const char *k) {
  char pat[48];
  snprintf(pat, sizeof pat, "\"%s\":", k);
  const char *p = strstr(js, pat);
  return p ? atof(p + strlen(pat)) : NAN;
}
static bool jtrue(const char *js, const char *k) {
  char pat[48];
  snprintf(pat, sizeof pat, "\"%s\":true", k);
  return strstr(js, pat) != NULL;
}

/* La página consulta /monitor cada 200 ms mientras está abierta. */
static void correr(sitl_t *s, int ms, bool pagina) {
  for (int t = 0; t < ms; t += 200) {
    sitl_paso(s, 200);
    if (pagina) { const char *r = sitl_http(s, "/monitor", ""); if (!json_ok(r)) { fallas++; printf("   JSON invalido: %s\n", r); } }
  }
}

static const char *ok_cmd(sitl_t *s, const char *ruta, const char *q) {
  const char *r = sitl_http(s, ruta, q);
  total++;
  if (!r || !json_ok(r)) { fallas++; printf("   FALLA: respuesta invalida a %s?%s -> %s\n", ruta, q, r ? r : "(null)"); return ""; }
  return r;
}

/* Calibra las 3 celdas con 0.5 kg como lo haría el usuario. */
static void calibrar(sitl_t *s) {
  ok_cmd(s, "/cmd", "op=tarar");
  for (int c = 0; c < NCELDAS; c++) {
    sitl_planta(s)->masa_cal_kg[c] = 0.5f;
    char q[40];
    snprintf(q, sizeof q, "celda=%d&peso=0.5", c + 1);
    ok_cmd(s, "/calibrar", q);
    sitl_planta(s)->masa_cal_kg[c] = 0;
  }
}

static sitl_t *nuevo(const char *nombre) {
  printf("-- %s\n", nombre);
  sitl_t *s = sitl_crear();
  correr(s, 1000, true);
  return s;
}

/* =================================================================== */

static void t_arranque(void) {
  sitl_t *s = nuevo("Arranque: celdas listas, motor desarmado");
  const char *r = ok_cmd(s, "/monitor", "");
  CHECK(jtrue(r, "r1") && jtrue(r, "r2") && jtrue(r, "r3"), "celdas no listas: %s", r);
  CHECK(!jtrue(r, "armado"), "arranca armado");
  CHECK(jnum(r, "rpm") == 0, "rpm != 0");
  CHECK(CERCA(jnum(r, "c1"), 0, 0.01), "tara inicial c1=%g", jnum(r, "c1"));
  r = ok_cmd(s, "/estado", "");
  CHECK(CERCA(jnum(r, "brazo"), 2.27, 1e-4), "brazo por defecto debe ser 2.27 cm (ensamble final), es %g", jnum(r, "brazo"));
  sitl_destruir(s);
}

static void t_armado_y_limite(void) {
  sitl_t *s = nuevo("Armado obligatorio y limite de throttle");
  const char *r = ok_cmd(s, "/cmd", "op=thr&val=20");
  CHECK(strstr(r, "\"ok\":false"), "acepto throttle sin armar");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=80");
  correr(s, 4000, true);
  CHECK(CERCA(sitl_banco(s)->thr_act, THROTTLE_MAX_PCT, 0.01), "no limito a %.0f%%: %g", THROTTLE_MAX_PCT, sitl_banco(s)->thr_act);
  r = ok_cmd(s, "/cmd", "op=thr&val=abc");
  CHECK(strstr(r, "\"ok\":false"), "acepto throttle no numerico");
  sitl_destruir(s);
}

static void t_rampa(void) {
  sitl_t *s = nuevo("Rampa 20 %/s y bajada inmediata");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=40");
  correr(s, 1000, true);
  CHECK(CERCA(sitl_banco(s)->thr_act, 20, 2.01), "a 1 s debe ir ~20%%: %g", sitl_banco(s)->thr_act);
  correr(s, 1200, true);
  CHECK(CERCA(sitl_banco(s)->thr_act, 40, 0.01), "a 2.2 s debe estar en 40%%: %g", sitl_banco(s)->thr_act);
  ok_cmd(s, "/cmd", "op=thr&val=0");
  sitl_paso(s, 101);
  CHECK(sitl_banco(s)->thr_act == 0, "no bajo de inmediato");
  sitl_destruir(s);
}

static void t_calibracion(void) {
  sitl_t *s = nuevo("Calibracion con masa conocida");
  calibrar(s);
  banco_t *b = sitl_banco(s);
  planta_t *p = sitl_planta(s);
  for (int c = 0; c < NCELDAS; c++)
    CHECK(fabsf(b->cfg.factor[c] / p->factor_real[c] - 1) < 0.005f, "C%d factor %g vs real %g", c + 1, b->cfg.factor[c], p->factor_real[c]);
  CHECK(p->cfg_guardados >= 3, "no guardo la calibracion en NVS");
  p->masa_cal_kg[0] = 1.234f;
  correr(s, 600, true);
  CHECK(CERCA(b->kg[0], 1.234, 0.005), "lectura con 1.234 kg: %g", b->kg[0]);
  p->masa_cal_kg[0] = 0;
  const char *r = ok_cmd(s, "/calibrar", "celda=4&peso=1");
  CHECK(strstr(r, "\"ok\":false"), "acepto celda 4");
  p->celda_muerta[1] = true;
  r = ok_cmd(s, "/calibrar", "celda=2&peso=0.5");
  CHECK(strstr(r, "\"ok\":false") && strstr(r, "no responde"), "celda muerta: %s", r);
  sitl_destruir(s);
}

static void t_medicion(void) {
  sitl_t *s = nuevo("Medicion en estado estacionario a 40 %");
  calibrar(s);
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=40");
  correr(s, 5000, true);
  float rpm, emp, tq, v, i;
  planta_estacionario(sitl_planta(s), 40, &rpm, &emp, &tq, &v, &i);
  banco_t *b = sitl_banco(s);
  /* V, I y eficiencia tienen ruido de ADC: se promedia 1 s, como en el barrido */
  double sv = 0, si = 0, se = 0;
  for (int k = 0; k < 40; k++) { correr(s, 25, k % 8 == 0); sv += b->v_bus; si += b->corriente; se += b->efic; }
  float v_m = (float)(sv / 40), i_m = (float)(si / 40), e_m = (float)(se / 40);
  printf("   real: %.0f rpm %.2f N %.4f N*m %.2f V %.2f A | medido: %.0f rpm %.2f N %.4f N*m %.2f V %.2f A ef %.1f%%\n",
         rpm, emp, tq, v, i, b->rpm, b->empuje_n, b->torque_nm, v_m, i_m, e_m);
  CHECK(fabsf(b->rpm / rpm - 1) < 0.01f, "rpm");
  CHECK(fabsf(b->empuje_n / emp - 1) < 0.03f, "empuje");
  CHECK(fabsf(b->torque_nm / tq - 1) < 0.05f, "torque (revisa brazo)");
  CHECK(fabsf(v_m / v - 1) < 0.01f, "voltaje");
  CHECK(fabsf(i_m / i - 1) < 0.02f, "corriente");
  float ef = tq * rpm * 2 * 3.14159265f / 60 / (v * i) * 100;
  CHECK(CERCA(e_m, ef, 3), "eficiencia %.1f vs %.1f", e_m, ef);
  sitl_destruir(s);
}

static void t_rpm_baja(void) {
  sitl_t *s = nuevo("RPM a baja velocidad (resolucion por periodo)");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=4");
  correr(s, 3000, true);
  float rpm;
  planta_estacionario(sitl_planta(s), 4, &rpm, NULL, NULL, NULL, NULL);
  CHECK(fabsf(sitl_banco(s)->rpm / rpm - 1) < 0.01f, "rpm %g vs %g", sitl_banco(s)->rpm, rpm);
  ok_cmd(s, "/cmd", "op=disarm");
  correr(s, 3000, true);
  CHECK(sitl_banco(s)->rpm < 50, "rpm no regreso a 0: %g", sitl_banco(s)->rpm);
  sitl_destruir(s);
}

static void t_failsafe(void) {
  sitl_t *s = nuevo("Failsafe: la pagina deja de consultar");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 2000, true);
  sitl_paso(s, 2900);
  CHECK(sitl_banco(s)->armado, "se desarmo antes de 3 s");
  sitl_paso(s, 200);
  CHECK(!sitl_banco(s)->armado && sitl_planta(s)->esc_us == ESC_MIN_US, "no hubo failsafe");
  const char *r = ok_cmd(s, "/monitor", "");
  CHECK(strstr(r, "FAILSAFE"), "sin aviso de failsafe: %s", r);
  sitl_destruir(s);
}

static void t_sobrecorriente(void) {
  sitl_t *s = nuevo("Sobrecorriente sostenida (300 ms) y pico corto ignorado");
  ok_cmd(s, "/config", "imax=10");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 3000, true);
  CHECK(sitl_banco(s)->armado, "paro a 20%% sin pasar 10 A (I=%.1f)", sitl_banco(s)->corriente);
  sitl_planta(s)->i_extra = 15;
  sitl_paso(s, 150);
  sitl_planta(s)->i_extra = 0;
  correr(s, 600, true);
  CHECK(sitl_banco(s)->armado, "un pico de 150 ms no debe parar");
  sitl_planta(s)->i_extra = 15;
  correr(s, 600, true);
  CHECK(!sitl_banco(s)->armado, "no paro por sobrecorriente");
  sitl_destruir(s);
}

static void t_subvoltaje(void) {
  sitl_t *s = nuevo("Voltaje bajo bajo carga");
  ok_cmd(s, "/config", "vmin=14");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=30");
  correr(s, 3000, true);
  CHECK(sitl_banco(s)->armado, "paro con bateria sana (%.2f V)", sitl_banco(s)->v_bus);
  sitl_planta(s)->v_bateria = 13.5f;
  correr(s, 1000, true);
  CHECK(!sitl_banco(s)->armado, "no paro por voltaje bajo");
  sitl_destruir(s);
}

static void t_barrido(void) {
  sitl_t *s = nuevo("Barrido 10..50 % paso 10, 4 s por escalon, con grabacion");
  calibrar(s);
  ok_cmd(s, "/cmd", "op=arm");
  const char *r = ok_cmd(s, "/barrido", "op=start&from=10&to=50&step=10&dwell=4&rec=1");
  CHECK(strstr(r, "\"ok\":true"), "no inicio: %s", r);
  r = ok_cmd(s, "/cmd", "op=thr&val=30");
  CHECK(strstr(r, "\"ok\":false"), "permitio control manual durante el barrido");
  correr(s, 21000, true);
  banco_t *b = sitl_banco(s);
  CHECK(!b->sw_on && !b->armado, "no termino o quedo armado");
  CHECK(b->n_pts == 5, "puntos = %d", b->n_pts);
  for (int k = 0; k < b->n_pts; k++) {
    float emp;
    planta_estacionario(sitl_planta(s), b->pts[k][0], NULL, &emp, NULL, NULL, NULL);
    CHECK(fabsf(b->pts[k][5] / emp - 1) < 0.04f, "punto %d: empuje %g vs %g", k, b->pts[k][5], emp);
    if (k) CHECK(b->pts[k][5] > b->pts[k - 1][5], "empuje no creciente");
  }
  const char *csv = sitl_archivo(s, ARCH_BARRIDO);
  int lineas = 0;
  for (const char *c = csv; *c; c++) lineas += *c == '\n';
  CHECK(lineas == 6, "barrido.csv tiene %d lineas", lineas);
  CHECK(strstr(csv, "Rho_kgm3,Empuje_norm_N"), "barrido.csv sin ambiente");
  CHECK(!b->grabando && b->muestras > 350, "grabacion ligada al barrido: %lu muestras", b->muestras);
  r = ok_cmd(s, "/resultados", "");
  CHECK(jnum(r, "n") == 5, "/resultados n");
  sitl_destruir(s);
}

static void t_paro_en_barrido(void) {
  sitl_t *s = nuevo("PARO durante el barrido conserva puntos");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/barrido", "op=start&from=10&to=50&step=10&dwell=4&rec=0");
  correr(s, 9000, true);
  ok_cmd(s, "/cmd", "op=estop");
  sitl_paso(s, 1);
  banco_t *b = sitl_banco(s);
  CHECK(!b->armado && !b->sw_on && b->thr_act == 0 && sitl_planta(s)->esc_us == ESC_MIN_US, "PARO no inmediato");
  CHECK(b->n_pts == 2, "puntos conservados %d", b->n_pts);
  const char *r = ok_cmd(s, "/barrido", "op=start&from=10&to=90&step=10&dwell=4");
  CHECK(strstr(r, "\"ok\":false"), "inicio barrido desarmado");
  ok_cmd(s, "/cmd", "op=arm");
  r = ok_cmd(s, "/barrido", "op=start&from=10&to=90&step=10&dwell=4");
  CHECK(strstr(r, "\"ok\":false"), "permitio barrido sobre el limite");
  r = ok_cmd(s, "/barrido", "op=start&from=10&to=40&step=0&dwell=4");
  CHECK(strstr(r, "\"ok\":false"), "permitio paso 0");
  sitl_destruir(s);
}

static void t_filtro_picos(void) {
  sitl_t *s = nuevo("Filtro de picos y escalon real");
  calibrar(s);
  banco_t *b = sitl_banco(s);
  sitl_planta(s)->pico_kg[0] = 8;
  correr(s, 400, true);
  CHECK(fabsf(b->kg[0]) < 0.05f, "un pico de 8 kg paso el filtro: %g", b->kg[0]);
  sitl_planta(s)->escalon_kg[0] = 8;
  correr(s, 600, true);
  CHECK(CERCA(b->kg[0], 8, 0.05), "un cambio real de 8 kg no se acepto: %g", b->kg[0]);
  sitl_destruir(s);
}

static void t_grabacion(void) {
  sitl_t *s = nuevo("Grabacion 10 s, corte de celda y descarga bloqueada");
  ok_cmd(s, "/cmd", "op=start");
  CHECK(!banco_descarga_permitida(sitl_banco(s), ARCH_TELEMETRIA), "permite descargar mientras graba");
  correr(s, 4000, true);
  sitl_planta(s)->celda_muerta[1] = true;
  correr(s, 1000, true);
  const char *r = ok_cmd(s, "/monitor", "");
  CHECK(!jtrue(r, "r2"), "C2 muerta aparece lista");
  sitl_planta(s)->celda_muerta[1] = false;
  correr(s, 5000, true);
  r = ok_cmd(s, "/cmd", "op=stop");
  CHECK(strstr(r, "C2 tuvo 1 corte"), "no reporto el corte: %s", r);
  int lineas = 0;
  for (const char *c = sitl_archivo(s, ARCH_TELEMETRIA); *c; c++) lineas += *c == '\n';
  CHECK(lineas >= 199 && lineas <= 202, "lineas CSV = %d (esperado ~201)", lineas);
  r = ok_cmd(s, "/cmd", "op=borrar&f=tel");
  CHECK(strstr(r, "\"ok\":true"), "no borro");
  sitl_destruir(s);
}

static void t_flash_llena(void) {
  sitl_t *s = nuevo("Flash llena detiene la grabacion con aviso");
  sitl_planta(s)->arch_cap_total = 3000;
  ok_cmd(s, "/cmd", "op=start");
  correr(s, 3000, false);
  banco_t *b = sitl_banco(s);
  CHECK(!b->grabando, "sigue grabando con flash llena");
  CHECK(strstr(b->aviso, "ERROR"), "sin aviso");
  sitl_destruir(s);
}

static void t_config(void) {
  sitl_t *s = nuevo("Configuracion: todo o nada, y JSON escapado");
  int g = sitl_planta(s)->cfg_guardados;
  const char *r = ok_cmd(s, "/config", "brazo=500&ppr=2");
  CHECK(strstr(r, "\"ok\":false") && sitl_banco(s)->cfg.ppr == 1 && sitl_planta(s)->cfg_guardados == g, "aplico config parcial");
  r = ok_cmd(s, "/config", "brazo=4.2&ppr=2&kv=1.02&ki=0.98&imax=25&vmin=13&inv=1");
  banco_cfg_t *c = &sitl_banco(s)->cfg;
  CHECK(strstr(r, "\"ok\":true") && CERCA(c->brazo_cm, 4.2, 1e-5) && c->ppr == 2 && CERCA(c->k_i, 0.98, 1e-5) && c->inv == 1, "no aplico config");
  snprintf(sitl_banco(s)->aviso, sizeof sitl_banco(s)->aviso, "mensaje con \"comillas\" y \\ barra");
  r = ok_cmd(s, "/monitor", "");
  CHECK(strstr(r, "\\\"comillas\\\""), "aviso sin escapar");
  CHECK(sitl_http(s, "/no_existe", "") == NULL, "ruta desconocida respondida");
  sitl_destruir(s);
}

static void t_adc_caido(void) {
  sitl_t *s = nuevo("ADC sin lectura valida: ignora fallo corto y para con fallo sostenido");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 3000, true);
  sitl_planta(s)->adc_muerto = true;
  sitl_paso(s, 150);
  sitl_planta(s)->adc_muerto = false;
  correr(s, 600, true);
  CHECK(sitl_banco(s)->armado, "un fallo de 150 ms no debe parar");
  sitl_planta(s)->adc_muerto = true;
  sitl_paso(s, 200);
  CHECK(sitl_banco(s)->armado, "paro antes de tiempo");
  sitl_paso(s, 300);
  CHECK(!sitl_banco(s)->armado && sitl_planta(s)->esc_us == ESC_MIN_US, "no paro por falla del ADC");
  const char *r = ok_cmd(s, "/monitor", "");
  CHECK(!jtrue(r, "adc") && strstr(r, "FALLA DE SENSOR"), "sin aviso: %s", r);
  sitl_destruir(s);
}

static void t_acs758(void) {
  sitl_t *s = nuevo("ACS758: cero automatico, cable invertido y sensor desconectado");
  sitl_planta(s)->adc_cero_error_mv = 60;
  correr(s, 8000, true);
  ok_cmd(s, "/config", "imax=10");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=30");
  correr(s, 4000, true);
  float i;
  planta_estacionario(sitl_planta(s), 30, NULL, NULL, NULL, NULL, &i);
  CHECK(CERCA(sitl_banco(s)->corriente, i, 0.3), "cero desviado: %g vs %g", sitl_banco(s)->corriente, i);
  sitl_destruir(s);

  s = nuevo("ACS758 invertido: la sobrecorriente sigue actuando");
  sitl_planta(s)->acs_invertido = true;
  ok_cmd(s, "/config", "imax=5");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=30");
  correr(s, 4000, true);
  CHECK(!sitl_banco(s)->armado, "cable invertido anulo el limite");
  sitl_destruir(s);

  s = nuevo("ACS758 fuera de cero: se reporta mal conectado");
  sitl_planta(s)->adc_cero_error_mv = -1000;
  correr(s, 500, true);
  const char *rr = ok_cmd(s, "/monitor", "");
  CHECK(!jtrue(rr, "adc") && !jtrue(rr, "i_ok"), "cero invalido aceptado");
  CHECK(jtrue(rr, "v_ok") && jnum(rr, "v") > 10, "el voltaje debe seguir visible con la corriente mal: %s", rr);
  sitl_destruir(s);

  printf("-- ACS758 sin cero valido desde el arranque: no inventa corriente al armar\n");
  s = sitl_crear();
  sitl_planta(s)->adc_cero_error_mv = 750;      /* salida en ~2.4 V en reposo */
  correr(s, 1000, true);
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 1500, true);
  CHECK(sitl_banco(s)->corriente < 1.0f, "corriente inventada sin cero: %g A", sitl_banco(s)->corriente);
  CHECK(!sitl_banco(s)->armado, "el motor siguio armado sin lectura valida de corriente");
  const char *m = ok_cmd(s, "/monitor", "");
  CHECK(jnum(m, "mv_i") > 2300 && jnum(m, "cero_i") == 0, "diagnostico ADC: %s", m);
  sitl_destruir(s);
}

static void t_sin_corriente(void) {
  sitl_t *s = nuevo("Opcion sin sensor de corriente: el motor gira, sin limite de corriente");
  sitl_planta(s)->adc_cero_error_mv = -1500;   /* ACS758 muerto: salida ~0 V */
  correr(s, 600, true);
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 2000, true);
  CHECK(!sitl_banco(s)->armado, "sin la opcion, un ACS758 muerto debe detener el motor");
  const char *r = ok_cmd(s, "/config", "sin_i=1");
  CHECK(strstr(r, "\"ok\":true") && sitl_planta(s)->cfg_nvs.sin_i == 1, "no guardo sin_i");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 3000, true);
  r = ok_cmd(s, "/monitor", "");
  CHECK(sitl_banco(s)->armado && sitl_banco(s)->rpm > 1000, "con sin_i el motor debe girar");
  CHECK(jtrue(r, "adc") && jtrue(r, "sin_i") && !jtrue(r, "i_ok") && sitl_banco(s)->corriente == 0, "estado sin_i: %s", r);
  sitl_planta(s)->volt_desconectado = true;   /* el voltaje sigue protegido */
  correr(s, 600, true);
  CHECK(!sitl_banco(s)->armado, "sin voltaje debe parar aunque sin_i este activo");
  sitl_destruir(s);
}

static void t_esc_cal(void) {
  sitl_t *s = nuevo("Calibracion del ESC: maximo, minimo, protecciones");
  ok_cmd(s, "/cmd", "op=arm");
  const char *r = ok_cmd(s, "/cmd", "op=esc_cal&paso=max");
  CHECK(strstr(r, "\"ok\":false"), "permitio calibrar armado");
  ok_cmd(s, "/cmd", "op=disarm");
  r = ok_cmd(s, "/cmd", "op=esc_cal&paso=min");
  CHECK(strstr(r, "\"ok\":false"), "permitio minimo sin maximo");
  ok_cmd(s, "/cmd", "op=esc_cal&paso=max");
  correr(s, 400, true);
  CHECK(sitl_planta(s)->esc_us == ESC_MAX_US, "no mando el maximo: %g", sitl_planta(s)->esc_us);
  r = ok_cmd(s, "/cmd", "op=arm");
  CHECK(strstr(r, "\"ok\":false"), "permitio armar durante la calibracion");
  ok_cmd(s, "/cmd", "op=esc_cal&paso=min");
  correr(s, 400, true);
  CHECK(sitl_planta(s)->esc_us == ESC_MIN_US, "no mando el minimo");
  ok_cmd(s, "/cmd", "op=esc_cal&paso=fin");
  CHECK(sitl_banco(s)->esc_cal == 0, "no termino");
  ok_cmd(s, "/cmd", "op=esc_cal&paso=max");
  correr(s, 400, true);
  sitl_paso(s, TIMEOUT_WEB_MS + 200);
  CHECK(sitl_banco(s)->esc_cal == 0 && sitl_planta(s)->esc_us == ESC_MIN_US, "sin pagina debe volver al minimo");
  sitl_destruir(s);
}

static void t_ruido_corriente(void) {
  sitl_t *s = nuevo("Ruido del ACS758 (+-40 mV) con el motor detenido no parece corriente");
  ok_cmd(s, "/cmd", "op=arm");
  double suma = 0;
  for (int k = 0; k < 200; k++) { correr(s, 25, k % 8 == 0); suma += sitl_banco(s)->corriente; }
  CHECK(suma / 200 < 0.35, "el ruido se lee como %.2f A de promedio", suma / 200);
  sitl_destruir(s);
}

static void t_divisor(void) {
  sitl_t *s = nuevo("Divisor de voltaje desconectado: se reporta y para el motor");
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=20");
  correr(s, 3000, true);
  CHECK(sitl_banco(s)->armado, "paro con el divisor conectado");
  sitl_planta(s)->volt_desconectado = true;
  correr(s, 600, true);
  CHECK(!sitl_banco(s)->armado, "siguio girando sin lectura de voltaje");
  CHECK(!jtrue(ok_cmd(s, "/monitor", ""), "adc"), "voltaje invalido reportado como OK");
  sitl_destruir(s);
}

static void t_bme280(void) {
  printf("-- BME280: compensacion con el ejemplo de la hoja de datos\n");
  /* T1..P9 del ejemplo Bosch: adc_T 519888 -> 25.08 C, adc_P 415148 -> 100653 Pa */
  const int w[12] = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
  uint8_t c1[BME280_LEN_CAL1] = {0}, c2[BME280_LEN_CAL2] = {0x72, 0x01, 0, 0x13, 0x29, 0x03, 30};
  for (int i = 0; i < 12; i++) { c1[2 * i] = (uint8_t)(w[i] & 0xFF); c1[2 * i + 1] = (uint8_t)((w[i] >> 8) & 0xFF); }
  c1[25] = 75;
  bme280_cal_t c;
  bme280_cal(&c, c1, c2);
  CHECK(c.H2 == 370 && c.H4 == 313 && c.H5 == 50, "calibracion H2=%d H4=%d H5=%d", c.H2, c.H4, c.H5);
  const uint32_t ap = 415148, at = 519888, ah = 30000;
  uint8_t d[8] = {(uint8_t)(ap >> 12), (uint8_t)(ap >> 4), (uint8_t)(ap << 4),
                  (uint8_t)(at >> 12), (uint8_t)(at >> 4), (uint8_t)(at << 4), (uint8_t)(ah >> 8), (uint8_t)ah};
  float t, h, p;
  bme280_compensar(&c, d, &t, &h, &p);
  printf("   %.2f C, %.0f Pa, %.1f %%\n", t, p, h);
  CHECK(CERCA(t, 25.08, 0.01), "temperatura %g", t);
  CHECK(CERCA(p, 100653, 5), "presion %g", p);
  CHECK(h >= 0 && h <= 100, "humedad %g", h);
}

static void t_ambiente(void) {
  sitl_t *s = nuevo("Ambiente: densidad, empuje normalizado, CSV y falla del sensor");
  correr(s, 1500, true);
  calibrar(s);
  ok_cmd(s, "/cmd", "op=arm");
  ok_cmd(s, "/cmd", "op=thr&val=40");
  ok_cmd(s, "/cmd", "op=start");
  correr(s, 4000, true);
  banco_t *b = sitl_banco(s);
  const char *r = ok_cmd(s, "/monitor", "");
  CHECK(jtrue(r, "amb"), "ambiente no vigente: %s", r);
  CHECK(CERCA(b->rho, 0.950, 0.01), "densidad %g", b->rho);
  CHECK(CERCA(b->empuje_norm_n / b->empuje_n, 1.225 / b->rho, 0.001), "normalizacion");
  ok_cmd(s, "/cmd", "op=stop");
  CHECK(strstr(sitl_archivo(s, ARCH_TELEMETRIA), "Temp_C,Hum_pct,Pres_Pa,Rho_kgm3,Empuje_norm_N"), "CSV sin columnas");
  sitl_planta(s)->bme_muerto = true;
  correr(s, 6500, true);
  r = ok_cmd(s, "/monitor", "");
  CHECK(!jtrue(r, "amb"), "dato viejo marcado vigente");
  CHECK(b->armado, "una falla del BME280 no debe parar el motor");
  CHECK(CERCA(b->empuje_norm_n, b->empuje_n, 0.05), "sin dato debe quedar el empuje medido");
  sitl_destruir(s);
}

int main(void) {
  printf("SITL banco de pruebas brushless\n");
  t_arranque();
  t_armado_y_limite();
  t_rampa();
  t_calibracion();
  t_medicion();
  t_rpm_baja();
  t_failsafe();
  t_sobrecorriente();
  t_subvoltaje();
  t_barrido();
  t_paro_en_barrido();
  t_filtro_picos();
  t_grabacion();
  t_flash_llena();
  t_config();
  t_adc_caido();
  t_acs758();
  t_sin_corriente();
  t_esc_cal();
  t_ruido_corriente();
  t_divisor();
  t_bme280();
  t_ambiente();
  printf("\n%d verificaciones, %d fallas -> %s\n", total, fallas, fallas ? "FALLO" : "TODO OK");
  return fallas ? 1 : 0;
}
