/*
  banco_core.c — lógica del banco (ver banco_core.h).
*/
#include "banco_core.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265f

static const char ENC_TEL[] =
  "Tiempo_ms,Throttle_pct,RPM,V,I_A,P_elec_W,C1_kg,C2_kg,C3_kg,Empuje_N,Torque_Nm,P_mec_W,Eficiencia_pct,Empuje_gf_por_W,Temp_C,Hum_pct,Pres_Pa,Rho_kgm3,Empuje_norm_N\n";
static const char ENC_BAR[] =
  "Throttle_pct,RPM,V,I_A,P_elec_W,Empuje_N,Torque_Nm,P_mec_W,Eficiencia_pct,Empuje_gf_por_W,Temp_C,Hum_pct,Pres_Pa,Rho_kgm3,Empuje_norm_N\n";

/* ---------------------------------------------------------------
   Utilidades
   --------------------------------------------------------------- */
static void set_aviso(banco_t *b, const char *fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b->aviso, sizeof b->aviso, fmt, ap);
  va_end(ap);
}

/* Agrega texto a out sin pasarse del tamaño. */
static void ap(char *out, size_t n, size_t *len, const char *fmt, ...) {
  if (*len >= n) return;
  va_list a;
  va_start(a, fmt);
  int w = vsnprintf(out + *len, n - *len, fmt, a);
  va_end(a);
  if (w > 0) *len = (*len + (size_t)w < n) ? *len + (size_t)w : n - 1;
}

/* Agrega una cadena JSON escapada (con comillas). */
static void ap_str(char *out, size_t n, size_t *len, const char *s) {
  ap(out, n, len, "\"");
  for (; s && *s && *len + 7 < n; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '"' || c == '\\') ap(out, n, len, "\\%c", c);
    else if (c < 0x20) ap(out, n, len, "\\u%04x", c);
    else out[(*len)++] = (char)c;
  }
  out[*len < n ? *len : n - 1] = 0;
  ap(out, n, len, "\"");
}

static size_t resp(char *out, size_t n, bool ok, const char *msg) {
  size_t len = 0;
  ap(out, n, &len, "{\"ok\":%s,\"mensaje\":", ok ? "true" : "false");
  ap_str(out, n, &len, msg);
  ap(out, n, &len, "}");
  return len;
}

static unsigned long libres(banco_t *b) {
  banco_info_t i = {0};
  if (b->h && b->h->info) b->h->info(b->ctx, &i);
  return i.libres_bytes;
}

#define HOOK(b, f) ((b)->h && (b)->h->f)

/* ---------------------------------------------------------------
   Inicio
   --------------------------------------------------------------- */
void banco_cfg_defecto(banco_cfg_t *c) {
  const float f[NCELDAS] = FACTORES_DEFECTO;
  c->brazo_cm = BRAZO_CM_DEFECTO;
  c->ppr = PPR_DEFECTO;
  c->k_v = c->k_i = 1.0f;
  c->imax = IMAX_DEFECTO;
  c->vmin = VMIN_DEFECTO;
  c->inv = 0;
  c->sin_i = 0;
  for (int i = 0; i < NCELDAS; i++) c->factor[i] = f[i];
}

void banco_init(banco_t *b, const banco_hooks_t *h, void *ctx, const banco_cfg_t *cfg, uint32_t ahora_ms) {
  memset(b, 0, sizeof *b);
  b->h = h;
  b->ctx = ctx;
  if (cfg) b->cfg = *cfg; else banco_cfg_defecto(&b->cfg);
  /* valores guardados corruptos => defecto */
  banco_cfg_t d;
  banco_cfg_defecto(&d);
  if (!(b->cfg.brazo_cm > 0.1f && b->cfg.brazo_cm < 200.0f)) b->cfg.brazo_cm = d.brazo_cm;
  if (b->cfg.ppr < 1 || b->cfg.ppr > 64) b->cfg.ppr = 1;
  if (!(b->cfg.k_v > 0.5f && b->cfg.k_v < 1.5f)) b->cfg.k_v = 1.0f;
  if (!(b->cfg.k_i > 0.5f && b->cfg.k_i < 1.5f)) b->cfg.k_i = 1.0f;
  for (int i = 0; i < NCELDAS; i++)
    if (!(fabsf(b->cfg.factor[i]) > 1e-3f) || isnan(b->cfg.factor[i])) b->cfg.factor[i] = d.factor[i];
  b->t_rampa = b->ahora = ahora_ms;
  b->t_rpm_us = ahora_ms * 1000UL;
}

/* ---------------------------------------------------------------
   Celdas
   --------------------------------------------------------------- */
static float filtrar_pico(banco_t *b, int i, float nuevo) {
  if (fabsf(nuevo - b->ultimo_kg[i]) > SALTO_MAX_KG && b->rechazos[i] < RECHAZOS_MAX) {
    b->rechazos[i]++;
    return b->ultimo_kg[i];
  }
  b->rechazos[i] = 0;
  b->ultimo_kg[i] = nuevo;
  return nuevo;
}

