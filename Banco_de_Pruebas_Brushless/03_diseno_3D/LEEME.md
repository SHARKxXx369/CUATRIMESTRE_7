# Banco de pruebas v3 (imprimible) — guía rápida

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 4 de noviembre de 2026
<!-- /equipo -->

Ejes: X = eje del motor/empuje, Y = vertical, Z = lateral. Unidades en mm.
Todo es paramétrico: `fuente/banco_cad.py` (cambia `P[...]`, vuelve a correr `export.py`).

## Cómo funciona (3 ideas)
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
