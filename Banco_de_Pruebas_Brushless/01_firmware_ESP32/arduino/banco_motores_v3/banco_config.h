/*
  banco_config.h — constantes del banco (pines, límites, tiempos).
  Común a Arduino, ESP-IDF y SITL. Cambia aquí y se aplica a todo.
*/
#ifndef BANCO_CONFIG_H
#define BANCO_CONFIG_H

/* ---------- Red ---------- */
#define BANCO_SSID        "BANCO_MOTORES"
#define BANCO_PASSWORD    "CAMBIA_ESTA_CLAVE"   /* mínimo 8 caracteres; cámbiala */
#define BANCO_CANAL_WIFI  6

/* ---------- Pines (ESP32-S3-DevKitC-1; libres de USB, flash y PSRAM) ---------- */
#define NCELDAS 3                          /* C1 empuje, C2 torque A, C3 torque B */
#define PINES_DOUT {4, 6, 15}
#define PINES_SCK  {5, 7, 16}            /* un SCK propio por celda */
#define PIN_SDA 8
#define PIN_SCL 9
#define PIN_ESC 17                         /* PWM 50 Hz al ESC */
#define PIN_RPM 18                         /* TCRT5000 (IR reflectivo), salida DO a 3.3 V */

/* ---------- Voltaje y corriente por ADC (módulo divisor FZ0430 + ACS758LCB-100B) ---------- */
#define PIN_ADC_VOLT 10                    /* ADC1: el ADC2 falla con WiFi */
#define PIN_ADC_CORR 3                     /* GPIO 1 dio lecturas falsas (empujaba voltaje) */
#define VBAT_RELACION 0.125f               /* FZ0430 + 10 k de S a GND */
#define VBAT_MV_MIN 100.0f                 /* < 0.8 V de batería: divisor desconectado o sin batería */
#define VBAT_MV_MAX 3100.0f                /* ADC saturado: la lectura ya no es válida */
#define ACS_MV_POR_A 13.2f                 /* 100B a 3.3 V, sin divisor: 20 mV/A x 3.3/5 (ratiométrico) */
#define ACS_CERO_MV 1650.0f                /* VCC/2 = 3.3 V / 2 */
#define ACS_CERO_TOL_MV 250.0f             /* cero fuera de esto = sensor mal conectado */
#define ACS_MV_MIN 150.0f
#define ACS_MV_MAX 3050.0f                 /* +100 A = 2.97 V; arriba el ADC satura */
#define ACS_FILTRO 0.1f                    /* suavizado por lectura (tau ~0.25 s) */
#define ACS_CERO_FILTRO 0.02f
#define ADC_PERIODO_MS 25
#define ADC_MUESTRAS 32

/* ---------- BME280 (mismo bus I2C) ---------- */
#define BME_ADDR_0 0x76
#define BME_ADDR_1 0x77
#define BME_PERIODO_MS 1000
#define AMBIENTE_TIMEOUT_MS 5000
#define RHO_ESTANDAR 1.225f                /* kg/m3, ISA a nivel del mar */

/* ---------- ESC y seguridad ---------- */
#define ESC_MIN_US 1000
#define ESC_MAX_US 2000
#define ESC_CAL_TIMEOUT_MS 120000UL         /* la calibración del ESC se cancela sola a los 2 min */
#define THROTTLE_MAX_PCT 50.0f             /* súbelo con cuidado */
#define RAMPA_PCT_POR_TICK 2.0f            /* cada 100 ms => 20 %/s */
#define RAMPA_TICK_MS 100
#define TIMEOUT_WEB_MS 3000                /* sin contacto con la página => paro */
#define SOBRECORRIENTE_MS 300
#define FALLA_ADC_MS 300                   /* sin V/I validos con motor en marcha => paro */
#define SUBVOLTAJE_MS 500
#define SUBVOLTAJE_THR_MIN 5.0f            /* solo vigila bajo carga */

/* ---------- Celdas ---------- */
#define SALTO_MAX_KG 5.0f                  /* filtro de picos */
#define RECHAZOS_MAX 3
#define UMBRAL_CORTE_MS 500
#define TARA_MUESTRAS 10
#define CALIB_MUESTRAS 10
#define FACTORES_DEFECTO {-22822.33f, -22378.17f, -22674.34f}

/* ---------- RPM ---------- */
#define RPM_PERIODO_MS 250
#define RPM_TIMEOUT_US 500000UL            /* sin pulsos 0.5 s => 0 RPM */
#define RPM_ANTIRREBOTE_US 200

/* ---------- Grabación y barrido ---------- */
#define MUESTREO_MS 50                     /* 20 líneas/s en el CSV */
#define FLUSH_CADA_N 10
#define ESPACIO_MINIMO_BYTES (100UL * 1024UL)
#define MAX_PTS 64
#define BARRIDO_DWELL_MIN_S 4.0f
#define BARRIDO_DWELL_MAX_S 60.0f

/* ---------- Valores por defecto de la configuración ---------- */
#define BRAZO_CM_DEFECTO 2.27f             /* eje del motor a cada celda de torque en "Ensamble Banco" (22.7 mm) */
#define PPR_DEFECTO 1
#define IMAX_DEFECTO 30.0f
#define VMIN_DEFECTO 0.0f

#define G_ACEL 9.80665f

#endif