void banco_hx(banco_t *b, int i, bool listo, int32_t raw, uint32_t ahora) {
  if (i < 0 || i >= NCELDAS) return;
  if (listo) {
    b->kg[i] = filtrar_pico(b, i, (float)(((double)raw - b->offset[i]) / b->cfg.factor[i]));
    b->ultima_fresca[i] = ahora;
    b->gap[i] = false;
  } else if (b->grabando && !b->gap[i] && (ahora - b->ultima_fresca[i]) > UMBRAL_CORTE_MS) {
    b->gap[i] = true;
    b->cortes[i]++;
  }
}

static bool celda_ok(const banco_t *b, int i, uint32_t ahora) {
  return b->ultima_fresca[i] != 0 && (ahora - b->ultima_fresca[i]) <= UMBRAL_CORTE_MS;
}

bool banco_tarar(banco_t *b, int celda) {
  if (!HOOK(b, hx_promedio)) return false;
  bool ok = true;
  for (int i = 0; i < NCELDAS; i++) {
    if (celda && i != celda - 1) continue;
    double raw;
    if (b->h->hx_promedio(b->ctx, i, TARA_MUESTRAS, &raw)) {
      b->offset[i] = raw;
      b->ultimo_kg[i] = 0;
      b->rechazos[i] = 0;
    } else {
      ok = false;
    }
  }
  return ok;
}

/* ---------------------------------------------------------------
   ADC y RPM
   --------------------------------------------------------------- */
/* mv_* son milivoltios en el pin. El cero del ACS758 se reajusta solo mientras el
   motor está desarmado. El valor absoluto cubre el cable pasado al revés: con signo
   negativo el límite de sobrecorriente nunca actuaría. */
void banco_adc(banco_t *b, bool ok, float mv_bat, float mv_corr) {
  bool parado = !b->armado && b->thr_act == 0;
  b->mv_v_crudo = mv_bat;
  b->mv_i_crudo = mv_corr;
  /* voltaje y corriente se validan por separado: la página muestra el que esté bien;
     para la seguridad del motor se exigen los dos (adc_ok) */
  bool v_ok = ok && mv_bat > VBAT_MV_MIN && mv_bat < VBAT_MV_MAX;   /* divisor conectado */
  bool i_ok = ok && mv_corr > ACS_MV_MIN && mv_corr < ACS_MV_MAX;
  if (parado && fabsf(mv_corr - ACS_CERO_MV) > ACS_CERO_TOL_MV) i_ok = false;
  if (!parado && !b->cero_listo) i_ok = false;   /* sin cero aprendido no hay corriente confiable */
  b->v_ok = v_ok;
  b->i_ok = i_ok;
  /* sin sensor de corriente: no se exige ni se calcula; no hay límite de sobrecorriente */
  if (b->cfg.sin_i) { i_ok = b->i_ok = false; b->corriente = b->i_firmada = 0; }
  b->adc_ok = v_ok && (i_ok || b->cfg.sin_i);
  if (v_ok) b->v_bus = mv_bat / 1000.0f / VBAT_RELACION * b->cfg.k_v;
  if (!i_ok) return;
  if (parado) {
    /* promedio de las primeras 50 lecturas (~1.3 s) y luego ajuste lento */
    if (b->cero_n < 50) b->cero_n++;
    float k = fmaxf(ACS_CERO_FILTRO, 1.0f / b->cero_n);
    b->cero_mv = b->cero_listo ? b->cero_mv + k * (mv_corr - b->cero_mv) : mv_corr;
    b->cero_listo = true;
  }
  /* se suaviza con signo y luego se toma el valor absoluto: así el ruido
     alrededor del cero se cancela en vez de sumarse como corriente */
  float i = (mv_corr - b->cero_mv) / ACS_MV_POR_A * b->cfg.k_i;
  b->i_firmada += ACS_FILTRO * (i - b->i_firmada);
  b->corriente = fabsf(b->i_firmada);
}

/* RPM por periodo: dp pulsos ocurrieron entre el último pulso de la ventana
   anterior y el último de esta. Mucho más fino que contar pulsos en 250 ms. */
void banco_rpm(banco_t *b, uint32_t pulsos, uint32_t t_ult_us, uint32_t ahora_us) {
  if ((ahora_us - b->t_rpm_us) < RPM_PERIODO_MS * 1000UL) return;
  b->t_rpm_us = ahora_us;
  uint32_t dp = pulsos - b->pulsos_prev;
  if (dp == 0) {
    if ((ahora_us - t_ult_us) > RPM_TIMEOUT_US) b->rpm = 0;
  } else {
    uint32_t dt = t_ult_us - b->t_pulso_prev_us;
    if (b->rpm_iniciado && dt > 0 && dt < 2 * RPM_TIMEOUT_US)
      b->rpm = (float)dp * 60.0e6f / ((float)dt * (float)b->cfg.ppr);
    b->rpm_iniciado = true;
  }
  b->pulsos_prev = pulsos;
  b->t_pulso_prev_us = t_ult_us;
}

/* Densidad del aire húmedo: presión de vapor con Tetens, gas ideal por componente. */
void banco_ambiente(banco_t *b, float t, float h, float p, uint32_t ahora) {
  float tk = t + 273.15f;
  float pv = h / 100.0f * 610.78f * powf(10.0f, 7.5f * t / (t + 237.3f));
  b->temp_c = t;
  b->hum_pct = h;
  b->pres_pa = p;
  b->rho = (p - pv) / (287.05f * tk) + pv / (461.5f * tk);
  b->t_ambiente = ahora;
  b->ambiente_visto = true;
}

