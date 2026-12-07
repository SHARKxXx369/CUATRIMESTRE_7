# 1. Requisitos y selección del concepto

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

## 1.1 Objetivo

Diseñar un **ala de reemplazo para el H-King Bixler 3** cuyas superficies de control sean bordes de fuga morfantes, es decir, que cambian de curvatura sin bisagras ni huecos. Hay dos versiones:

| Versión | Superficies morfantes por semiala | Servos en el ala |
|---|---|---|
| **A** | Alerón | 2 |
| **B** | Alerón y flap | 4 |

El ala es además el **prototipo base** del objetivo planteado por Giovanni Vidal Flores: modelos CAD de perfiles transformables para un [metamodelo de Machine Learning](04_metamodelo.md). Ese objetivo todavía no se traduce en requisitos numéricos.

El ala se monta en el mismo fuselaje, con el mismo tubo de unión, y se controla con la Pixhawk 6X y PX4 v1.17 que ya usa el Bixler de la UNAQ.

## 1.2 Requisitos

| # | Requisito | Valor | Origen |
|---|---|---|---|
| R1 | Planta y perfil | Los del Bixler 3: 1550 mm de envergadura, perfil tipo S3021 | Compatibilidad con el fuselaje y la cola ([documento 6](../01_Antecedentes/06_bixler3_ala_y_perfil.md)) |
| R2 | Alabeo | p·b/2V ≥ 0.07 a la velocidad de crucero | Valor usual para aviones pequeños de entrenamiento |
| R3 | Recorrido del alerón | ±10° equivalentes | Requisito de diseño |
| R4 | Recorrido del flap (versión B) | 0° a +15° equivalentes | Requisito de diseño |
| R5 | Velocidad de diseño de cargas | 25 m/s (flaps de más de +3° solo hasta 16 m/s) | Sobre la máxima en vuelo nivelado (~22 m/s) |
| R6 | Margen de par del servo | ≥ 2× a 6.0 V | Criterio de diseño |
| R7 | Error de forma por elasticidad del tendón | ≤ 10 % del recorrido | Criterio de diseño |
| R8 | Tiempo de recorrido | Alerón: ≤ 0.2 s; flap: libre (PX4 lo limita a 2 s) | Control de alabeo |
| R9 | Montaje | Sin modificar el fuselaje; conector en la raíz | Operación en campo |
| R10 | Electrónica | Salidas PWM de la Pixhawk 6X, riel de servos de 6.0 V | Compatibilidad con la aviónica actual |
| R11 | Fabricación | Impresión 3D (PETG, TPU, LW-PLA) y materiales comerciales | Recursos del laboratorio |

## 1.3 Conceptos evaluados

Las opciones vienen del [estado del arte](../01_Antecedentes/03_estado_del_arte.md) y de [mecanismos, actuadores y materiales](../01_Antecedentes/05_mecanismos_actuadores_materiales.md). Escala del 1 al 5 (5 = mejor):

| Criterio (peso) | FishBAC con tendones | Costilla flexible con varilla | TRIC (intradós deslizante) | Costillas articuladas |
|---|---|---|---|---|
| Superficie continua, sin huecos (3) | 5 | 5 | 4 | 2 |
| Fabricación con impresión 3D (3) | 4 | 3 | 3 | 5 |
| Cabe en un perfil de 9.5 % (3) | 3 | 2 | 3 | 4 |
| Par de actuación y servo pequeño (2) | 4 | 3 | 4 | 4 |
| Documentación disponible (2) | 5 | 3 | 3 | 4 |
| Valor como investigación (2) | 5 | 4 | 4 | 2 |
| **Total ponderado (máx. 75)** | **64** | **50** | **52** | **53** |

**Concepto elegido: FishBAC** (*Fish Bone Active Camber*, Woods y Friswell). Consiste en:
- una espina delgada de PETG en la línea media, con larguerillos perpendiculares;
- una piel elastomérica;
- dos tendones de Dyneema por estación, uno sobre la espina y otro debajo, que un servo enrolla en carretes montados sobre un tubo de torsión.

Es el concepto con mejores resultados documentados en túnel de viento: frente a un flap con bisagra, la misma sustentación con menos arrastre. Además se acciona con un servo de modelismo y la espina se imprime.

**Contraste con los artículos del grupo** ([documento 10](../01_Antecedentes/10_revision_papers_grupo.md)): Rivero et al. (2022) desarrollan el mismo concepto y lo prueban en túnel, lo que apoya la elección. Kodigaddi (2026) valida en banco una costilla flexible en zigzag, un candidato de la columna "costilla flexible"; sus dimensiones no caben en el S3021 del Bixler. Las puntuaciones de la matriz no se cambiaron.

## 1.4 Iteraciones del diseño

El diseño se cerró en dos iteraciones, calculadas con [morph_xfoil.py](../03_Simulacion/morph_xfoil.py) y [analisis_diseno.py](../03_Simulacion/analisis_diseno.py).

| Parámetro | Iteración 1 | Iteración 2 (final) | Por qué cambió |
|---|---|---|---|
| Inicio de la zona morfante | 70 % de la cuerda | **60 %** en el alerón, **65 %** en el flap | Con 70 %, el brazo del tendón en el alerón exterior era de solo 0.6 mm |
| Segmento del alerón | y = 395–695 mm | **y = 380–620 mm** | El ala exterior es demasiado delgada para los tendones (8.5 mm de espesor total en la punta) |
| Espina | PETG de 1.0 mm | **PETG de 0.6 mm** | Con 1.0 mm, el momento elástico pedía 3 veces el par del servo |
| Piel | 0.6 mm | **0.3 mm** | 0.6 mm pesaba 21 g por alerón |
| Tubo de torsión | Carbono de 5 × 3 mm | **6 × 4 mm** | Con 5 × 3 mm se torcía 13° |
| Tendón | Dyneema de 0.4 mm | **Dyneema de 0.6 mm** | Con 0.4 mm, el estiramiento llegaba al 25 % del recorrido |
| Larguerillos | 0.8 mm cada 5 mm | **0.6 mm cada 7 mm**, con ventanas | Masa |
| Resultado | **No cierra:** margen de par de 0.3× en el alerón | **Cierra:** margen de 2.6× en el alerón y 3.1× en el flap | — |

## 1.5 Limitación principal

El Bixler 3 tiene un perfil delgado (9.47 %) y un ala exterior de cuerda pequeña. Por eso:

- **El alerón morfante no llega hasta la punta.** Termina en y = 620 mm, donde la cuerda es de 124 mm. Los 110 mm exteriores quedan rígidos.
- **Los tendones trabajan con brazos de 3 a 5 mm.** El recorrido del tendón es de apenas 1 a 2 mm, así que la precisión depende de presestirar los tendones y de calibrar cada ala en el banco.

En el Ranger 2400, con un ala más grande, estas restricciones serían mucho menores ([documento 7](../01_Antecedentes/07_ranger2400.md)).
