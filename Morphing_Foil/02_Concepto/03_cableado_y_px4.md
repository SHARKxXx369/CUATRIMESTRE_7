# 3. Cableado y configuración de PX4

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Se usan la Pixhawk 6X y PX4 v1.17 que ya tiene el Bixler de la UNAQ. Los parámetros de PX4 citados se verificaron en el código fuente de la v1.17.0 (`control_allocator/module.yaml`, `ActuatorEffectivenessControlSurfaces.cpp`, `fw_mode_manager_params.c` y `mixer_module/output_functions.yaml`).

## 3.1 Diagramas

![Cableado de la versión A](img/cableado_version_A.png)
![Cableado de la versión B](img/cableado_version_B.png)

## 3.2 Asignación de salidas

Se conservan los índices actuales: CS1 es el elevador y CS2 el timón. Así, **FlightMode Studio y el modo StepTest no cambian**, porque el *doublet* sigue usando `elevator_servo_index = 1`. El alerón de un solo canal se divide en izquierdo y derecho.

| Salida | Función PX4 (`PWM_MAIN_FUNCn`) | Superficie (`CA_SV_CSi_TYPE`) | Versión |
|---|---|---|---|
| MAIN1 | 201 (Servo 1) | CS0 = 1, *Left Aileron* (alerón morfante izq.) | A y B |
| MAIN2 | 202 (Servo 2) | CS1 = 3, *Elevator* (sin cambios) | A y B |
| MAIN3 | 203 (Servo 3) | CS2 = 4, *Rudder* (sin cambios) | A y B |
| MAIN4 | 101 (Motor 1) | ESC (sin cambios) | A y B |
| MAIN5 | 205 (Servo 5) | CS4 = 9, *Left Flap* (flap morfante izq.) | B |
| MAIN6 | 204 (Servo 4) | CS3 = 2, *Right Aileron* (alerón morfante der.) | A y B |
| MAIN7 | 206 (Servo 6) | CS5 = 10, *Right Flap* (flap morfante der.) | B |
| MAIN8 | — | Libre | — |

MAIN5 se usa para el flap izquierdo y MAIN6 para el alerón derecho, de modo que los cables de cada lado salgan juntos y el mazo no se cruce. En la versión A, MAIN5 queda libre.

En la Pixhawk 6X, las salidas MAIN están en el conector **I/O PWM OUT**. El módulo de potencia **no alimenta** el riel (+/−) de esas salidas: hay que darle alimentación aparte con un BEC (guía de cableado de la Pixhawk 6X en la documentación de PX4).

## 3.3 Alimentación de los servos

| Elemento | Especificación | Comentario |
|---|---|---|
| UBEC | Conmutado, **6.0 V**, ≥ 5 A continuos, entrada de 2S a 6S | Alimentado de la batería 4S después del módulo de potencia |
| Voltaje del riel | 6.0 V | El KST X08 Plus acepta de 3.8 a 8.4 V, pero el elevador y el timón (servos de 9 g de fábrica) suelen limitarse a 4.8–6.0 V. **No subir a 7.4 V** mientras compartan riel |
| Capacitor | 1000 µF, 10 V, de baja ESR, en el riel de MAIN | Absorbe los picos de corriente de los servos |
| ESC | Desconectar su cable rojo (BEC) del conector de MAIN4 | Evita dos fuentes en paralelo en el riel |
| Corriente estimada | Versión A: 4 servos; versión B: 6 servos | La corriente de bloqueo del KST X08 Plus no está publicada: **medirla**. Con 5 A hay margen para 6 servos micro si no se bloquean todos a la vez |

> Antes de cambiar nada, revisar cómo está alimentado hoy el riel de MAIN en el Bixler de la UNAQ, que ya mueve tres servos.

## 3.4 Mazo de cables

| Tramo | Cable | Longitud | Conectores |
|---|---|---|---|
| Pixhawk → conector de raíz (fuselaje), por canal | Extensión de servo de 3 hilos, 26 AWG, trenzada | ~300 mm | JR/Futaba de 3 pines en la Pixhawk; MPX de 6 pines en la raíz |
| Raíz → servo del alerón (ala) | 26 AWG trenzado, por el canal de 5 mm en x/c = 0.50 | ~450 mm | Soldado al cable de 28 AWG del servo, con termocontráctil |
| Raíz → servo del flap (versión B) | 26 AWG trenzado | ~100 mm | Igual |

**Pines del conector de raíz** (MPX de 6 pines, igual en las dos semialas):

| Pin | Señal | Versión A | Versión B |
|---|---|---|---|
| 1 | GND | Alerón | Alerón |
| 2 | +6 V | Alerón | Alerón |
| 3 | Señal PWM | Alerón | Alerón |
| 4 | GND | Reservado | Flap |
| 5 | +6 V | Reservado | Flap |
| 6 | Señal PWM | Reservado | Flap |