static bool ambiente_ok(const banco_t *b, uint32_t ahora) {
  return b->ambiente_visto && (ahora - b->t_ambiente) <= AMBIENTE_TIMEOUT_MS;
}

static void derivados(banco_t *b) {
  b->empuje_n = b->kg[0] * G_ACEL;
  /* empuje referido a aire estándar; sin dato vigente queda igual al medido */
  b->empuje_norm_n = (ambiente_ok(b, b->ahora) && b->rho > 0.1f) ? b->empuje_n * RHO_ESTANDAR / b->rho : b->empuje_n;
  b->torque_nm = (b->kg[1] - b->kg[2]) * G_ACEL * (b->cfg.brazo_cm / 100.0f) * (b->cfg.inv ? -1.0f : 1.0f);
  float omega = b->rpm * 2.0f * PI_F / 60.0f;
  b->p_elec = b->v_bus * b->corriente;
  b->p_mec = fabsf(b->torque_nm * omega);
  b->efic = (b->p_elec > 1.0f) ? b->p_mec / b->p_elec * 100.0f : 0.0f;
  b->gf_w = (b->p_elec > 1.0f) ? b->kg[0] * 1000.0f / b->p_elec : 0.0f;
}

/* ---------------------------------------------------------------
   Grabación
   --------------------------------------------------------------- */
static bool grabacion_iniciar(banco_t *b, uint32_t ahora, char *msg, size_t n) {
  if (!HOOK(b, arch_abrir) || !b->h->arch_abrir(b->ctx, ARCH_TELEMETRIA)) {
    snprintf(msg, n, "ERROR: no se pudo crear el archivo en flash.");
    return false;
  }
  if (HOOK(b, arch_escribir)) b->h->arch_escribir(b->ctx, ARCH_TELEMETRIA, ENC_TEL, sizeof ENC_TEL - 1);
  b->t_inicio = b->t_muestra = ahora;
  b->muestras = 0;
  b->desde_flush = b->errores_escritura = 0;
  b->reconexiones_wifi = 0;
  for (int i = 0; i < NCELDAS; i++) { b->cortes[i] = 0; b->gap[i] = false; }
  b->grabando = true;
  unsigned long l = libres(b);
  if (l && l < ESPACIO_MINIMO_BYTES) snprintf(msg, n, "Grabacion iniciada. Advertencia: quedan solo %lu KB libres.", l / 1024);
  else snprintf(msg, n, "Grabacion iniciada.");
  return true;
}

static void grabacion_cerrar(banco_t *b) {
  b->grabando = false;
  if (HOOK(b, arch_cerrar)) b->h->arch_cerrar(b->ctx, ARCH_TELEMETRIA);
}

static void grabacion_detener(banco_t *b, uint32_t ahora, char *msg, size_t n) {
  grabacion_cerrar(b);
  size_t len = 0;
  ap(msg, n, &len, "Grabacion detenida: %lu muestras (%.1f s).", b->muestras, (ahora - b->t_inicio) / 1000.0f);
  bool limpio = b->reconexiones_wifi == 0;
  for (int i = 0; i < NCELDAS; i++)
    if (b->cortes[i]) { ap(msg, n, &len, " Aviso: C%d tuvo %u corte(s) de senal.", i + 1, b->cortes[i]); limpio = false; }
  if (b->reconexiones_wifi) ap(msg, n, &len, " Hubo %u reconexion(es) de WiFi.", b->reconexiones_wifi);
  if (limpio) ap(msg, n, &len, " Sin cortes detectados.");
}

static void registrar_muestra(banco_t *b, uint32_t ahora) {
  char l[260];
  int len = snprintf(l, sizeof l, "%lu,%.0f,%.0f,%.3f,%.3f,%.1f,%.3f,%.3f,%.3f,%.3f,%.4f,%.1f,%.1f,%.1f,%.2f,%.1f,%.0f,%.4f,%.3f\n",
                     (unsigned long)(ahora - b->t_inicio), b->thr_act, b->rpm, b->v_bus, b->corriente, b->p_elec,
                     b->kg[0], b->kg[1], b->kg[2], b->empuje_n, b->torque_nm, b->p_mec, b->efic, b->gf_w,
                     b->temp_c, b->hum_pct, b->pres_pa, b->rho, b->empuje_norm_n);
  bool ok = HOOK(b, arch_escribir) && b->h->arch_escribir(b->ctx, ARCH_TELEMETRIA, l, (size_t)len);
  if (ok) {
    b->muestras++;
    b->errores_escritura = 0;
  } else if (++b->errores_escritura >= 15 || (b->errores_escritura >= 3 && libres(b) < 4096)) {
    grabacion_cerrar(b);
    set_aviso(b, "ERROR: la grabacion se detuvo (flash llena o fallos de escritura). Descarga y borra archivos.");
    return;
  }
  if (++b->desde_flush >= FLUSH_CADA_N) {
    b->desde_flush = 0;
    if (HOOK(b, arch_flush)) b->h->arch_flush(b->ctx, ARCH_TELEMETRIA);
  }
}

