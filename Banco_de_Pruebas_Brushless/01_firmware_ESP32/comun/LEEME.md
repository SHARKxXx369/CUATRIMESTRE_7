# Núcleo común del firmware

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Código en C puro, sin acceso a hardware. Lo compilan igual Arduino, ESP-IDF y el SITL; es la **única fuente** de esta lógica.

| Archivo | Contenido |
|---|---|
| `banco_config.h` | Pines, límites de seguridad, tiempos y valores por defecto (brazo de torque 2.27 cm) |
| `banco_core.c/.h` | Seguridad (armado, rampa, failsafe, sobrecorriente, voltaje bajo, falla de sensor), barrido, cálculos, grabación CSV y API web en JSON |
| `bme280.c/.h` | Fórmulas de compensación de Bosch para temperatura, humedad y presión |
| `CMakeLists.txt` | Registra la carpeta como componente de ESP-IDF |

Después de editar cualquier archivo aquí:
```
python 05_codigo_fuente_y_pruebas/build.py
python 01_firmware_ESP32/sitl/correr_sitl.py
```
