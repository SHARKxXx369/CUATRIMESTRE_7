# Firmware del banco (v3)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

## Arquitectura

El firmware se separa en dos capas:

- **Núcleo** (`comun/banco_core.c`, C puro, sin hardware): seguridad, rampa de throttle, barrido automático, cálculos de potencia y eficiencia, grabación CSV y toda la API web en JSON.
- **Plataforma** (Arduino, ESP-IDF o SITL): lee los sensores en crudo, mueve el ESC, guarda archivos y atiende la red.

Las tres plataformas compilan el **mismo** `banco_core.c`. Lo que se valida en la PC es exactamente lo que corre en la placa.

| Carpeta | Contenido |
|---|---|
| `comun/` | `banco_core.c/.h`, `banco_config.h` (pines, límites, tiempos) |
| `arduino/banco_motores_v3/` | Sketch: `sensores`, `almacen`, `red_web` + copias de `comun` |
| `esp-idf/` | Proyecto ESP-IDF v6.1; usa `comun/` como componente |
| `sitl/` | Planta simulada, 22 escenarios de prueba y servidor web de simulación |

## Ciclo de control (cada 1 ms)

1. Leer las 3 celdas HX711 (si hay dato nuevo), los ADC de voltaje y corriente cada 25 ms y los pulsos de RPM.
2. `banco_paso()`: calcula derivados, avanza el barrido, aplica la rampa (20 %/s) y revisa los límites.
3. Escribir el throttle resultante al ESC (PWM 50 Hz de 14 bits, 1000–2000 µs).

## Seguridad

| Protección | Condición | Acción |
|---|---|---|
| Armado | El throttle se ignora sin armar | — |
| Límite de throttle | 50 % (`THROTTLE_MAX_PCT`) | Recorta |
| Rampa | Sube máximo 2 % cada 100 ms; baja de inmediato | — |
| Failsafe | 3 s sin consultas de la página | Para y desarma |
| Sobrecorriente | I > `imax` durante 300 ms | Para y desarma |
| Voltaje bajo | V < `vmin` durante 500 ms, con throttle > 5 % | Para y desarma |
| Falla de sensor | Sin V/I válidos durante 300 ms con el motor en marcha | Para y desarma |
| Sin sensor de corriente (opción en Ajustes) | Solo para pruebas sin hélice: la corriente no se exige ni se mide | Sin límite de sobrecorriente; la página lo avisa mientras esté activa |
| PARO | Botón en la página | Para y desarma de inmediato |
| Calibración del ESC | Solo desarmado; se cancela sin página (3 s) o a los 2 min | Regresa al pulso mínimo |

## ESC: revisión del PWM y calibración

En **Calibración y ajustes** la página muestra el pulso que manda el firmware y el que mide el propio ESP32 en el GPIO 17 (el pin es salida y entrada a la vez; una interrupción mide cada flanco). Si dice «sin medición», el pin no está oscilando. La calibración del rango (1000–2000 µs) se hace en tres pasos: pulso máximo → conectar la batería del ESC → pulso mínimo → terminar, siempre sin hélice.

## Mediciones

- Empuje: `F = m_C1 · g`
- Torque diferencial: `T = (m_C2 − m_C3) · g · r`, con `r = 2.27 cm` (medido en `03_diseno_3D/ensamble_final/Ensamble Banco.SLDASM`)
- RPM por periodo entre pulsos: `rpm = Δpulsos · 60e6 / (Δt_us · ppr)`
- Potencia eléctrica `V·I`; mecánica `T·ω`; eficiencia `P_mec/P_elec`; `gf/W`

## Hardware (ESP32-S3-DevKitC-1)

| Señal | Componente | GPIO |
|---|---|---|
| Empuje (C1) | Celda de 10 kg + HX711 (DT / SCK) | 4 / 5 |
| Torque A (C2) | Celda de 5 kg + HX711 | 6 / 7 |
| Torque B (C3) | Celda de 5 kg + HX711 | 15 / 16 |
| I2C | BME280 (SDA / SCL) | 8 / 9 |
| Voltaje | Módulo divisor FZ0430 (0–25 V) + 10 kΩ de S a GND (relación 0.125) | 10 (el GPIO 1 de la placa de pruebas quedó dañado) |
| Corriente | ACS758LCB-100B a 3.3 V, salida OU1 directa | 3 (GPIO 1 dio lecturas falsas) |
| ESC | PWM 50 Hz | 17 |
| RPM | Módulo TCRT5000 (IR reflectivo, salida DO) a 3.3 V | 18 |

