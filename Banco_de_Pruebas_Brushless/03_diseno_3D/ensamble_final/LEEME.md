# Ensamble final para imprimir

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

`Ensamble Banco.SLDASM` es el diseño que se va a imprimir. Ábrelo siempre desde esta carpeta para que SolidWorks encuentre sus piezas.

| Archivo | Descripción |
|---|---|
| `Ensamble Banco.SLDASM` | Ensamble: 15 componentes, 22 relaciones de posición, 0 interferencias |
| `Base.SLDPRT` | Base perforada de 220 × 220 mm |
| `Part31.SLDPRT` | Soporte de la celda de empuje |
| `Celda de Carga.SLDPRT` | Celda de carga (se usa 3 veces: empuje y 2 de torque) |
| `Part52.SLDPRT` | Bloque sobre la celda de empuje que sujeta las celdas de torque |
| `Base MAESP32.SLDPRT` | Soporte superior montado en la torre |

Además hay 8 piezas virtuales guardadas dentro del ensamble (placa del motor, bloque del motor, torre, su base y 4 patas).

Datos medidos: brazo de torque de **22.7 mm** (ya aplicado al firmware) y eje del motor a ~105 mm sobre la base. Antes de imprimir revisa la holgura de la hélice y mide las celdas reales (ver `../LEEME.md`).
