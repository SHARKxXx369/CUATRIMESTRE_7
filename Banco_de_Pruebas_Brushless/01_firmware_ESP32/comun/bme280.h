/*
  bme280.h — compensación del BME280 (C puro). La plataforma solo lee registros por I2C.
*/
#ifndef BME280_H
#define BME280_H
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BME280_ID 0x60             /* registro 0xD0; un BMP280 responde 0x58 y no mide humedad */
#define BME280_LEN_CAL1 26         /* desde 0x88 */
#define BME280_LEN_CAL2 7          /* desde 0xE1 */
#define BME280_LEN_DATOS 8         /* desde 0xF7 */

typedef struct {
  uint16_t T1, P1;
  int16_t  T2, T3, P2, P3, P4, P5, P6, P7, P8, P9, H2, H4, H5;
  uint8_t  H1, H3;
  int8_t   H6;
} bme280_cal_t;

void bme280_cal(bme280_cal_t *c, const uint8_t *cal1, const uint8_t *cal2);
void bme280_compensar(const bme280_cal_t *c, const uint8_t *datos, float *temp_c, float *hum_pct, float *pres_pa);

#ifdef __cplusplus
}
#endif
#endif
