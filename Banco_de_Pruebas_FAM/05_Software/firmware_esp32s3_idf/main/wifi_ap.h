/*
 * Wi-Fi: la ESP32-S3 crea su propia red (punto de acceso, sin router).
 * En modo simulador (BANCO_WIFI_SIMULADOR) se conecta a la red de Wokwi.
 */
#pragma once

#include <stddef.h>
#include "esp_err.h"

esp_err_t wifi_ap_iniciar(void);

/* Nombre de la red en uso. */
const char *wifi_ap_ssid(void);

/* Dispositivos conectados en este momento. */
int wifi_ap_clientes(void);

/* IP de la placa dentro de su red (normalmente 192.168.4.1). */
void wifi_ap_ip(char *texto, size_t len);
