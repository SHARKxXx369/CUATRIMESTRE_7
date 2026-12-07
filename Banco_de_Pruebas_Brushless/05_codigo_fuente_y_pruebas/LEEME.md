# Fuentes de la página y herramientas

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Archivo | Uso |
|---|---|
| `pagina.html` | **Fuente única** de la página web (HTML + CSS + JS, sin dependencias externas) |
| `mock.js` | Placa simulada en JS para la demo de `02_pagina_web` |
| `build.py` | Copia `comun/` al sketch, genera `pagina.h` (Arduino) y `esp-idf/main/pagina.html`, y regenera la demo |
| `shot.py` | Toma capturas de la página (en `capturas_pagina/`) |

Después de editar `pagina.html` o cualquier archivo de `01_firmware_ESP32/comun/`:
```
python build.py
```

## API que usa la página

| Ruta | Respuesta |
|---|---|
| `/monitor` | Lecturas en vivo (cada 200 ms; también sirve de latido para el failsafe) |
| `/estado` | Red, flash, calibración y configuración |
| `/cmd?op=arm\|disarm\|thr\|estop\|start\|stop\|tarar\|borrar` | Comandos |
| `/barrido?op=start\|stop` | Barrido automático |
| `/resultados` | Puntos del barrido |
| `/config?brazo=&ppr=&ina=&imax=&vmin=&inv=` | Ajustes (todo o nada) |
| `/calibrar?celda=&peso=` | Calibración con masa conocida |
| `/descargar?f=tel\|bar` | CSV de telemetría o de barrido |
