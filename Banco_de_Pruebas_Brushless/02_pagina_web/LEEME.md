# Página web (demo)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

`banco_pagina_demo.html` es la misma página que sirve la ESP32, pero con una placa simulada en JavaScript (`mock.js`). Ábrela con doble clic en cualquier navegador; no hace falta hardware.

**Generada:** no la edites aquí. La fuente es `05_codigo_fuente_y_pruebas/pagina.html` y se regenera con `build.py`.

## Pestañas

- **Panel:** medidores de empuje, torque, RPM, V, I y potencias; slider de throttle con armado y PARO.
- **Gráficas:** historial en vivo, con pausa y exportación a CSV.
- **Barrido:** curva característica automática (desde, hasta, paso, tiempo por escalón).
- **Calibración:** tara y calibración de cada celda con una masa conocida.
- **Configuración:** brazo de torque, pulsos por vuelta, INA activo, límites de I y V.

Para probar la página contra el firmware real simulado (no contra `mock.js`), usa `01_firmware_ESP32/sitl/servidor_sitl.py`.
