# 4. Metamodelo de Machine Learning (propuesta)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

> **Estado:** propuesta del equipo, **por acordar con Giovanni Vidal Flores**. No hay código del metamodelo todavía.

## 4.1 Objetivo

El 23 de noviembre de 2026, Giovanni planteó generar modelos CAD de perfiles transformables para hacer un prototipo base de un **metamodelo de Machine Learning**.

Un metamodelo (o modelo sustituto) aprende de muchas simulaciones la relación entre los parámetros de diseño y el desempeño, y la predice mucho más rápido que volver a simular.

En este proyecto, el ala morfante del Bixler 3 sería el **prototipo físico** con el que se comprueban las predicciones.

## 4.2 Qué ya existe

| Pieza | Para qué sirve | Qué se puede variar hoy |
|---|---|---|
| [parametros_diseno.py](parametros_diseno.py) | Fuente única de parámetros | Todo, editando el archivo |
| [morph_xfoil.py](../03_Simulacion/morph_xfoil.py) | Polares del perfil morfante y con bisagra | `--xs` y `--rapido`; δ, Re y Ncrit son constantes en el código |
| [analisis_diseno.py](../03_Simulacion/analisis_diseno.py) | Momentos de bisagra, actuador, alabeo | Lee los parámetros y las polares |
| [ala_morfante_cad.py](../04_CAD/ala_morfante_cad.py) | CAD en STEP y STL | `--version`; la geometría sale de los parámetros |
| `03_Simulacion/resultados/` | 108 polares en CSV | Sirven como primera muestra: 3 valores de x_s, 6 deflexiones, 3 Reynolds, morfante y bisagra |

## 4.3 Variables propuestas

| Tipo | Variable | Valores actuales | Efecto en las simulaciones de hoy |
|---|---|---|---|
| Entrada | Inicio de la zona morfante, x_s | 0.60, 0.65, 0.70 | Aerodinámica y estructura |
| Entrada | Deflexión equivalente, δ | −10° a +15° | Aerodinámica |
| Entrada | Reynolds | 70 000 a 130 000 | Aerodinámica |
| Entrada | Ángulo de ataque, α | Barrido de las polares | Aerodinámica |
| Entrada | Espesor y módulo de la espina | 0.6 mm, 2.1 GPa | **Solo el par del servo, no la forma** |
| Entrada (futura) | Perfil base (espesor y curvatura) | S3021 | Aerodinámica |
| Salida | C_L, C_D, C_M | — | XFOIL |
| Salida | Momento de bisagra y par del servo | — | `analisis_diseno.py` |
| Salida (futura) | Forma deformada, esfuerzo, masa | — | Falta un modelo estructural |

**Limitación principal:** hoy la forma deformada **se supone cuadrática**. Un metamodelo entrenado así aprende la aerodinámica de una forma impuesta y no sabe qué estructura la produce. Para relacionar la estructura con la aerodinámica hace falta un modelo de viga (como el de Murugan et al., 2015) o FEM.

## 4.4 Plan por etapas

1. **Acordar con Giovanni** entradas, salidas, fidelidad y entregable (preguntas abajo).
2. **Hacer los scripts barribles:** pasar δ, Re, Ncrit y los parámetros de la espina como argumentos, y guardar una fila por caso con todas las entradas, salidas y si XFOIL convergió.
3. **Muestrear** el espacio de diseño (por ejemplo, hipercubo latino).
4. **Añadir el modelo estructural** de la espina.
5. **Entrenar** empezando por un proceso gaussiano (Kriging), adecuado para pocos datos; probar redes neuronales si el conjunto crece.
6. **Validar** con casos de XFOIL no usados en el entrenamiento y después con el prototipo: forma medida en el banco y, si se puede, túnel de viento.

## 4.5 Cuidados con los datos

- XFOIL es 2D y, a Re ≈ 100 000, muy sensible a la transición. El metamodelo no puede ser más exacto que sus datos.
- Los casos que no convergen deben marcarse, no rellenarse.
- Guardar con cada fila la versión de los scripts y de los parámetros.
- No usar como datos de entrenamiento cifras de los artículos tomadas a otro perfil o Reynolds.

## 4.6 Preguntas para Giovanni

1. ¿El metamodelo es de la **sección 2D** o del ala completa?
2. ¿Qué entradas y salidas interesan? ¿Aerodinámica, estructura o ambas?
3. ¿Solo S3021 y FishBAC, o varios perfiles y mecanismos?
4. ¿Qué fidelidad espera: XFOIL, CFD, FEM?
5. ¿El "prototipo base" es un tramo de sección para el banco o el ala del Bixler 3?
6. ¿Cuál es el entregable y para qué fecha?
7. ¿Cuál es el papel del Dr. Antonio de Jesús Flores Moreno en el proyecto?
