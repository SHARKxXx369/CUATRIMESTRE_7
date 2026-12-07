# Banco de pruebas v3 (imprimible) — guía rápida

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Ejes: X = eje del motor/empuje, Y = vertical, Z = lateral. Unidades en mm.
Todo es paramétrico: `fuente/banco_cad.py` (cambia `P[...]`, vuelve a correr `export.py`).

## Cómo funciona v3 (3 ideas; el ensamble final usa un brazo de 22.7 mm, ver abajo)
1. Empuje: 1 celda VERTICAL en la torre. El bloque cuelga de su extremo libre; el eje del motor (Y=80) coincide con la altura de los tornillos del bloque (Y 75–87).
2. Torque: 2 celdas HORIZONTALES a Z = ±35 mm del eje. Torque = (F_A − F_B)·35 mm. El peso, el empuje y la deriva térmica son iguales en las dos y se restan.
3. Topes: 0,5 mm de luz en cada dirección. Protegen las celdas de golpes (una celda de 10 kg se daña con ~150 % de sobrecarga).

## Ver `imagenes/` y `stl/` (impresión) / `step/` + `ensamble_banco_v3.step` (SolidWorks)

## Verificado por software (CadQuery/OpenCascade)
- 12 piezas = sólidos válidos. Sin choques entre piezas (solo el imán dentro de la campana y el eje en el buje, intencionales).
- Zonas de flexión de las 3 celdas libres de material (margen 4 mm).
- Luz de topes de torque = 0,50 mm; bloque–torre = 5,7 mm sin contacto (la carga solo pasa por las celdas).
NO verificado: ajuste real de la celda (medir con calibrador: largo 80, ancho/alto 12,7, agujeros a 5 y 17 mm) ni las holguras de TU impresora.

## Impresión (estimado; ajusta a tu máquina)
| Pieza | Material | Orientación | Perímetros / relleno |
|---|---|---|---|
| 02 Torre, 03 Bloque, 04 Placa | PETG (ASA si el motor pasa de ~25 A) | Torre: sobre la cara trasera. Bloque: plano. Placa: sobre su cara trasera (no hacia el motor) | 4 / 40 % |
| 05, 06, 07 Topes | PETG | ACOSTADOS (el poste largo sobre su costado) | 4 / 60 % |
| 08 Soporte RPM | PETG/PLA | Acostado | 3 / 40 % |
| 09 Charola, 10 Pies | PLA | Plano | 3 / 20 % |
| 01 Base (230×220) | NO imprimir si tu cama < 235 mm: usa MDF/triplay 12 mm o placa de aluminio con la misma rejilla de M5 cada 20 mm | — | — |
| 11, 12 Calibración | PLA | Plano / acostado | 3 / 50 % |
Tornillería: M5 ×(base, celdas), M4 + insertos térmicos en topes, M3 patrón de motor.

## Prototipo conceptual v4 en SolidWorks 2026

La carpeta `solidworks_v4_prototipo/` tiene 16 piezas y un ensamble de 20 componentes, generados con `fuente/sw_prototipo.py`. Es una propuesta para evaluar; no reemplaza a v3 ni está lista para fabricar.

- Etapa de empuje: carro sobre dos flexiones paralelas de 1 mm y celda de 10 kg.
- Etapa de torque: eje concéntrico al motor, brazo de 20 mm y dos celdas de 5 kg.
- Eje del motor a 190 mm de altura; la hélice de 8 pulgadas libra la base por unos 78 mm.

Falta: rodamientos, tornillería, topes, sujeción de las flexiones, cables, mampara, relaciones de posición, simulación y medir las piezas reales. Si se adopta, el brazo del firmware debe pasar a 2 cm.

## Ensamble final para imprimir (`ensamble_final/`)

`Ensamble Banco.SLDASM` es el diseño que se va a imprimir. Sus piezas propias (`Base`, `Base MAESP32`, `Celda de Carga`, `Part31`, `Part52`) están en la misma carpeta; las demás son piezas virtuales guardadas dentro del ensamble. Abrir siempre desde esta carpeta para que SolidWorks encuentre las referencias.

![Ensamble final](imagenes/ensamble_final_iso.png)

Revisión hecha con la API de SolidWorks (sin modificar el archivo):

| Concepto | Resultado |
|---|---|
| Componentes | 15 (7 de archivo y 8 virtuales), 22 relaciones de posición |
| Interferencias | 0 |
| Cadena de carga | Base → soporte → celda de empuje vertical → bloque → 2 celdas de torque horizontales → bloque del motor → placa del motor |
| Brazo de torque | 22.7 mm del eje del motor a cada celda (centro de la placa del motor a la línea media de cada celda) |
| Altura del eje | ~105 mm sobre la cara superior de la base |
| Modelo de celda | 75.1 × 12.6 × 12.6 mm |

Consecuencias y pendientes:

- El firmware usa ahora **2.27 cm** como brazo por defecto. Si las piezas impresas cambian, ajústalo en la página (Ajustes → brazo de torque).
- **Holgura de la hélice:** con el eje a ~105 mm, una hélice de 8" (radio 101.6 mm) pasa a ~3.5 mm de la altura de la base y una de 7" a ~16 mm. El motor no está en el ensamble, así que no se pudo comprobar si la hélice queda sobre la base o fuera de su borde. Conviene subir el eje o dejar la hélice claramente fuera de la base: además del riesgo de choque, una superficie tan cerca reduce el empuje medido.
- El modelo de la celda mide 75 mm de largo; las TAL220 de 5 y 10 kg suelen medir 80 × 12.7 × 12.7 mm. Mide las tuyas con calibrador antes de imprimir.
- `03_diseno_3D/ensamble_banco_v3.SLDASM` es la importación del STEP v3 y no forma parte del ensamble final.
