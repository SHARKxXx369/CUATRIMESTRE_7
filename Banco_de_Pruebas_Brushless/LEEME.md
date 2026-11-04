# Banco de pruebas para motores brushless (ESP32-S3)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 4 de noviembre de 2026
<!-- /equipo -->

Banco para caracterizar motores brushless con hélice. Mide empuje, torque, RPM, voltaje, corriente, potencia eléctrica y mecánica, eficiencia y gf/W. El motor se controla desde el celular con una página web que sirve la propia ESP32 por su red WiFi.

| Carpeta | Contenido |
|---|---|
| `01_firmware_ESP32/` | Firmware v3: núcleo común en C, versión Arduino, versión ESP-IDF y SITL |
| `02_pagina_web/` | Página con placa simulada para verla sin la ESP32 |
| `03_diseno_3D/` | Estructura imprimible v3 (CadQuery, STL, STEP) |
| `04_instructivo_SolidWorks_figuras/` | Figuras del diseño anterior en SolidWorks |
| `05_codigo_fuente_y_pruebas/` | Fuente de la página web y `build.py` |
| `06_versiones_anteriores/` | v0 serial, v1 web, v2 monolítica |
| `reporte/` | Reporte de estadías en LaTeX, generado desde estos LEEME |
| `PROGRESO.md` | Qué está hecho y qué falta |

## Uso rápido

1. Edita pines y límites en `01_firmware_ESP32/comun/banco_config.h`.
2. `python 05_codigo_fuente_y_pruebas/build.py` copia el núcleo y la página a los dos firmwares.
3. `python 01_firmware_ESP32/sitl/correr_sitl.py` corre las pruebas en la PC. Deben salir 0 fallas.
4. Carga **uno** de los dos firmwares, Arduino o ESP-IDF.
5. Conéctate a la red `BANCO_MOTORES` (contraseña en `banco_config.h`) y abre `192.168.4.1`.

## Estado

El firmware está validado con SITL y compila en Arduino y en ESP-IDF. **Todavía no se prueba con hardware real.** En la primera prueba: sin hélice, con el ESC sin batería de potencia, y calibrando las celdas con pesos conocidos.
