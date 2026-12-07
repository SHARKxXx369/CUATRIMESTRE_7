# Proyecto ESP-IDF

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Firmware para ESP-IDF v6.1, target `esp32s3`. El código propio está en `main/`; el núcleo se toma de `../comun/` como componente.

| Archivo | Uso |
|---|---|
| `CMakeLists.txt` | Proyecto; agrega `../comun` como componente |
| `sdkconfig.defaults` | Ajustes base: tick de 1 ms, flash de 4 MB, particiones propias, cabeceras HTTP de 1024 B |
| `partitions.csv` | NVS 24 KB, aplicación 1.5 MB, SPIFFS 2.4 MB para los CSV |
| `sdkconfig`, `sdkconfig.old` | Generados por `idf.py`; no se editan a mano |
| `sdkconfig.wokwi`, `compilar_wokwi.ps1`, `wokwi.toml`, `diagram.json` | Variante para Wokwi; **ya no se usa** (la validación se hace con el SITL) |

Compilar y cargar:
```
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash monitor
```
