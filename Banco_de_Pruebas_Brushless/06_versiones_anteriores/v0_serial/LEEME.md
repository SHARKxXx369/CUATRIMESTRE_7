# Firmware v0 (puerto serie)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 9 de noviembre de 2026
<!-- /equipo -->

`banco_motores.ino`: primera versión. Sin WiFi: se controlaba con comandos por el monitor serie (115200):

| Comando | Acción |
|---|---|
| `t <0-100>` | Throttle en % |
| `x` | Paro |
| `z` | Tara de las 3 celdas |
| `cal <ch> <g>` | Calibra una celda con una masa conocida |
| `ina <0\|1>` | Cambia el INA226 activo |
