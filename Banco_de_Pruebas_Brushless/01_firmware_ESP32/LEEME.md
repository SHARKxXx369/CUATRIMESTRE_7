# Firmware del banco (v3)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 4 de noviembre de 2026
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
| `sitl/` | Planta simulada, 21 escenarios de prueba y servidor web de simulación |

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
| PARO | Botón en la página | Para y desarma de inmediato |

## Mediciones

- Empuje: `F = m_C1 · g`
- Torque diferencial: `T = (m_C2 − m_C3) · g · r`, con `r = 3.5 cm` (CAD v3)
- RPM por periodo entre pulsos: `rpm = Δpulsos · 60e6 / (Δt_us · ppr)`
- Potencia eléctrica `V·I`; mecánica `T·ω`; eficiencia `P_mec/P_elec`; `gf/W`

## Hardware (ESP32-S3-DevKitC-1)

| Señal | Componente | GPIO |
|---|---|---|
| Celdas C1, C2, C3 | HX711 (DT / SCK) | 4/5, 6/7, 15/16 |
| I2C | BME280 (SDA / SCL) | 8 / 9 |
| Voltaje | FZ0430 + 10 kΩ de S a GND (relación 0.125) | 1 |
| Corriente | ACS758LCB-100B a 5 V + divisor 10 kΩ / 10 kΩ | 2 |
| ESC | PWM 50 Hz | 17 |
| RPM | MH-Sensor-Series a 3.3 V | 18 |

Voltaje y corriente se leen con el ADC1, promediando 16 muestras cada 25 ms. El ACS758 entrega 20 mV/A; tras el divisor son 10 mV/A con cero en 1.25 V. El cero se reajusta solo mientras el motor está desarmado, y un cero fuera de 1.25 V ± 0.25 V se marca como sensor mal conectado. Los factores `kv` y `ki` de la página ajustan la lectura contra un multímetro.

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

## Simulación en Wokwi

Complementa al SITL: el SITL prueba la lógica, y Wokwi prueba el **firmware ESP-IDF completo** sobre una ESP32 emulada (drivers, HX711 por pines, PWM, servidor web).

1. En `esp-idf/` ejecuta `.\compilar_wokwi.ps1`. Compila en `build_wokwi/` con `sdkconfig.wokwi`.
2. Abre la carpeta `esp-idf/` en VS Code y usa F1 → **Wokwi: Start Simulator**.
3. Abre `http://localhost:8180` para ver la página real.

| Parte en `diagram.json` | Pin | Uso |
|---|---|---|
| HX711 `c1` (50 kg) | DT 4 / SCK 5 | Empuje: mueve el slider para simular carga |
| HX711 `c2`, `c3` (5 kg) | 6/7, 15/16 | Torque diferencial |
| Potenciómetros `volt`, `corr` | 1, 2 | Simulan FZ0430 y ACS758; `corr` debe quedar cerca de 1.25 V al arrancar |
| Servo `esc` | 17 | El ángulo muestra el throttle que manda el firmware |
| Botón `rpm` | 18 | Cada clic es un pulso del sensor de RPM |

Diferencias con la placa real:
- Wokwi no soporta el modo punto de acceso. La variante Wokwi se conecta a `Wokwi-GUEST`. **No cargues `build_wokwi` en la placa.**
- Las RPM solo cambian con el botón; no hay motor.

## Resultados de compilación

| Firmware | Flash | Nota |
|---|---|---|
| Arduino (core 3.3.11) | 1 048 535 B (79 %), ESP32-S3 | Sin warnings; compilado con HX711 de prueba |
| ESP-IDF v6.1 | 967 584 B (62 % de la partición de 1.5 MB), ESP32-S3 | Sin warnings |