Voltaje y corriente se leen con el ADC1, promediando 16 muestras cada 25 ms. El ACS758 es ratiométrico: a 5 V da 20 mV/A, así que a 3.3 V da **13.2 mV/A con cero en 1.65 V** (−100 A = 0.33 V, +100 A = 2.97 V) y no necesita divisor. El cero se reajusta solo mientras el motor está desarmado, y un cero fuera de 1.65 V ± 0.25 V se marca como sensor mal conectado. Los factores `kv` y `ki` de la página ajustan la lectura contra un multímetro. La página muestra una línea de diagnóstico con los milivoltios crudos de ambos pines y el cero aprendido del ACS758; si la lectura es inválida, V, I y potencias aparecen como "–". Si el pin de voltaje lee menos de 0.1 V (divisor desconectado o sin batería) o más de 3.1 V (ADC saturado), la lectura de V/I se marca como inválida; con el motor en marcha eso detiene el motor.

**Sensor de RPM (TCRT5000):** se usa la salida digital DO, que baja cuando la marca reflejante pasa frente al sensor; el firmware cuenta flancos de bajada con interrupción y antirrebote de 200 µs. Colócalo a 2–10 mm del buje, pon una marca blanca o reflejante sobre fondo oscuro, ajusta el potenciómetro del módulo hasta que su LED cambie con la marca y configura `ppr` = número de marcas. Tápalo de la luz directa: el infrarrojo del sol lo satura.

**Alimentación:** HX711, BME280 y TCRT5000 a 3.3 V (sus salidas van directo al ESP32); el ACS758 también a 3.3 V (el vendedor lo especifica de 3 a 5.5 V; su precisión nominal está dada a 5 V, por eso se ajusta con `ki`); el FZ0430 no necesita alimentación.

## Mejora: mediciones ambientales (BME280)

El requerimiento original era medir corriente, voltaje, empuje y torque. Como mejora se agregó un **BME280** por I2C (dirección 0x76 o 0x77) que mide temperatura, humedad y presión cada segundo.

- Densidad del aire húmedo: `rho = (p - pv)/(287.05·T) + pv/(461.5·T)`, con la presión de vapor `pv` calculada por Tetens.
- Empuje normalizado a aire estándar: `F_norm = F · 1.225 / rho`. Permite comparar pruebas hechas en días o lugares distintos.
- La página los muestra en tarjetas. `barrido.csv` también agrega estas columnas, con la lectura ambiental al terminar el barrido. El CSV de telemetría agrega `Temp_C`, `Hum_pct`, `Pres_Pa`, `Rho_kgm3` y `Empuje_norm_N`.
- Es informativo: una falla del BME280 nunca detiene el motor. Sin dato vigente, el empuje normalizado queda igual al medido.
- El firmware rechaza un BMP280 (ID 0x58) porque no mide humedad.

## Compilar

**Arduino:** abre `arduino/banco_motores_v3/banco_motores_v3.ino`. Usa el core esp32 3.x, la placa "ESP32S3 Dev Module" y la librería HX711 (bogde).

**ESP-IDF:**
```
cd esp-idf
idf.py set-target esp32s3
idf.py build
idf.py -p COMx flash
```
Ambas versiones guardan la calibración con las mismas claves de NVS, así que se puede cambiar de una a otra sin recalibrar.

## Validación

La validación se hace con el SITL (`sitl/`). Los archivos de Wokwi (`esp-idf/diagram.json`, `sdkconfig.wokwi`, `compilar_wokwi.ps1`) quedan como referencia y ya no se usan.

## Resultados de compilación

| Firmware | Flash | Nota |
|---|---|---|
| Arduino (core 3.3.11) | 1 048 535 B (79 %), ESP32-S3 | Sin warnings; compilado con HX711 de prueba |
| ESP-IDF v6.1 | 967 584 B (62 % de la partición de 1.5 MB), ESP32-S3 | Sin warnings |
