/*
  sitl.c — planta simulada + "plataforma" falsa para banco_core.
  Modelo: motor 2212 ~920 KV en 4S con hélice 10" (orden de magnitud real).
*/
#include "sitl.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RPM_REF   11800.0f   /* rpm a 50 % y 16.6 V */
#define K_EMPUJE  1.113e-7f  /* N / rpm^2   (15.5 N a 11800 rpm) */
#define K_TORQUE  1.508e-9f  /* N·m / rpm^2 (0.21 N·m a 11800 rpm) */
#define TAU_S     0.15f      /* constante de tiempo del motor */
#define ETA       0.60f      /* eficiencia motor+ESC */
#define HX_PERIODO_MS 100    /* HX711 a 10 SPS */

/* ---------------- ruido determinista ---------------- */
static uint32_t semilla = 12345;
static float ruido(void) {   /* ~N(0,1) aproximada con 4 uniformes */
  float s = 0;
  for (int k = 0; k < 4; k++) { semilla = semilla * 1664525u + 1013904223u; s += (semilla >> 8) / 16777216.0f; }
  return (s - 2.0f) * 1.732f;
}

/* ---------------- planta ---------------- */
void planta_estacionario(const planta_t *p, float thr, float *rpm, float *emp, float *tq, float *v, float *i) {
  float vv = p->v_bateria, ii = 0, r = 0;
  for (int k = 0; k < 20; k++) {   /* el voltaje cae con la corriente: se itera */
    r = thr > 0 ? RPM_REF * powf(thr / 50.0f, 0.92f) * (vv / 16.6f) : 0;
    float t = K_TORQUE * r * r, pm = t * r * 2.0f * 3.14159265f / 60.0f;
    ii = thr > 0 ? 0.4f + pm / (ETA * vv) + p->i_extra : 0.05f;
    vv = p->v_bateria - p->r_interna * ii;
  }
  if (rpm) *rpm = r;
  if (emp) *emp = K_EMPUJE * r * r;
  if (tq) *tq = K_TORQUE * r * r;
  if (v) *v = vv;
  if (i) *i = ii;
}

static float carga_kg(const planta_t *p, int c) {
  float kg = p->precarga_kg[c] + p->masa_cal_kg[c] + p->escalon_kg[c];
  float f_torque = p->torque_nm / (2.0f * p->brazo_m) / G_ACEL;   /* kg en cada celda */
  if (c == 0) kg += p->empuje_n / G_ACEL;
  if (c == 1) kg += f_torque;
  if (c == 2) kg -= f_torque;
  return kg;
}

static int32_t hx_crudo(planta_t *p, int c) {
  double raw = p->offset_real[c] + carga_kg(p, c) * p->factor_real[c] + ruido() * p->ruido_cuentas;
  if (raw > 8388607) raw = 8388607;
  if (raw < -8388608) raw = -8388608;
  return (int32_t)raw;
}

static void planta_paso(planta_t *p, float dt) {
  float thr = (p->esc_us - ESC_MIN_US) / 10.0f;
  if (thr < 0) thr = 0;
  p->thr_aplicado = thr;
  float rpm_ss;
  planta_estacionario(p, thr, &rpm_ss, NULL, NULL, NULL, NULL);
  float rpm0 = p->rpm;
  p->rpm += (rpm_ss - p->rpm) * dt / TAU_S;
  p->empuje_n = K_EMPUJE * p->rpm * p->rpm;
  p->torque_nm = K_TORQUE * p->rpm * p->rpm;
  float pm = p->torque_nm * p->rpm * 2.0f * 3.14159265f / 60.0f;
  p->i = thr > 0 ? 0.4f + pm / (ETA * p->v) + p->i_extra : 0.05f;
  p->v = p->v_bateria - p->r_interna * p->i;

  /* pulsos del sensor (1 imán), con tiempo interpolado dentro del paso */
  double f0 = p->fase, f1 = f0 + (rpm0 + p->rpm) * 0.5 / 60.0 * dt;
  p->fase = f1;
  if (floor(f1) > floor(f0)) {
    double frac = (floor(f1) - f0) / (f1 - f0);
    p->pulsos += (uint32_t)(floor(f1) - floor(f0));
    p->t_pulso_us = (uint32_t)((p->t_ms - 1) * 1000.0 + frac * dt * 1e6);
  }
}

/* ---------------- hooks de plataforma ---------------- */
static bool h_hx_promedio(void *ctx, int c, int n, double *raw) {
  planta_t *p = ctx;
  if (p->celda_muerta[c]) return false;
  double s = 0;
  for (int k = 0; k < n; k++) s += hx_crudo(p, c);
  *raw = s / n;
  return true;
}
static bool h_abrir(void *ctx, int id) {
  planta_t *p = ctx;
  p->arch_len[id] = 0;
  p->arch_abierto[id] = true;
  return true;
}
static bool h_escribir(void *ctx, int id, const char *s, size_t n) {
  planta_t *p = ctx;
  if (!p->arch_abierto[id] || p->arch_len[0] + p->arch_len[1] + n > p->arch_cap_total) return false;
  p->arch[id] = realloc(p->arch[id], p->arch_len[id] + n + 1);
  memcpy(p->arch[id] + p->arch_len[id], s, n);
  p->arch_len[id] += n;
  p->arch[id][p->arch_len[id]] = 0;
  return true;
}
static void h_flush(void *ctx, int id) { (void)ctx; (void)id; }
static void h_cerrar(void *ctx, int id) { ((planta_t *)ctx)->arch_abierto[id] = false; }
static bool h_borrar(void *ctx, int id) {
  planta_t *p = ctx;
  if (!p->arch_len[id]) return false;
  p->arch_len[id] = 0;
  return true;
}
static void h_cfg(void *ctx, const banco_cfg_t *c) {
  planta_t *p = ctx;
  p->cfg_nvs = *c;
  p->cfg_guardados++;
}
static void h_info(void *ctx, banco_info_t *o) {
  planta_t *p = ctx;
  o->ip = "127.0.0.1";
  o->wifi_ok = o->fs_ok = true;
  o->libres_bytes = p->arch_cap_total - p->arch_len[0] - p->arch_len[1];
  o->tel_bytes = p->arch_len[0];
  o->bar_bytes = p->arch_len[1];
}
static const banco_hooks_t HOOKS = {h_hx_promedio, h_abrir, h_escribir, h_flush, h_cerrar, h_borrar, h_cfg, h_info};