void banco_evento_wifi(banco_t *b) { b->reconexiones_wifi++; }

/* ---------------------------------------------------------------
   Barrido
   --------------------------------------------------------------- */
static void barrido_guardar(banco_t *b) {
  if (b->n_pts == 0 || !HOOK(b, arch_abrir) || !b->h->arch_abrir(b->ctx, ARCH_BARRIDO)) return;
  if (HOOK(b, arch_escribir)) {
    b->h->arch_escribir(b->ctx, ARCH_BARRIDO, ENC_BAR, sizeof ENC_BAR - 1);
    char l[220];
    /* el ambiente cambia lento: se usa la última lectura, vigente o no */
    bool amb = ambiente_ok(b, b->ahora) && b->rho > 0.1f;
    for (int i = 0; i < b->n_pts; i++) {
      float *p = b->pts[i];
      int len = snprintf(l, sizeof l, "%.0f,%.0f,%.3f,%.3f,%.1f,%.3f,%.4f,%.1f,%.1f,%.2f,%.2f,%.1f,%.0f,%.4f,%.3f\n",
                         p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9],
                         b->temp_c, b->hum_pct, b->pres_pa, b->rho, amb ? p[5] * RHO_ESTANDAR / b->rho : p[5]);
      b->h->arch_escribir(b->ctx, ARCH_BARRIDO, l, (size_t)len);
    }
  }
  if (HOOK(b, arch_cerrar)) b->h->arch_cerrar(b->ctx, ARCH_BARRIDO);
}

static void barrido_fin(banco_t *b, uint32_t ahora) {
  b->sw_on = false;
  barrido_guardar(b);
  if (b->sw_rec && b->grabando) { char m[160]; grabacion_detener(b, ahora, m, sizeof m); }
}

static void barrido_servicio(banco_t *b, uint32_t ahora) {
  if (!b->sw_on) return;
  uint32_t el = ahora - b->sw_t0;

  /* segunda mitad del escalón: se promedia (la primera deja estabilizar) */
  if (el >= b->sw_dwell / 2 && (ahora - b->t_sw) >= 50) {
    b->t_sw = ahora;
    const float v[9] = {b->rpm, b->v_bus, b->corriente, b->p_elec, b->empuje_n,
                        b->torque_nm, b->p_mec, b->efic, b->gf_w};
    for (int k = 0; k < 9; k++) b->sw_acc[k] += v[k];
    b->sw_n++;
  }
  if (el < b->sw_dwell) return;

  if (b->sw_n > 0 && b->n_pts < MAX_PTS) {
    b->pts[b->n_pts][0] = b->sw_cur;
    for (int k = 0; k < 9; k++) b->pts[b->n_pts][k + 1] = (float)(b->sw_acc[k] / b->sw_n);
    b->n_pts++;
  }
  b->sw_idx++;
  b->sw_cur += b->sw_step;
  if (b->sw_cur > b->sw_to + 0.001f) {
    b->thr_cmd = 0;
    b->armado = false;
    barrido_fin(b, ahora);
    set_aviso(b, "Barrido terminado: %d puntos guardados.", b->n_pts);
  } else {
    b->thr_cmd = b->sw_cur;
    b->sw_t0 = ahora;
    b->sw_n = 0;
    memset(b->sw_acc, 0, sizeof b->sw_acc);
  }
}

/* ---------------------------------------------------------------
   Motor y seguridad
   --------------------------------------------------------------- */
void banco_parar(banco_t *b, const char *motivo) {
  b->thr_cmd = b->thr_act = 0;
  b->armado = false;
  if (b->sw_on) {
    barrido_fin(b, b->ahora);
    set_aviso(b, "%s Puntos conservados: %d.", (motivo && *motivo) ? motivo : "Barrido abortado.", b->n_pts);
  } else if (motivo && *motivo) {
    set_aviso(b, "%s", motivo);
  }
}

int banco_esc_us(float pct) {
  if (!(pct > 0)) pct = 0;
  if (pct > 100) pct = 100;
  return ESC_MIN_US + (int)((ESC_MAX_US - ESC_MIN_US) * pct / 100.0f);
}

