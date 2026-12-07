/*
  banco_core.h — lógica del banco SIN hardware (C puro).

  La plataforma (Arduino, ESP-IDF o SITL) solo hace tres cosas:
    1. Entrega lecturas crudas:  banco_hx(), banco_adc(), banco_rpm()
    2. Llama banco_paso() en cada vuelta y escribe el throttle devuelto al ESC
    3. Pasa las peticiones web a banco_http() y envía el JSON que regresa
  Todo lo demás (seguridad, rampa, barrido, cálculos, JSON, CSV) vive aquí,
  por eso el SITL prueba exactamente el mismo código que corre en la placa.
*/
#ifndef BANCO_CORE_H
#define BANCO_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "banco_config.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { ARCH_TELEMETRIA = 0, ARCH_BARRIDO = 1 };

typedef struct {
  float brazo_cm;
  int   ppr;
  float k_v, k_i;     /* ajuste contra multímetro (1 = sin ajuste) */
  float imax;         /* A, 0 = sin límite */
  float vmin;         /* V, 0 = sin límite */
  int   inv;          /* 1 = invierte el signo del torque */
  int   sin_i;        /* 1 = sin sensor de corriente (solo pruebas sin hélice) */
  float factor[NCELDAS];
} banco_cfg_t;

typedef struct {
  const char *ip;
  bool  wifi_ok;
  bool  fs_ok;
  unsigned long libres_bytes;
  unsigned long tel_bytes;
  unsigned long bar_bytes;
} banco_info_t;

/* Funciones que da la plataforma. Cualquiera puede ser NULL. */
typedef struct {
  bool (*hx_promedio)(void *ctx, int celda, int n, double *raw);   /* bloqueante */
  bool (*arch_abrir)(void *ctx, int id);                           /* abre para escribir (trunca) */
  bool (*arch_escribir)(void *ctx, int id, const char *s, size_t n);
  void (*arch_flush)(void *ctx, int id);
  void (*arch_cerrar)(void *ctx, int id);
  bool (*arch_borrar)(void *ctx, int id);
  void (*cfg_guardar)(void *ctx, const banco_cfg_t *cfg);
  void (*info)(void *ctx, banco_info_t *out);
} banco_hooks_t;

/* Devuelve el valor del argumento de la URL o NULL si no viene. */
typedef const char *(*banco_arg_fn)(void *actx, const char *clave);

typedef struct {
  banco_cfg_t cfg;
  const banco_hooks_t *h;
  void *ctx;

  /* celdas */
  double offset[NCELDAS];
  float kg[NCELDAS], ultimo_kg[NCELDAS];
  int   rechazos[NCELDAS];
  uint32_t ultima_fresca[NCELDAS];
  bool  gap[NCELDAS];
  unsigned cortes[NCELDAS];

  /* eléctrico / rpm */
  bool  adc_ok, v_ok, i_ok, cero_listo;   /* adc_ok = v_ok && i_ok */
  int   cero_n;               /* lecturas usadas para el cero */
  float cero_mv, i_firmada;   /* corriente con signo, ya suavizada */
  float mv_v_crudo, mv_i_crudo;   /* última lectura del ADC, para diagnóstico */
  float v_bus, corriente, rpm;
  uint32_t pulsos_prev, t_pulso_prev_us, t_rpm_us;
  bool  rpm_iniciado;

  /* ambiente (BME280): informativo, nunca detiene el motor */
  float temp_c, hum_pct, pres_pa, rho;
  uint32_t t_ambiente;
  bool  ambiente_visto;

  /* derivados */
  float empuje_n, empuje_norm_n, torque_nm, p_elec, p_mec, efic, gf_w;

  /* motor */
  float thr_cmd, thr_act;
  bool  armado;
  uint32_t t_rampa, ultimo_contacto, t_sobrecorriente, t_subvoltaje;
  bool  en_sobrecorriente, en_subvoltaje, en_falla_adc;
  uint32_t t_falla_adc;

  /* grabación */
  bool  grabando;
  uint32_t t_inicio, t_muestra;
  unsigned long muestras;
  int   desde_flush, errores_escritura;
  unsigned reconexiones_wifi;

  /* barrido */
  bool  sw_on, sw_rec;
  float sw_to, sw_step, sw_cur;
  uint32_t sw_dwell, sw_t0, t_sw;
  int   sw_idx, sw_tot, sw_n, n_pts;
  double sw_acc[9];
  float pts[MAX_PTS][10];  /* thr, rpm, V, I, Pe, empuje N, torque, Pm, efic, gf/W */

  /* calibración del rango del ESC: 0 inactiva, 1 pulso máximo, 2 pulso mínimo */
  int   esc_cal;
  uint32_t t_esc_cal;
  float salida_pct;                /* lo último que banco_paso mandó al ESC */
  float pwm_alto_us, pwm_periodo_us;   /* PWM medido en el propio pin (0 = no disponible) */

  uint32_t ahora;       /* último tiempo visto (ms) */
  char aviso[200];
} banco_t;

void banco_cfg_defecto(banco_cfg_t *c);
void banco_init(banco_t *b, const banco_hooks_t *h, void *ctx, const banco_cfg_t *cfg, uint32_t ahora_ms);

/* Lecturas crudas */
void banco_hx(banco_t *b, int celda, bool listo, int32_t raw, uint32_t ahora_ms);
void banco_adc(banco_t *b, bool ok, float mv_bat, float mv_corr);
void banco_rpm(banco_t *b, uint32_t pulsos, uint32_t t_ultimo_pulso_us, uint32_t ahora_us);
void banco_ambiente(banco_t *b, float temp_c, float hum_pct, float pres_pa, uint32_t ahora_ms);
bool banco_tarar(banco_t *b, int celda);   /* 0 = todas; usa hx_promedio */
void banco_evento_wifi(banco_t *b);        /* el AP se reinició */

/* Un ciclo de control. Devuelve el throttle (%) que se debe aplicar al ESC. */
float banco_paso(banco_t *b, uint32_t ahora_ms);
/* La plataforma informa el PWM que mide en el pin del ESC (revisión de la señal). */
void  banco_pwm_medido(banco_t *b, float alto_us, float periodo_us);
void  banco_parar(banco_t *b, const char *motivo);
int   banco_esc_us(float pct);

/* Atiende /monitor /estado /cmd /barrido /resultados /config /calibrar.
   Escribe JSON en out y devuelve su longitud; 0 = ruta desconocida. */
size_t banco_http(banco_t *b, const char *ruta, banco_arg_fn arg, void *actx,
                  char *out, size_t n, uint32_t ahora_ms);

/* true si /descargar?f=<id> se puede servir ahora. */
bool banco_descarga_permitida(const banco_t *b, int id);

#ifdef __cplusplus
}
#endif
#endif
