# Empieza aquí: guía para la siguiente generación de estadías

Para estudiantes de **IECSA** (Ingeniería en Electrónica y Control de Sistemas de Aeronaves) e **IDMA** (Ingeniería en Diseño Mecánico Aeronáutico). Describe lo que dejó el equipo de septiembre a diciembre de 2026, qué falta y dónde está cada cosa. Responsable: Dr. Antonio de Jesús Flores Moreno.

El detalle completo de todos los proyectos está en `General / Documento_Integral_Estadia_2026.pdf`.

## 1. Antes de tocar un equipo

- **Motor SP-275:** sigue el procedimiento `POET-PROP-001` (*Banco de Pruebas - FAM / Documentos*). Siempre dos operadores, nadie en el plano de giro de la hélice, 5 m libres alrededor, protección auditiva y ocular, y extintor a la mano. Algunos valores del procedimiento siguen «por confirmar». Los sensores de temperatura de culata 1 y de escape fallan: revísalos antes de subir la carga.
- **Microturbina CM14:** **no la energices.** La ECU tiene un cortocircuito interno y la consola tiene cableado modificado. No conectes una ECU nueva o reparada sin restaurar el cableado o agregar un arranque suave (*soft-start*).
- **Banco brushless:** nunca se ha probado con hardware. La primera prueba va **sin hélice**.
- **Aeronave Bixler 3:** se perdió en tres ocasiones (23 de octubre y 13 de noviembre), ninguna con el modo StepTest activo. Usa la lista de comprobación y verifica en modo STAB el sentido de cada superficie antes de volar.
- **Redes Wi-Fi de los bancos:** cambia la contraseña antes de usarlos; quien se conecte puede controlar el equipo.

## 2. Qué quedó y qué sigue

| Proyecto | Cómo quedó | Siguiente paso (IECSA) | Siguiente paso (IDMA) |
|---|---|---|---|
| **StepTest y FlightMode Studio** (identificar la dinámica del Bixler 3) | Funciona en simulación; en vuelo se validaron el enlace y el aborto, **sin ningún *doublet* todavía** | Probar el enlace TELEM2 con motor encendido, configurar el radio por SBUS y lograr el primer *doublet* real | Reparar o preparar la aeronave: centro de gravedad, alabeo a la derecha, juego de superficies |
| **Banco de empuje SP-275** | 12 pruebas con datos (máximo 294.5 N); firmware nuevo y PCB v2 diseñados, **sin fabricar** | Fabricar la PCB v2 (antes, medir las separaciones del ESP32 y del HX711), calibrar con masas patrón, registrar rpm y sincronizar con la ECU | Revisar anclajes y torques y el reparto de carga: la celda C1 toma cerca de la mitad |
| **Banco brushless** | Firmware validado en simulación; piezas **impresas**, sin armar | Definir el cableado final, revisar sensores, calibrar celdas y ESC | Armar el banco, revisar la holgura de la hélice, confirmar el brazo de torque (2.27 cm) |
| **Microturbina Armfield CM14** | Falla localizada en la ECU; reparación solo con *overhaul* de la turbina completa (hasta £5,900 más flete), sin decisión | Restaurar el cableado de la consola o diseñar el *soft-start*; documentar controladores y BIOS | Cambiar el *O-ring* (Viton, 9.5 cm × 3 mm) y revisar la celda de empuje |
| **Péndulo bifilar** (aeronave SRA) | Momento de inercia en guiñada: I<sub>zz</sub> = 271.0 ± 4.4 kg·m² | Revisar el programa de análisis de video | Pesar la aeronave para confirmar la masa y repetir separando los modos de oscilación |
| **Morphing Foil** (ala que cambia de forma, Bixler 3) | Diseño preliminar y CAD; **sin prototipo**. Proyecto de Giovanni Vidal Flores | Medir el consumo del servo, confirmar el UBEC y validar deflexión contra PWM en banco | Medir y pesar las alas reales, actualizar los parámetros del CAD e imprimir un tramo de alerón |

## 3. Tu primera semana

**Si vienes de IECSA**

1. Lee en el documento integral los capítulos de StepTest, banco SP-275 y brushless.
2. Recorre `Bixler 3 / Referencias / Tutoriales / 00_Ruta_de_aprendizaje.pdf` hasta correr StepTest en simulación.
3. Abre la PCB v2 en KiCad (`06_PCB_v2_KiCad_y_Gerbers.zip`) y compila el firmware ESP32-S3.

**Si vienes de IDMA**

1. Lee en el documento integral los capítulos del brushless, el péndulo y el Morphing Foil.
2. Abre en SolidWorks el ensamble del banco brushless y el del banco SP-275 (carpetas `CAD`).
3. Revisa las piezas ya impresas contra el ensamble y el CAD paramétrico del Morphing Foil.

<div style="page-break-before: always"></div>

## 4. Dónde está cada cosa

En todos los canales se usan los mismos nombres de carpeta:

| Si buscas… | Carpeta del canal |
|---|---|
| Reportes, manuales que escribimos, código y entregables | `Evidencias_<proyecto>` (empieza por `00_Indice_de_evidencias.pdf`) |
| Manuales de fabricante y programas | `Software y manuales` |
| Modelos 3D | `CAD` |
| Mediciones | `Datos ECU`, `Datos celdas` |
| Procedimientos y bitácoras | `Documentos` |
| Bibliografía y tutoriales | `Referencias` |

| Canal | Lo más útil |
|---|---|
| Banco de Pruebas - FAM | `Software y manuales` (SP-275, ECU, UniCal) · `CAD / SolidWorks_banco_SP275.zip` · `Datos celdas` · Evidencias (incluye el péndulo) |
| Banco de Prueba - Brushless | `CAD / Ensamble_final_SolidWorks.zip` · Evidencias: firmware (03), diseño 3D (04) y archivos de impresión (06) |
| Bixler 3 - PX4 - ROS_2 - FlightMode Studio | Evidencias: manual StepTest (01), manual de la app (05), guías (06 a 08) · `Software y manuales` (QGroundControl y simulación) · Morphing Foil en `CAD` y `Documentos` |
| Microturbina UNAQ | `Software y manuales` · `Documentos` (bitácoras, *task cards*) · Evidencias (diagnóstico) |

Los artículos del Morphing Foil están en el equipo de Teams *Morphing Wing*. El código también está en <https://github.com/SHARKxXx369/CUATRIMESTRE_7>.

## 5. Herramientas que se usaron

PX4 v1.17.0 (Pixhawk 6X) · ROS 2 Jazzy sobre Ubuntu 24.04 (Raspberry Pi 5 y WSL2) · QGroundControl · ESP-IDF v6.1 y Arduino (ESP32-S3) · KiCad 10 · SolidWorks · CadQuery y XFOIL (Morphing Foil) · UniCal (ECU del SP-275).

## 6. Para no perder el orden

- Un archivo vive en un solo lugar: no subas copias.
- No muevas las carpetas `Evidencias_…`: los reportes de estadía las citan.
- Los reportes mensuales no van en este equipo; se entregan en el equipo de la asesora de estadías.

Equipo anterior: César Alejandro Duarte Sánchez, Alejandro Flores López y Ruben Torres (septiembre a diciembre de 2026).