float banco_paso(banco_t *b, uint32_t ahora) {
  b->ahora = ahora;
  derivados(b);
  barrido_servicio(b, ahora);

  /* Rampa: sube con límite, baja de inmediato */
  if ((ahora - b->t_rampa) >= RAMPA_TICK_MS) {
    b->t_rampa = ahora;
    if (!b->armado) b->thr_cmd = b->thr_act = 0;
    else if (b->thr_cmd > b->thr_act) b->thr_act = fminf(b->thr_cmd, b->thr_act + RAMPA_PCT_POR_TICK);
    else b->thr_act = b->thr_cmd;
  }

  char m[160];
  bool ina = b->adc_ok;

  /* Sin lectura de V/I los limites no protegen: se detiene el motor */
  if (b->armado && b->thr_act > 0 && !ina) {
    if (!b->en_falla_adc) { b->en_falla_adc = true; b->t_falla_adc = ahora; }
    if ((ahora - b->t_falla_adc) > FALLA_ADC_MS)
      banco_parar(b, "FALLA DE SENSOR: sin lectura valida de voltaje o corriente. Motor detenido.");
  } else {
    b->en_falla_adc = false;
  }

  /* Sobrecorriente sostenida */
  if (b->armado && b->thr_act > 0 && b->cfg.imax > 0 && ina && b->corriente > b->cfg.imax) {
    if (!b->en_sobrecorriente) { b->en_sobrecorriente = true; b->t_sobrecorriente = ahora; }
    if ((ahora - b->t_sobrecorriente) > SOBRECORRIENTE_MS) {
      snprintf(m, sizeof m, "SOBRECORRIENTE: %.1f A supera el limite de %.1f A. Motor detenido.", b->corriente, b->cfg.imax);
      banco_parar(b, m);
    }
  } else {
    b->en_sobrecorriente = false;
  }

  /* Voltaje bajo sostenido bajo carga */
  if (b->armado && b->thr_act > SUBVOLTAJE_THR_MIN && b->cfg.vmin > 0 && ina && b->v_bus < b->cfg.vmin) {
    if (!b->en_subvoltaje) { b->en_subvoltaje = true; b->t_subvoltaje = ahora; }
    if ((ahora - b->t_subvoltaje) > SUBVOLTAJE_MS) {
      snprintf(m, sizeof m, "VOLTAJE BAJO: %.1f V bajo el minimo de %.1f V. Motor detenido.", b->v_bus, b->cfg.vmin);
      banco_parar(b, m);
    }
  } else {
    b->en_subvoltaje = false;
  }

  /* Failsafe: la página dejó de consultar */
  if (b->armado && (ahora - b->ultimo_contacto) > TIMEOUT_WEB_MS)
    banco_parar(b, "FAILSAFE: se perdio el contacto con la pagina, motor detenido y desarmado.");

  if (b->grabando && (ahora - b->t_muestra) >= MUESTREO_MS) {
    b->t_muestra = ahora;
    registrar_muestra(b, ahora);
  }
  /* Calibración del ESC: el motor está desarmado; la salida la decide el paso */
  if (b->esc_cal) {
    if ((ahora - b->ultimo_contacto) > TIMEOUT_WEB_MS) {
      b->esc_cal = 0;
      set_aviso(b, "Calibracion del ESC cancelada: se perdio el contacto con la pagina.");
    } else if ((ahora - b->t_esc_cal) > ESC_CAL_TIMEOUT_MS) {
      b->esc_cal = 0;
      set_aviso(b, "Calibracion del ESC cancelada por tiempo.");
    }
  }
  b->salida_pct = b->esc_cal == 1 ? 100.0f : (b->armado ? b->thr_act : 0.0f);
  return b->salida_pct;
}

void banco_pwm_medido(banco_t *b, float alto_us, float periodo_us) {
  b->pwm_alto_us = alto_us;
  b->pwm_periodo_us = periodo_us;
}

/* ---------------------------------------------------------------
   API web
   --------------------------------------------------------------- */
static bool arg_f(banco_arg_fn arg, void *c, const char *k, float *v) {
  const char *s = arg(c, k);
  if (!s || !*s) return false;
  char *fin;
  *v = strtof(s, &fin);
  return fin != s && !isnan(*v) && !isinf(*v);
}

static size_t http_monitor(banco_t *b, char *out, size_t n, uint32_t ahora) {
  float sw_pct = 0;
  if (b->sw_on && b->sw_tot > 0) {
    float frac = fminf(1.0f, (float)(ahora - b->sw_t0) / (float)b->sw_dwell);
    sw_pct = fminf(100.0f, (b->sw_idx + frac) / b->sw_tot * 100.0f);
  }
#define TF(x) ((x) ? "true" : "false")
  size_t len = 0;
  ap(out, n, &len,
     "{\"c1\":%.3f,\"c2\":%.3f,\"c3\":%.3f,\"empuje\":%.2f,\"torque\":%.4f,"
     "\"rpm\":%.0f,\"v\":%.2f,\"i\":%.2f,\"pe\":%.1f,\"pm\":%.1f,\"ef\":%.1f,\"gw\":%.2f,"
     "\"thr\":%.1f,\"thrCmd\":%.1f,\"thr_max\":%.0f,\"armado\":%s,"
     "\"r1\":%s,\"r2\":%s,\"r3\":%s,\"adc\":%s,\"v_ok\":%s,\"i_ok\":%s,\"sin_i\":%s,\"streaming\":%s,\"muestras\":%lu,"
     "\"sw\":%s,\"swThr\":%.0f,\"swN\":%d,\"swTot\":%d,\"swPct\":%.1f,\"amb\":%s,\"temp\":%.1f,\"hum\":%.1f,\"pres\":%.0f,\"rho\":%.3f,\"emp_norm\":%.2f,\"mv_v\":%.0f,\"mv_i\":%.0f,\"cero_i\":%.0f,\"esc_cal\":%d,\"esc_us\":%d,\"pwm_alto\":%.0f,\"pwm_per\":%.0f,\"aviso\":",
     b->kg[0], b->kg[1], b->kg[2], b->empuje_n, b->torque_nm,
     b->rpm, b->v_bus, b->corriente, b->p_elec, b->p_mec, b->efic, b->gf_w,
     b->thr_act, b->thr_cmd, THROTTLE_MAX_PCT, TF(b->armado),
     TF(celda_ok(b, 0, ahora)), TF(celda_ok(b, 1, ahora)), TF(celda_ok(b, 2, ahora)),
     TF(b->adc_ok), TF(b->v_ok), TF(b->i_ok), TF(b->cfg.sin_i), TF(b->grabando), b->muestras,
     TF(b->sw_on), b->sw_cur, b->sw_idx + 1, b->sw_tot, sw_pct,
     TF(ambiente_ok(b, ahora)), b->temp_c, b->hum_pct, b->pres_pa, b->rho, b->empuje_norm_n,
     b->mv_v_crudo, b->mv_i_crudo, b->cero_listo ? b->cero_mv : 0.0f,
     b->esc_cal, banco_esc_us(b->salida_pct), b->pwm_alto_us, b->pwm_periodo_us);
  ap_str(out, n, &len, b->aviso);
  ap(out, n, &len, "}");
  b->aviso[0] = 0;
  return len;
}

