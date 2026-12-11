# CUATRIMESTRE_7 — Proyectos de estadía (UNAQ)

**Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**
Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres
TSU en Programación y Sistemas de Aeronaves · Estadía de septiembre a diciembre de 2026

Material técnico de los proyectos desarrollados durante la estadía: código, firmware, diseño de
PCB, datos de prueba y documentación. Cada carpeta tiene su propio `README.md` o `LEEME.md`.

| Carpeta | Proyecto |
|---|---|
| [`App_FlightMode/`](App_FlightMode/) | Modo de vuelo externo **StepTest** (PX4 + ROS 2) para identificar la dinámica longitudinal de un avión Bixler, y la aplicación web **FlightMode Studio** que orquesta los ensayos. Incluye el manual técnico (`manual/main.pdf`). |
| [`Banco_de_Pruebas_FAM/`](Banco_de_Pruebas_FAM/) | Banco de pruebas de empuje del motor SkyPower SP-275: firmware de adquisición ESP32-S3 (Arduino y ESP-IDF), PCB v2 en KiCad y datos de las celdas de carga. |
| [`Banco_de_Pruebas_Brushless/`](Banco_de_Pruebas_Brushless/) | Banco de pruebas para caracterizar palas con motor brushless: firmware ESP32 con núcleo común (Arduino, ESP-IDF y SITL), página web, estructura imprimible y reporte técnico. |
| [`Banco_de_Pruebas_FAM/07_Pendulo_Bifilar_SRA/`](Banco_de_Pruebas_FAM/07_Pendulo_Bifilar_SRA/) | Prueba de péndulo bifilar para el momento de inercia en guiñada de la aeronave SRA (Izz = 271.0 ± 4.4 kg·m²): script de análisis de video, resultados, fotos y reporte técnico. |
| [`Morphing_Foil/`](Morphing_Foil/) | Ala morfante (FishBAC con tendones) para el Bixler 3, proyecto del grupo *Morphing Wing* de Giovanni Vidal Flores: antecedentes, diseño preliminar, simulación XFOIL y CAD paramétrico. |
| [`Estadías/recursos/siguiente_generacion/`](Estadías/recursos/siguiente_generacion/) | Guías para la siguiente generación de estadías (IECSA e IDMA): por dónde empezar, ruta de aprendizaje, ROS 2 y EdgeTX. |
| [`Microturbina_CM14/`](Microturbina_CM14/) | Reporte técnico de inspección y diagnóstico eléctrico de la microturbina Armfield CM14. |

## Qué no está en este repositorio

- Documentos administrativos de la estadía (cartas y reportes mensuales).
- Manuales, software y modelos CAD de fabricantes (SkyPower, UniCal, Armfield), protegidos por derechos de autor.
- Registros de vuelo (ULog) y CSV crudos de gran tamaño, y los registros de la ECU.

## Nota sobre las contraseñas Wi-Fi

Los firmwares de los bancos crean una red Wi-Fi propia. En esta copia la contraseña es
`CAMBIA_ESTA_CLAVE`: cámbiala antes de cargar el firmware, porque cualquier persona conectada a esa
red puede controlar el motor.
