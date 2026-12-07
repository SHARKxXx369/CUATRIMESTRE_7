/*
  sitl.h — Software-In-The-Loop del banco.
  Simula la planta (motor + hélice + batería + celdas + divisor FZ0430 + ACS758 + TCRT5000)
  y conecta sus lecturas crudas al MISMO banco_core.c que corre en la ESP32.
  El tiempo es virtual (1 ms por paso), así 60 s de prueba tardan milisegundos.
*/
#ifndef SITL_H
#define SITL_H
#include "banco_core.h"

#ifdef _WIN32
#define SITL_API __declspec(dllexport)
#else
#define SITL_API
#endif

typedef struct {
  /* motor (estado verdadero) */
  float rpm, thr_aplicado;
  float empuje_n, torque_nm, v, i;
  double fase;                 /* vueltas acumuladas, para generar pulsos */
  uint32_t pulsos, t_pulso_us;

  /* parámetros físicos */
  float v_bateria, r_interna;  /* V, ohm */
  float factor_real[NCELDAS];  /* cuentas/kg reales de cada celda */
  double offset_real[NCELDAS]; /* cero eléctrico de cada HX711 */
  float precarga_kg[NCELDAS];  /* peso del montaje sobre cada celda */
  float masa_cal_kg[NCELDAS];  /* masa de calibración colgada */
  float ruido_cuentas;
  float brazo_m;               /* geometría real de las celdas de torque */

  /* fallas inyectables */
  bool  celda_muerta[NCELDAS];
  float pico_kg[NCELDAS];      /* se suma en la siguiente muestra y se borra */
  float escalon_kg[NCELDAS];   /* carga extra permanente */
  float i_extra;               /* A extra (simula atasco) */
  bool  adc_muerto;
  bool  acs_invertido;        /* cable pasado al revés */
  float adc_cero_error_mv;     /* desviación del cero del ACS758 */
  bool  volt_desconectado;     /* divisor de voltaje sin conectar */
  bool  bme_muerto;

  /* ambiente (Querétaro, ~1800 m) */
  float temp_c, hum_pct, pres_pa;

  /* archivos en RAM */
  char  *arch[2];
  size_t arch_len[2], arch_cap_total;
  bool   arch_abierto[2];
  int    cfg_guardados;
  banco_cfg_t cfg_nvs;

  uint32_t t_ms;               /* reloj virtual */
  uint32_t t_hx, t_adc, t_bme;
  float esc_us;
} planta_t;

typedef struct {
  planta_t p;
  banco_t  b;
  char resp[8192];
} sitl_t;

SITL_API sitl_t *sitl_crear(void);
SITL_API void   sitl_destruir(sitl_t *s);
SITL_API void   sitl_paso(sitl_t *s, int ms);                 /* avanza ms de tiempo virtual */
SITL_API const char *sitl_http(sitl_t *s, const char *ruta, const char *query);
SITL_API const char *sitl_archivo(sitl_t *s, int id);         /* contenido del CSV */
SITL_API planta_t *sitl_planta(sitl_t *s);
SITL_API banco_t  *sitl_banco(sitl_t *s);

/* valores estacionarios de la planta para un throttle dado (para comparar) */
void planta_estacionario(const planta_t *p, float thr, float *rpm, float *emp_n, float *tq_nm, float *v, float *i);

#endif