static size_t http_estado(banco_t *b, char *out, size_t n) {
  banco_info_t i = {0};
  if (HOOK(b, info)) b->h->info(b->ctx, &i);
  size_t len = 0;
  ap(out, n, &len, "{\"ip\":");
  ap_str(out, n, &len, i.ip ? i.ip : "");
  ap(out, n, &len, ",\"ssid\":");
  ap_str(out, n, &len, BANCO_SSID);
  ap(out, n, &len,
     ",\"wifi_ok\":%s,\"fs_ok\":%s,"
     "\"f1\":%.2f,\"f2\":%.2f,\"f3\":%.2f,\"thr_max\":%.0f,\"brazo\":%.2f,\"ppr\":%d,"
     "\"imax\":%.1f,\"vmin\":%.1f,\"inv\":%d,\"sin_i\":%d,\"kv\":%.4f,\"ki\":%.4f,"
     "\"libres_kb\":%lu,\"tel_bytes\":%lu,\"bar_bytes\":%lu}",
     TF(i.wifi_ok), TF(i.fs_ok),
     b->cfg.factor[0], b->cfg.factor[1], b->cfg.factor[2], THROTTLE_MAX_PCT, b->cfg.brazo_cm,
     b->cfg.ppr, b->cfg.imax, b->cfg.vmin, b->cfg.inv, b->cfg.sin_i, b->cfg.k_v, b->cfg.k_i,
     i.libres_bytes / 1024, i.tel_bytes, i.bar_bytes);
  return len;
}

static size_t http_cmd(banco_t *b, banco_arg_fn arg, void *c, char *out, size_t n, uint32_t ahora) {
  const char *op = arg(c, "op");
  char m[200] = "Comando desconocido.";
  bool ok = false;
  float v;
  if (!op) return resp(out, n, false, m);

  if (!strcmp(op, "arm")) {
    if (b->esc_cal) snprintf(m, sizeof m, "Termina o cancela la calibracion del ESC antes de armar.");
    else if (b->thr_act > 0) snprintf(m, sizeof m, "No se puede armar con el motor girando.");
    else { b->armado = true; b->thr_cmd = 0; ok = true; snprintf(m, sizeof m, "Motor ARMADO. Control habilitado."); }

  } else if (!strcmp(op, "esc_cal")) {
    const char *paso = arg(c, "paso");
    if (!paso) {
      snprintf(m, sizeof m, "Falta el paso.");
    } else if (!strcmp(paso, "max")) {
      if (b->armado || b->thr_act > 0 || b->sw_on) snprintf(m, sizeof m, "Desarma el motor antes de calibrar el ESC.");
      else {
        b->esc_cal = 1; b->t_esc_cal = ahora; ok = true;
        snprintf(m, sizeof m, "Pulso MAXIMO (%d us). Conecta ahora la bateria del ESC y espera sus tonos de maximo.", ESC_MAX_US);
      }
    } else if (!strcmp(paso, "min")) {
      if (b->esc_cal != 1) snprintf(m, sizeof m, "Primero envia el pulso maximo.");
      else {
        b->esc_cal = 2; b->t_esc_cal = ahora; ok = true;
        snprintf(m, sizeof m, "Pulso MINIMO (%d us). Espera los tonos de confirmacion del ESC.", ESC_MIN_US);
      }
    } else {
      b->esc_cal = 0; ok = true;
      snprintf(m, sizeof m, "Calibracion del ESC terminada. Pulso en minimo.");
    }

  } else if (!strcmp(op, "disarm")) {
    banco_parar(b, "");
    ok = true;
    snprintf(m, sizeof m, "Motor desarmado.");

  } else if (!strcmp(op, "thr")) {
    if (!b->armado) snprintf(m, sizeof m, "Arma el motor antes de mover el throttle.");
    else if (b->sw_on) snprintf(m, sizeof m, "Hay un barrido en curso: el control manual esta bloqueado.");
    else if (!arg_f(arg, c, "val", &v)) snprintf(m, sizeof m, "Valor de throttle invalido.");
    else { b->thr_cmd = fminf(fmaxf(v, 0.0f), THROTTLE_MAX_PCT); ok = true; m[0] = 0; }

  } else if (!strcmp(op, "estop")) {
    banco_parar(b, "");
    b->aviso[0] = 0;
    ok = true;
    snprintf(m, sizeof m, "PARO: motor a 0 y desarmado.");

  } else if (!strcmp(op, "start")) {
    if (b->grabando) snprintf(m, sizeof m, "Ya hay una grabacion en curso.");
    else ok = grabacion_iniciar(b, ahora, m, sizeof m);

  } else if (!strcmp(op, "stop")) {
    if (b->grabando) { grabacion_detener(b, ahora, m, sizeof m); ok = true; }
    else snprintf(m, sizeof m, "No hay grabacion en curso.");

  } else if (!strcmp(op, "tarar")) {
    const char *cs = arg(c, "celda");
    int celda = cs ? atoi(cs) : 0;
    if (b->thr_act > 0) snprintf(m, sizeof m, "Deten el motor antes de tarar.");
    else if (celda < 0 || celda > NCELDAS) snprintf(m, sizeof m, "Celda invalida.");
    else if (!banco_tarar(b, celda)) snprintf(m, sizeof m, "La celda no responde: revisa el cableado.");
    else { ok = true; celda ? snprintf(m, sizeof m, "Tara aplicada a C%d", celda) : snprintf(m, sizeof m, "Tara aplicada a las 3 celdas."); }

  } else if (!strcmp(op, "borrar")) {
    const char *f = arg(c, "f");
    int id = (f && !strcmp(f, "bar")) ? ARCH_BARRIDO : ARCH_TELEMETRIA;
    if (id == ARCH_TELEMETRIA && b->grabando) snprintf(m, sizeof m, "Deten la grabacion antes de borrar.");
    else if (!HOOK(b, arch_borrar) || !b->h->arch_borrar(b->ctx, id)) snprintf(m, sizeof m, "El archivo no existe o no se pudo borrar.");
    else { ok = true; snprintf(m, sizeof m, "Archivo borrado."); }
  }
  return resp(out, n, ok, m);
}

