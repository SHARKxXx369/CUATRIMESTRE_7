# Ruta de aprendizaje: PX4, ROS 2 y el modo StepTest

En orden. Las guías numeradas están en `Bixler 3 / Evidencias_StepTest_FlightMode_Studio`.

| Paso | Qué haces | Material nuestro | Documentación oficial |
|---|---|---|---|
| 1 | Entender qué es PX4 y qué es un modo de vuelo | `06_Guia_PX4_ROS2_modos_externos.pdf` · `Referencias / PX4-Autopilot` | <https://docs.px4.io/v1.17/en/> |
| 2 | Aprender lo básico de ROS 2 (nodos, temas, compilar) | `Referencias / ROS 2` | <https://docs.ros.org/en/jazzy/Tutorials.html> |
| 3 | Instalar Ubuntu 24.04 (WSL2), PX4 y el simulador | `01_Manual_StepTest_PX4_ROS2.pdf`, parte de instalación | <https://docs.px4.io/main/en/simulation/> |
| 4 | Instalar QGroundControl | `Software y manuales / QGroundControl-installer-AMD64.exe` | <https://docs.qgroundcontrol.com/master/en/> |
| 5 | Correr StepTest en simulación | `08_Guia_StepTest_y_ensayo_SITL_2026-09-21.pdf` · `04_Paquetes_ROS2_step_test_mode.zip` | |
| 6 | Usar la aplicación FlightMode Studio | `05_Manual_FlightMode_Studio.pdf` · `05_FlightMode_Studio_codigo.zip` | |
| 7 | Cargar el firmware en la Pixhawk 6X | `03_Firmware_PX4_Pixhawk6X.zip` | |
| 8 | Conectar la Raspberry Pi en campo | `07_Conexion_Raspberry_Pi4_campo.pdf` (se escribió para la Pi 4; ahora se usa la Pi 5) | |
| 9 | Antes de volar: leer qué falló | `09`, `11`, `13` y `14` (análisis de los vuelos) | |

La simulación no sustituye a la prueba en la aeronave, y su sensor de velocidad ignora el viento.

## Otros temas

- **ESP32-S3 (bancos de prueba):** <https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/index.html> y la guía `04_Guia_de_uso_banco.pdf` del banco SP-275.
- **KiCad (PCB):** <https://docs.kicad.org/>