**Caída de voltaje.** El tramo más largo (alerón) suma ~0.75 m de 26 AWG (0.134 Ω/m por conductor, ida y vuelta 0.2 Ω) más ~0.2 m del cable de 28 AWG del servo. Con 1 A da unos 0.3 V: el servo recibe ~5.7 V, aceptable. Si la corriente medida de bloqueo pasa de 1.5 A, usar 24 AWG para el +6 V y la tierra.

**Buenas prácticas:**
- trenzar los tres hilos;
- llevar el mazo de servos lejos de los cables del ESC y del motor (el motor es propulsor y está detrás del ala);
- dejar 30 mm de holgura en la raíz para desmontar el ala;
- marcar los conectores I y D.

## 3.5 Parámetros de PX4

**Comunes a las dos versiones:**

| Parámetro | Valor | Nota |
|---|---|---|
| `CA_SV_CS_COUNT` | 4 (A) / 6 (B) | — |
| `CA_SV_CS0_TYPE` | 1, *Left Aileron* | Cambia el alerón de un solo canal actual |
| `CA_SV_CS3_TYPE` | 2, *Right Aileron* | — |
| `CA_SV_CS0_TRQ_R` / `CA_SV_CS3_TRQ_R` | Los que pone QGC al elegir el tipo | Ajustar si se requiere diferencial |
| `PWM_MAIN_FUNC1/2/3/4/6` | 201 / 202 / 203 / 101 / 204 | Ver 3.2 |
| `PWM_MAIN_MIN1`, `PWM_MAIN_MAX1` (y 6) | 1317 / 1683 µs como punto de partida | ±183 µs ≈ ±22° del servo ≈ ±10° equivalentes. **Se ajustan en la calibración del banco** |
| `PWM_MAIN_DIS1`, `PWM_MAIN_DIS6` | 1500 µs | Alerón neutro con el sistema desarmado |
| `PWM_MAIN_REV` | Según el montaje | Los servos de las dos semialas quedan en espejo; comprobar el sentido en STAB, como en el análisis del 13 de noviembre |

**Solo la versión B (flaps):**

| Parámetro | Valor | Nota |
|---|---|---|
| `CA_SV_CS4_TYPE` / `CA_SV_CS5_TYPE` | 9 (*Left Flap*) / 10 (*Right Flap*) | Sin efecto de par: PX4 no los usa para controlar actitud |
| `CA_SV_CS4_FLAP` / `CA_SV_CS5_FLAP` | 1.0 | PX4 suma `(2·flaps − 1) · escala` a la salida, así que con los flaps en 0 la salida queda en −1, el **extremo mínimo** |
| `PWM_MAIN_FUNC5` / `PWM_MAIN_FUNC7` | 205 / 206 | — |
| `PWM_MAIN_MIN5/7` | ≈ 1500 µs (δ = 0°) | Por eso la posición "−1" se calibra como flap a 0° |
| `PWM_MAIN_MAX5/7` | ≈ 1842 µs (δ ≈ +15°) | +342 µs ≈ +41° del servo. Ajustar en el banco |
| `PWM_MAIN_DIS5/7` | Igual a `PWM_MAIN_MIN` | Flap a 0° con el sistema desarmado |
| `RC_MAP_FLAPS` | Canal del interruptor de flaps | Modos manuales |
| `FW_FLAPS_TO_SCL` | 0.35 (≈ +5°) | Despegue automático |
| `FW_FLAPS_LND_SCL` | 1.0 (+15°) | Aterrizaje automático |

**Limitaciones de PX4 v1.17 que afectan el diseño:**
- Los flaps se mueven con una rampa fija de 0.5 por segundo: de 0 a máximo tardan unos 2 s.
- El código indica que esa función "por ahora solo funciona con flaps dedicados, no con flaperones". Por eso **la versión B no usa los alerones como flaperones**.
- El reflejo de −3° del flap no queda accesible desde el mando de flaps. Si se quiere, se agrega con un trim (`CA_SV_CS4_TRIM`), pero conviene probarlo en el banco.

## 3.6 Lista de verificación antes de volar

1. Riel de MAIN a 6.0 V medido con multímetro y el capacitor instalado.
2. Cable rojo del ESC desconectado.
3. Cada salida mueve la superficie correcta; los alerones se mueven en sentido opuesto y en la dirección correcta en STAB.
4. Flaps (versión B): 0° con el interruptor abajo y +15° arriba, iguales en las dos semialas (diferencia de 1° o menos).
5. Recorrido y tiempo del alerón verificados (unos 0.11 s de extremo a extremo).
6. Conectores de raíz asegurados, cables sin tensión, ala firme.
7. Registrar los parámetros en el ULog del primer vuelo para FlightMode Studio.

## Fuentes

- PX4 v1.17.0, código fuente: https://github.com/PX4/PX4-Autopilot/tree/v1.17.0
- Guía de cableado de la Pixhawk 6X: https://docs.px4.io/main/en/assembly/quick_start_pixhawk6x
- KST X08 Plus, hoja técnica (2021): https://cdn.shopify.com/s/files/1/0759/8009/files/KST_X08_20210614.pdf
