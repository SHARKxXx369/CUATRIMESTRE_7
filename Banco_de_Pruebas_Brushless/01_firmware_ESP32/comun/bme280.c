/*
  bme280.c — fórmulas de compensación en punto flotante de la hoja de datos de Bosch.
*/
#include "bme280.h"

#define U16(p) ((uint16_t)((p)[0] | ((p)[1] << 8)))
#define S16(p) ((int16_t)U16(p))

void bme280_cal(bme280_cal_t *c, const uint8_t *a, const uint8_t *b) {
  c->T1 = U16(a);      c->T2 = S16(a + 2);  c->T3 = S16(a + 4);
  c->P1 = U16(a + 6);  c->P2 = S16(a + 8);  c->P3 = S16(a + 10);
  c->P4 = S16(a + 12); c->P5 = S16(a + 14); c->P6 = S16(a + 16);
  c->P7 = S16(a + 18); c->P8 = S16(a + 20); c->P9 = S16(a + 22);
  c->H1 = a[25];
  c->H2 = S16(b);
  c->H3 = b[2];
  c->H4 = (int16_t)(((int8_t)b[3] * 16) | (b[4] & 0x0F));
  c->H5 = (int16_t)(((int8_t)b[5] * 16) | (b[4] >> 4));
  c->H6 = (int8_t)b[6];
}

void bme280_compensar(const bme280_cal_t *c, const uint8_t *d, float *temp_c, float *hum_pct, float *pres_pa) {
  double adc_p = ((uint32_t)d[0] << 12) | ((uint32_t)d[1] << 4) | (d[2] >> 4);
  double adc_t = ((uint32_t)d[3] << 12) | ((uint32_t)d[4] << 4) | (d[5] >> 4);
  double adc_h = ((uint32_t)d[6] << 8) | d[7];

  double v1 = (adc_t / 16384.0 - c->T1 / 1024.0) * c->T2;
  double v2 = adc_t / 131072.0 - c->T1 / 8192.0;
  v2 = v2 * v2 * c->T3;
  double t_fine = v1 + v2;
  *temp_c = (float)(t_fine / 5120.0);

  v1 = t_fine / 2.0 - 64000.0;
  v2 = v1 * v1 * c->P6 / 32768.0;
  v2 += v1 * c->P5 * 2.0;
  v2 = v2 / 4.0 + c->P4 * 65536.0;
  v1 = (c->P3 * v1 * v1 / 524288.0 + c->P2 * v1) / 524288.0;
  v1 = (1.0 + v1 / 32768.0) * c->P1;
  if (v1 == 0.0) {
    *pres_pa = 0;
  } else {
    double p = (1048576.0 - adc_p - v2 / 4096.0) * 6250.0 / v1;
    v1 = c->P9 * p * p / 2147483648.0;
    v2 = p * c->P8 / 32768.0;
    *pres_pa = (float)(p + (v1 + v2 + c->P7) / 16.0);
  }

  double h = t_fine - 76800.0;
  h = (adc_h - (c->H4 * 64.0 + c->H5 / 16384.0 * h)) *
      (c->H2 / 65536.0 * (1.0 + c->H6 / 67108864.0 * h * (1.0 + c->H3 / 67108864.0 * h)));
  h *= 1.0 - c->H1 * h / 524288.0;
  *hum_pct = (float)(h > 100.0 ? 100.0 : (h < 0.0 ? 0.0 : h));
}
