# Impresión del ensamble final

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 4 de diciembre de 2026
<!-- /equipo -->

Impresora **Elegoo Neptune 4 Pro** (boquilla de 0.4 mm), filamento **Elegoo PLA Matte**, software **ElegooSlicer 1.5.3.5**.

Los STL de estas carpetas ya están **girados a su mejor orientación** (cara plana grande abajo, el menor voladizo posible) y apoyados en Z = 0. Al importarlos, **no los vuelvas a girar**.

## Placas

| Placa | Piezas | Por qué juntas |
|---|---|---|
| `placa1_estructura/` | BaseCeldaV, Base1CeldasH, Base2CeldasH | Son las que cargan las celdas: necesitan rigidez (más paredes y relleno). Alturas parecidas (33–45 mm) |
| `placa2_piezas_chicas/` | Cubierta Sensor, Cubierta 2 Sensor, Tapa Sensor, 4 × Patas Pbase | Piezas pequeñas que se ven mejor con capa fina. Si algo falla, no se pierde la placa grande |

## Ajustes en ElegooSlicer

Impresora: **Elegoo Neptune 4 Pro 0.4 nozzle** · Filamento: **Elegoo PLA Matte @EN4 Series**.

| Ajuste | Placa 1 (estructura) | Placa 2 (piezas chicas) |
|---|---|---|
| Perfil base | 0.20mm Standard @Elegoo N4Pro | 0.20mm Standard @Elegoo N4Pro |
| Altura de capa | 0.20 mm | **0.16 mm** |
| Paredes (perímetros) | **4** | 3 |
| Capas superiores / inferiores | 5 / 4 | 6 / 5 |
| Relleno | **40 % gyroid** | 30 % gyroid |
| Soportes | Árbol (automático), umbral 45° | Árbol (automático), umbral 45° |
| Borde (brim) | Automático | Automático |

Después de laminar, revisa la vista previa. Si los soportes caen **dentro de agujeros pequeños para tornillos**, quítalos con el pincel de bloqueo de soportes: esos agujeros se imprimen bien como puentes.

## Pasos

1. Abre ElegooSlicer y elige la impresora y el filamento indicados arriba.
2. **Placa 1:** arrastra los 3 STL de `placa1_estructura/`, presiona **Organizar** (A), aplica los ajustes de la tabla y lamina.
3. Agrega una placa nueva (o un proyecto nuevo) con los 7 STL de `placa2_piezas_chicas/` y sus ajustes.
4. Guarda el proyecto `.3mf` en esta carpeta y exporta el G-code de cada placa.
5. Antes de imprimir, limpia la cama PEI con alcohol isopropílico.

## Antes de imprimir las celdas

Las celdas modeladas miden 75 × 12.6 × 12.6 mm, y las TAL220 de 5 y 10 kg suelen medir 80 × 12.7 × 12.7 mm. Mide las tuyas con calibrador: si no coinciden, los agujeros de las bases no van a alinear.
