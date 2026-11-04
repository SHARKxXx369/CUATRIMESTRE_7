set(srcs "main.c"
         "hx711.c"
         "celdas.c"
         "registro.c"
         "wifi_ap.c"
         "servidor_web.c")

# Prueba automática de la API: solo en la variante del simulador
if(CONFIG_BANCO_AUTOPRUEBA)
    list(APPEND srcs "autoprueba.c")
endif()

idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS "."
    EMBED_FILES "web/index.html"
    REQUIRES esp_driver_gpio
             esp_timer
             esp_event
             esp_netif
             esp_wifi
             esp_http_server
             esp_app_format
             nvs_flash
             lwip
)