static size_t http_barrido(banco_t *b, banco_arg_fn arg, void *c, char *out, size_t n, uint32_t ahora) {
  const char *op = arg(c, "op");
  char m[200] = "Operacion no valida.";
  bool ok = false;

  if (op && !strcmp(op, "stop")) {
    if (b->sw_on) {
      b->thr_cmd = 0;
      barrido_fin(b, ahora);
      ok = true;
      snprintf(m, sizeof m, "Barrido detenido. Puntos conservados: %d.", b->n_pts);
    } else {
      snprintf(m, sizeof m, "No hay barrido en curso.");
    }
  } else if (op && !strcmp(op, "start")) {
    float a, z, s, d;
    bool args = arg_f(arg, c, "from", &a) && arg_f(arg, c, "to", &z) && arg_f(arg, c, "step", &s) && arg_f(arg, c, "dwell", &d);
    if (!b->armado) snprintf(m, sizeof m, "Arma el motor antes de iniciar el barrido.");
    else if (b->sw_on) snprintf(m, sizeof m, "Ya hay un barrido en curso.");
    else if (!args || s < 1.0f || a < 0 || z < a) snprintf(m, sizeof m, "Parametros invalidos: desde <= hasta y paso >= 1.");
    else if (z > THROTTLE_MAX_PCT) snprintf(m, sizeof m, "El maximo permitido es %.0f %%.", THROTTLE_MAX_PCT);
    else if (d < BARRIDO_DWELL_MIN_S || d > BARRIDO_DWELL_MAX_S) snprintf(m, sizeof m, "El tiempo por escalon debe estar entre 4 y 60 s.");
    else {
      int tot = (int)floorf((z - a) / s + 1e-4f) + 1;
      if (tot > MAX_PTS) {
        snprintf(m, sizeof m, "Demasiados escalones (maximo %d).", MAX_PTS);
      } else {
        b->sw_to = z; b->sw_step = s; b->sw_dwell = (uint32_t)(d * 1000.0f);
        b->sw_tot = tot; b->sw_idx = 0; b->sw_cur = a; b->n_pts = 0; b->sw_n = 0;
        memset(b->sw_acc, 0, sizeof b->sw_acc);
        const char *r = arg(c, "rec");
        b->sw_rec = r && !strcmp(r, "1");
        if (b->sw_rec && !b->grabando) { char t[160]; if (!grabacion_iniciar(b, ahora, t, sizeof t)) b->sw_rec = false; }
        b->sw_on = true;
        b->sw_t0 = ahora;
        b->t_sw = ahora - 50;
        b->thr_cmd = b->sw_cur;
        ok = true;
        snprintf(m, sizeof m, "Barrido iniciado: %d escalones.", tot);
      }
    }
  }
  return resp(out, n, ok, m);
}