/* ---------------- API del SITL ---------------- */
sitl_t *sitl_crear(void) {
  sitl_t *s = calloc(1, sizeof *s);
  planta_t *p = &s->p;
  const float fr[NCELDAS] = {-22500.0f, -22100.0f, -22900.0f};   /* distintos al defecto del firmware */
  for (int c = 0; c < NCELDAS; c++) {
    p->factor_real[c] = fr[c];
    p->offset_real[c] = 8000.0 * (c + 1);
    p->precarga_kg[c] = 0.12f;
  }
  p->v_bateria = 16.6f;
  p->r_interna = 0.035f;
  p->v = p->v_bateria;
  p->ruido_cuentas = 40.0f;
  p->brazo_m = 0.0227f;   /* ensamble final */
  p->temp_c = 24.0f;
  p->hum_pct = 45.0f;
  p->pres_pa = 81500.0f;
  p->arch_cap_total = 1024UL * 1024UL;
  p->esc_us = ESC_MIN_US;
  semilla = 12345;

  banco_cfg_t cfg;
  banco_cfg_defecto(&cfg);
  banco_init(&s->b, &HOOKS, p, &cfg, 0);
  banco_tarar(&s->b, 0);
  return s;
}

void sitl_destruir(sitl_t *s) {
  if (!s) return;
  free(s->p.arch[0]);
  free(s->p.arch[1]);
  free(s);
}

void sitl_paso(sitl_t *s, int ms) {
  planta_t *p = &s->p;
  banco_t *b = &s->b;
  for (int k = 0; k < ms; k++) {
    p->t_ms++;
    uint32_t t = p->t_ms;
    planta_paso(p, 0.001f);

    for (int c = 0; c < NCELDAS; c++) {
      bool listo = !p->celda_muerta[c] && ((t + c * 33) % HX_PERIODO_MS) == 0;
      int32_t raw = 0;
      if (listo) {
        p->escalon_kg[c] += p->pico_kg[c];
        raw = hx_crudo(p, c);
        p->escalon_kg[c] -= p->pico_kg[c];
        p->pico_kg[c] = 0;
      }
      banco_hx(b, c, listo, raw, t);
    }
    if (t - p->t_adc >= ADC_PERIODO_MS) {
      p->t_adc = t;
      float signo = p->acs_invertido ? -1.0f : 1.0f;
      float mv_i = ACS_CERO_MV + p->adc_cero_error_mv + signo * p->i * ACS_MV_POR_A + ruido() * 15.0f;   /* ruido medido en la placa real (ya promediado) */
      float mv_v = p->volt_desconectado ? fabsf(ruido()) * 5.0f : p->v * VBAT_RELACION * 1000.0f + ruido() * 15.0f;   /* ruido medido en la placa real (ya promediado) */
      banco_adc(b, !p->adc_muerto, mv_v, mv_i);
    }
    if (t - p->t_bme >= BME_PERIODO_MS) {
      p->t_bme = t;
      if (!p->bme_muerto) banco_ambiente(b, p->temp_c, p->hum_pct, p->pres_pa, t);
    }
    banco_rpm(b, p->pulsos, p->t_pulso_us, t * 1000UL);
    p->esc_us = (float)banco_esc_us(banco_paso(b, t));
  }
}

/* query "a=1&b=2" -> pares */
typedef struct { char buf[512]; const char *k[16], *v[16]; int n; } args_t;
static const char *arg_q(void *c, const char *clave) {
  args_t *a = c;
  for (int i = 0; i < a->n; i++) if (!strcmp(a->k[i], clave)) return a->v[i];
  return NULL;
}

const char *sitl_http(sitl_t *s, const char *ruta, const char *query) {
  args_t a = {0};
  snprintf(a.buf, sizeof a.buf, "%s", query ? query : "");
  for (char *tok = strtok(a.buf, "&"); tok && a.n < 16; tok = strtok(NULL, "&")) {
    char *eq = strchr(tok, '=');
    a.k[a.n] = tok;
    a.v[a.n] = eq ? (*eq = 0, eq + 1) : "";
    a.n++;
  }
  if (!banco_http(&s->b, ruta, arg_q, &a, s->resp, sizeof s->resp, s->p.t_ms)) return NULL;
  return s->resp;
}

const char *sitl_archivo(sitl_t *s, int id) { return s->p.arch_len[id] ? s->p.arch[id] : ""; }
planta_t *sitl_planta(sitl_t *s) { return &s->p; }
banco_t *sitl_banco(sitl_t *s) { return &s->b; }
