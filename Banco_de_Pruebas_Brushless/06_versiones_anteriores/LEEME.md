# Versiones anteriores

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 4 de noviembre de 2026
<!-- /equipo -->

| Versión | Archivo | Descripción |
|---|---|---|
| v0 | `v0_serial/banco_motores.ino` | Lectura de celdas por puerto serie |
| v1 | `v1_web/banco_motores_web.ino` | Primera página web en la ESP32 |
| html v1 | `html_v1/` | Primera versión de la página |
| v2 | `v2_monolitico/banco_motores_v2.ino` | Todo en un archivo de 1698 líneas (página incluida); `firmware.tpl` era su plantilla |

## Por qué se reemplazó v2

- La lógica, el hardware y la web estaban mezclados: no se podía probar nada sin la placa.
- El brazo de torque por defecto era 5 cm y el CAD usa 35 mm, así que el torque salía 43 % alto.
- Las RPM tenían una resolución de 240 RPM con 1 imán.
- Los mensajes JSON no se escapaban.
- `build.py` tenía rutas de otra máquina.

Todo esto se corrigió en v3 (`01_firmware_ESP32/`).