static size_t http_resultados(banco_t *b, char *out, size_t n) {
  size_t len = 0;
  ap(out, n, &len, "{\"on\":%s,\"n\":%d,\"pts\":[", TF(b->sw_on), b->n_pts);
  for (int i = 0; i < b->n_pts; i++) {
    float *p = b->pts[i];
    ap(out, n, &len, "%s[%.0f,%.0f,%.3f,%.3f,%.1f,%.3f,%.4f,%.1f,%.1f,%.2f]", i ? "," : "",
       p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9]);
  }
  ap(out, n, &len, "]}");
  return len;
}

static size_t http_config(banco_t *b, banco_arg_fn arg, void *c, char *out, size_t n) {
  banco_cfg_t nc = b->cfg;
  const char *err = NULL;
  float v;
  if (arg_f(arg, c, "brazo", &v)) { if (v > 0.1f && v < 200.0f) nc.brazo_cm = v; else err = "Brazo fuera de rango (0.1 a 200 cm)."; }
  if (arg_f(arg, c, "ppr", &v))   { if (v >= 1 && v <= 64) nc.ppr = (int)v; else err = "Pulsos por vuelta fuera de rango (1 a 64)."; }
  if (arg_f(arg, c, "kv", &v))    { if (v > 0.5f && v < 1.5f) nc.k_v = v; else err = "Ajuste de voltaje fuera de rango (0.5 a 1.5)."; }
  if (arg_f(arg, c, "ki", &v))    { if (v > 0.5f && v < 1.5f) nc.k_i = v; else err = "Ajuste de corriente fuera de rango (0.5 a 1.5)."; }
  if (arg_f(arg, c, "imax", &v))  { if (v >= 0 && v <= 200) nc.imax = v; else err = "Corriente maxima fuera de rango (0 a 200 A)."; }
  if (arg_f(arg, c, "vmin", &v))  { if (v >= 0 && v <= 40) nc.vmin = v; else err = "Voltaje minimo fuera de rango (0 a 40 V)."; }
  if (arg_f(arg, c, "inv", &v))   nc.inv = v != 0;
  if (arg_f(arg, c, "sin_i", &v)) nc.sin_i = v != 0;
  if (err) return resp(out, n, false, err);   /* todo o nada */
  b->cfg = nc;
  if (HOOK(b, cfg_guardar)) b->h->cfg_guardar(b->ctx, &b->cfg);
  return resp(out, n, true, "Configuracion guardada.");
}

static size_t http_calibrar(banco_t *b, banco_arg_fn arg, void *c, char *out, size_t n) {
  float cf, peso;
  char m[160];
  if (!arg_f(arg, c, "celda", &cf) || !arg_f(arg, c, "peso", &peso))
    return resp(out, n, false, "Faltan parametros celda o peso.");
  int celda = (int)cf;
  if (celda < 1 || celda > NCELDAS || !(peso > 0))
    return resp(out, n, false, "Parametros invalidos: celda debe ser 1, 2 o 3, y el peso mayor a 0.");
  if (b->thr_act > 0) return resp(out, n, false, "Deten el motor antes de calibrar.");
  int i = celda - 1;
  double raw;
  if (!HOOK(b, hx_promedio) || !b->h->hx_promedio(b->ctx, i, CALIB_MUESTRAS, &raw)) {
    snprintf(m, sizeof m, "Celda %d no responde. Revisa el cableado.", celda);
    return resp(out, n, false, m);
  }
  float f = (float)((raw - b->offset[i]) / peso);
  if (fabsf(f) < 1.0f) return resp(out, n, false, "Lectura 0: revisa que la masa este puesta y que hayas tarado antes.");
  b->cfg.factor[i] = f;
  b->ultimo_kg[i] = 0;
  b->rechazos[i] = 0;
  if (HOOK(b, cfg_guardar)) b->h->cfg_guardar(b->ctx, &b->cfg);
  size_t len = 0;
  ap(out, n, &len, "{\"ok\":true,\"factor\":%.3f,\"mensaje\":\"Celda %d calibrada. Nuevo factor: %.2f\"}", f, celda, f);
  return len;
}

static const char *sin_args(void *c, const char *k) { (void)c; (void)k; return NULL; }

size_t banco_http(banco_t *b, const char *ruta, banco_arg_fn arg, void *actx, char *out, size_t n, uint32_t ahora) {
  if (!ruta || !out || n < 64) return 0;
  if (!arg) arg = sin_args;
  b->ahora = ahora;
  out[0] = 0;
  if (!strcmp(ruta, "/monitor"))    { b->ultimo_contacto = ahora; return http_monitor(b, out, n, ahora); }
  if (!strcmp(ruta, "/estado"))     { b->ultimo_contacto = ahora; return http_estado(b, out, n); }
  if (!strcmp(ruta, "/cmd"))        return http_cmd(b, arg, actx, out, n, ahora);
  if (!strcmp(ruta, "/barrido"))    return http_barrido(b, arg, actx, out, n, ahora);
  if (!strcmp(ruta, "/resultados")) return http_resultados(b, out, n);
  if (!strcmp(ruta, "/config"))     return http_config(b, arg, actx, out, n);
  if (!strcmp(ruta, "/calibrar"))   return http_calibrar(b, arg, actx, out, n);
  return 0;
}

bool banco_descarga_permitida(const banco_t *b, int id) {
  return !(id == ARCH_TELEMETRIA && b->grabando);
}
