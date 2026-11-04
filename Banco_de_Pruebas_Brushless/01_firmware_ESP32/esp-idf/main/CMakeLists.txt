idf_component_register(
    SRCS "main.c" "sensores.c" "almacen.c" "red_web.c"
    INCLUDE_DIRS "."
    EMBED_TXTFILES "pagina.html"
    REQUIRES comun esp_driver_gpio esp_driver_ledc esp_driver_i2c esp_adc esp_timer
             nvs_flash spiffs esp_wifi esp_netif esp_event esp_http_server)
