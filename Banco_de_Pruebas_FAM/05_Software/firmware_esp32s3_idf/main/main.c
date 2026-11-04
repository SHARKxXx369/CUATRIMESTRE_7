/*
 * Banco de pruebas de empuje - ESP32-S3
 *
 * Lee 3 celdas de carga (HX711), graba los ensayos en la flash interna y
 * ofrece una interfaz web por Wi-Fi (la placa crea su propia red).
 * Ver CODIGO.md y GUIA_DE_USO.md.
 */
#include "esp_app_desc.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "celdas.h"
#include "registro.h"
#include "servidor_web.h"
#include "wifi_ap.h"
#if CONFIG_BANCO_AUTOPRUEBA
#include "autoprueba.h"
#endif

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "Banco de empuje v%s", esp_app_get_description()->version);

    /* NVS guarda los factores de calibración y el contador de ensayos.
     * Solo se borra si cambió el formato (actualización de ESP-IDF). */
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS con formato distinto: se borra (se pierde la calibracion)");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* Sin flash de datos el banco sigue sirviendo como monitor en vivo. */
    if (registro_iniciar() != ESP_OK) {
        ESP_LOGE(TAG, "Grabacion no disponible");
    }

    ESP_ERROR_CHECK(celdas_iniciar(registro_agregar_muestra));
    ESP_ERROR_CHECK(wifi_ap_iniciar());
    ESP_ERROR_CHECK(servidor_web_iniciar());

    ESP_LOGI(TAG, "Sistema listo");

#if CONFIG_BANCO_AUTOPRUEBA
    autoprueba_iniciar();
#endif
}
