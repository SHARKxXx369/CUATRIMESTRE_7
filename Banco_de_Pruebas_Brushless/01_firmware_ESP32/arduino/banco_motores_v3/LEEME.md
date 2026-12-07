# Sketch `banco_motores_v3`

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Archivo | Qué hace |
|---|---|
| `banco_motores_v3.ino` | `setup()` y `loop()`: arranca todo y en cada vuelta lee sensores, llama a `banco_paso()` y escribe el ESC |
| `sensores.cpp/.h` | HX711 (librería bogde), ADC del divisor y del ACS758, BME280 por I2C y pulsos del TCRT5000 |
| `almacen.cpp/.h` | CSV en LittleFS y calibración en NVS (Preferences) |
| `red_web.cpp/.h` | Red WiFi `BANCO_MOTORES` y servidor web en `192.168.4.1` |
| `banco_core.*`, `banco_config.h`, `bme280.*` | **Copias** de `../../comun/` |
| `pagina.h` | Página web generada desde `05_codigo_fuente_y_pruebas/pagina.html` |

**No edites las copias ni `pagina.h`:** se sobrescriben con `python 05_codigo_fuente_y_pruebas/build.py`. Edita `comun/` o `pagina.html`.

Requisitos: core "esp32 by Espressif" 3.x, placa "ESP32S3 Dev Module", librería "HX711" de Bogdan Necula y un esquema de particiones con LittleFS.
