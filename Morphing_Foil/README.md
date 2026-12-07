# Morphing Foil para UAV de ala fija pequeños

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 28 de noviembre de 2026
<!-- /equipo -->

Proyecto para diseñar, fabricar y probar un **perfil alar que cambia de forma** (*morphing foil*): una sección del ala que modifica su curvatura sin bisagras ni huecos. Se integrará en aeronaves radiocontroladas de la clase del **H-King Bixler 3** (1.55 m de envergadura) y del **Volantex Ranger 2400** (2.4 m).

Es un proyecto de **Giovanni Vidal Flores**, dentro del grupo de Teams *Morphing Wing*, creado por recomendación del Dr. Antonio de Jesús Flores Moreno. El objetivo planteado al grupo (23 de noviembre de 2026) es generar **modelos CAD de perfiles transformables** y un **prototipo base para un metamodelo de Machine Learning**. La primera plataforma es el ala del Bixler 3.

**Estado (28 de noviembre de 2026):** antecedentes completos, revisión de los 10 artículos del grupo y diseño preliminar de un ala de reemplazo para el Bixler 3, en dos versiones: **A**, con alerones morfantes, y **B**, con alerones y flaps morfantes. El diseño incluye análisis con XFOIL, dimensionamiento del actuador, CAD paramétrico, cableado y configuración de PX4. Falta acordar el alcance del metamodelo, medir las alas reales y construir el prototipo.

## Estructura

| Carpeta | Contenido | Estado |
|---|---|---|
| `01_Antecedentes/` | Investigación: qué es, historia, estado del arte, aplicaciones, mecanismos y materiales, y datos del ala del Bixler 3 y del Ranger 2400; revisión de los artículos del grupo | En curso |
| `01_Antecedentes/datos/` | Coordenadas del perfil S3021 (base de datos UIUC); `geometria_ala.py` (planta, Reynolds, pérdida); `perfil_desde_puntos.py` (perfil digitalizado → `.dat` y comparación); plantilla de medición | En curso |
| `01_Antecedentes/papers_grupo_morphing_wing/` | Los 10 artículos compartidos en Teams y la captura del mensaje; copias de uso interno | Revisados |
| `02_Concepto/` | Requisitos, selección (FishBAC con tendones), diseño de las versiones A y B, cableado y parámetros de PX4; propuesta del metamodelo | Diseño preliminar (iteración 2) |
| `03_Simulacion/` | XFOIL del borde morfante contra flap con bisagra (108 polares), momentos de bisagra, actuador, alabeo y flaps | Hecho (2D) |
| `04_CAD/` | Modelo paramétrico en CadQuery: ala rígida, espinas, pieles y carretes de las dos versiones (STEP y STL) | Hecho (preliminar) |
| `05_Prototipo/` | Fabricación (impresión 3D, piel, actuador) y firmware de control | Pendiente |
| `06_Pruebas/` | Banco estático de deflexión, túnel de viento si está disponible, y vuelo | Pendiente |

## Documentos de antecedentes

1. [Qué es un morphing foil](01_Antecedentes/01_que_es_morphing_foil.md)
2. [Historia](01_Antecedentes/02_historia.md)
3. [Estado del arte](01_Antecedentes/03_estado_del_arte.md)
4. [Dónde se usa](01_Antecedentes/04_aplicaciones.md)
5. [Mecanismos, actuadores y materiales](01_Antecedentes/05_mecanismos_actuadores_materiales.md)
6. [Bixler 3: ala, perfil y dimensiones](01_Antecedentes/06_bixler3_ala_y_perfil.md)
7. [Volantex Ranger 2400](01_Antecedentes/07_ranger2400.md)
8. [Referencias](01_Antecedentes/08_referencias.md)
9. [Procedimiento para medir un ala: dimensiones y perfil](01_Antecedentes/09_procedimiento_medicion_ala.md)
10. [Revisión de los papers del grupo Morphing Wing](01_Antecedentes/10_revision_papers_grupo.md)

## Diseño

1. [Requisitos y selección del concepto](02_Concepto/01_requisitos_y_seleccion.md)
2. [Diseño del ala morfante, versiones A y B](02_Concepto/02_diseno_ala_morfante.md)
3. [Cableado y configuración de PX4](02_Concepto/03_cableado_y_px4.md)
4. [Metamodelo de Machine Learning (propuesta)](02_Concepto/04_metamodelo.md)

## Próximos pasos

1. Reunirse con Giovanni y acordar el alcance del metamodelo (preguntas en el [documento 4 de diseño](02_Concepto/04_metamodelo.md)).
2. Hacer barribles los scripts de XFOIL y análisis para generar el conjunto de datos.
3. Medir y pesar las alas del Bixler 3 de la UNAQ (procedimiento 9) y volver a correr el análisis y el CAD con la planta real.
4. Medir la corriente de bloqueo del KST X08 Plus y confirmar el UBEC.
5. Imprimir un tramo de prueba del alerón morfante y validar en el banco la deflexión contra el PWM, la histéresis, la carga y las arrugas de la piel.

## Relación con otros proyectos

- **App_FlightMode:** el Bixler de la UNAQ ya vuela con Pixhawk 6X, PX4 y una Raspberry Pi 5 (desde el 12 de noviembre de 2026; antes Pi 4). FlightMode Studio puede registrar y procesar los vuelos con el ala deformable.
- **Banco_de_Pruebas_Brushless:** el diseño de su estructura y su firmware (celdas de carga y HX711) sirve de base para un banco que mida la deflexión y la fuerza del actuador.
