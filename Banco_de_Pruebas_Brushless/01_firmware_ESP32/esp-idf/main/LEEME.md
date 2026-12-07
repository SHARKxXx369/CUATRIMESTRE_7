# Código ESP-IDF (`main`)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Archivo | Qué hace |
|---|---|
| `main.c` | Arranque y tarea de control cada 1 ms: sensores → `banco_paso()` → PWM del ESC (50 Hz, 14 bits) |
| `sensores.c/.h` | HX711 por pines, ADC1 calibrado (divisor y ACS758), BME280 con `i2c_master` e interrupción del TCRT5000 |
| `almacen.c/.h` | CSV en SPIFFS y calibración en NVS, con las mismas claves que Arduino |
| `red_web.c/.h` | Punto de acceso WiFi y `esp_http_server`; cada petición pasa a `banco_http()` |
| `pagina.html` | Copia de la página, incrustada en el binario; la genera `build.py` |
| `Kconfig.projbuild` | Opción del modo Wokwi (desactivada) |
| `CMakeLists.txt` | Fuentes, página incrustada y componentes de ESP-IDF que se usan |

La tarea de control y el servidor web comparten los datos del banco protegidos con un mutex.
