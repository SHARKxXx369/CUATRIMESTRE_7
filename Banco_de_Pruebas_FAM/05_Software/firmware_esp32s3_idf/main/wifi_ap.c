#include "wifi_ap.h"

#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"

static const char *TAG = "wifi";

static esp_netif_t *s_netif;

#if CONFIG_BANCO_WIFI_SIMULADOR

/* ---------- Modo simulador: cliente de la red Wokwi-GUEST ---------- */

#define SSID_SIMULADOR  "Wokwi-GUEST"
#define CANAL_SIMULADOR 6       /* fijarlo acelera la conexión en Wokwi */

static volatile bool s_conectado;

static void manejar_evento(void *arg, esp_event_base_t base, int32_t id, void *datos)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        s_conectado = false;
        ESP_LOGW(TAG, "Desconectado de %s, reintentando...", SSID_SIMULADOR);
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = datos;
        s_conectado = true;
        ESP_LOGI(TAG, "SIMULADOR: conectado a %s con IP " IPSTR, SSID_SIMULADOR, IP2STR(&e->ip_info.ip));
    }
}

esp_err_t wifi_ap_iniciar(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_netif = esp_netif_create_default_wifi_sta();

    const wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                        manejar_evento, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                        manejar_evento, NULL, NULL));

    wifi_config_t config = {
        .sta = {
            .ssid = SSID_SIMULADOR,
            .channel = CANAL_SIMULADOR,
            .threshold.authmode = WIFI_AUTH_OPEN,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &config));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGW(TAG, "MODO SIMULADOR: firmware solo para Wokwi, no cargar en la placa real");
    return ESP_OK;
}

const char *wifi_ap_ssid(void)
{
    return SSID_SIMULADOR;
}

int wifi_ap_clientes(void)
{
    return s_conectado ? 1 : 0;
}

#else

/* ---------- Placa real: punto de acceso ---------- */

static void manejar_evento(void *arg, esp_event_base_t base, int32_t id, void *datos)
{
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        const wifi_event_ap_staconnected_t *e = datos;
        ESP_LOGI(TAG, "Dispositivo conectado " MACSTR, MAC2STR(e->mac));
    } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        const wifi_event_ap_stadisconnected_t *e = datos;
        ESP_LOGI(TAG, "Dispositivo desconectado " MACSTR, MAC2STR(e->mac));
    }
}

esp_err_t wifi_ap_iniciar(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_netif = esp_netif_create_default_wifi_ap();

    const wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                        manejar_evento, NULL, NULL));

    wifi_config_t config = {
        .ap = {
            .ssid = CONFIG_BANCO_WIFI_SSID,
            .ssid_len = strlen(CONFIG_BANCO_WIFI_SSID),
            .password = CONFIG_BANCO_WIFI_PASSWORD,
            .channel = CONFIG_BANCO_WIFI_CANAL,
            .max_connection = CONFIG_BANCO_WIFI_MAX_CLIENTES,
            .authmode = WIFI_AUTH_WPA2_PSK,
        },
    };
    if (strlen(CONFIG_BANCO_WIFI_PASSWORD) == 0) {
        config.ap.authmode = WIFI_AUTH_OPEN;
    } else if (strlen(CONFIG_BANCO_WIFI_PASSWORD) < 8) {
        ESP_LOGE(TAG, "La contraseña Wi-Fi debe tener al menos 8 caracteres");
        return ESP_ERR_INVALID_ARG;
    }

    /* La configuración vive en el firmware (menuconfig), no en NVS. */
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &config));
    ESP_ERROR_CHECK(esp_wifi_start());

    /* Sin ahorro de energía (latencia estable) y potencia limitada para
     * reducir picos de corriente; la unidad de la API es 0.25 dBm. */
    esp_wifi_set_ps(WIFI_PS_NONE);
    esp_wifi_set_max_tx_power(CONFIG_BANCO_WIFI_POTENCIA_DBM * 4);

    char ip[16];
    wifi_ap_ip(ip, sizeof(ip));
    ESP_LOGI(TAG, "Red \"%s\" lista, canal %d. Abrir http://%s", CONFIG_BANCO_WIFI_SSID,
             CONFIG_BANCO_WIFI_CANAL, ip);
    return ESP_OK;
}

const char *wifi_ap_ssid(void)
{
    return CONFIG_BANCO_WIFI_SSID;
}

int wifi_ap_clientes(void)
{
    wifi_sta_list_t lista;
    return esp_wifi_ap_get_sta_list(&lista) == ESP_OK ? lista.num : 0;
}

#endif

void wifi_ap_ip(char *texto, size_t len)
{
    esp_netif_ip_info_t info = {0};
    if (s_netif) {
        esp_netif_get_ip_info(s_netif, &info);
    }
    snprintf(texto, len, IPSTR, IP2STR(&info.ip));
}
