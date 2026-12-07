# Progreso del proyecto

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Última actualización: 27 de noviembre de 2026. El plan refleja el último avance registrado (ensamble final y documentación del firmware, 9 de noviembre de 2026): sigue **sin pruebas con hardware real** (filas 9 y 10). Pendientes que dará el usuario: brazo de torque y cableado definitivo (el sensor de RPM está confirmado: TCRT5000).

## Plan

| # | Tarea | Estado |
|---|---|---|
| 1 | Separar el `.ino` v2 (1698 líneas, un solo archivo) en módulos `.c/.h` | ✅ Hecho |
| 2 | Corregir errores encontrados en la revisión | ✅ Hecho |
| 3 | SITL: planta simulada + pruebas automáticas + servidor interactivo | ✅ Hecho (209/209) |
| 4 | Migrar a ESP-IDF reutilizando el mismo núcleo | ✅ Hecho (compila en v6.1 sin warnings) |
| 5 | Volver a validar con SITL y compilar con `idf.py build` | ✅ Hecho (209/209) |
| 6 | `LEEME.md` por carpeta | ✅ Hecho |
| 7 | `reporte/reporte_estadias.tex` que junte los LEEME | ✅ Hecho (`python reporte/generar_reporte.py --pdf`) |
| 7b | Simulación Wokwi del firmware ESP-IDF | ❌ Descartada: la validación se hace con SITL |
| 7c | Mejora: BME280 (temperatura, humedad, presión, densidad y empuje normalizado) | ✅ Hecho (SITL 155/155 en ese momento; hoy 209/209; compila en Arduino e IDF) |
| 7d | Cambio de hardware: ESP32-S3, ACS758LCB-100B y FZ0430 en lugar de INA226 | ✅ Hecho en firmware; compilado para esp32s3 |
| 7f | Sensores definitivos: 3 HX711 (10 kg + 2 × 5 kg), divisor FZ0430, ACS758-100B, TCRT5000, BME280 | ✅ Firmware y documentación actualizados; detección de divisor desconectado |
| 7j | Revisión del PWM (medición en el propio pin) y calibración guiada del rango del ESC | ✅ Hecho; PWM verificado en la placa: 1000 µs cada 20 ms |
| 7i | ACS758 alimentado a 3.3 V sin divisor (salida OU1): 13.2 mV/A, cero 1.65 V | ✅ Firmware y documentación actualizados |
| 7h | `LEEME.md` en todas las carpetas (26) y anexo del reporte con los de subcarpetas | ✅ Hecho |
| 7g | Ensamble final para imprimir (`03_diseno_3D/ensamble_final/`) | ✅ Revisado: 0 interferencias; brazo 22.7 mm aplicado al firmware. ⏳ Revisar holgura de la hélice y medir las celdas |
| 7e | Prototipo conceptual v4 en SolidWorks | ✅ Geometría inicial; falta detalle y simulación |
| 8 | Completar portada y conclusiones del reporte | ⏳ Te toca: datos personales y resultados reales |
| 9 | Prueba con hardware real (Arduino o IDF) | ⏳ Requiere la placa y los sensores |
| 10 | Prueba de la capa de hardware IDF (HX711 bit-bang, I2C, httpd) en la placa | ⏳ El SITL no la cubre |

## Cómo seguir

1. Después de cambiar cualquier `.md`: `python reporte/generar_reporte.py --pdf`.
2. Después de cambiar `comun/` o `pagina.html`: `python 05_codigo_fuente_y_pruebas/build.py` y luego `python 01_firmware_ESP32/sitl/correr_sitl.py`.
3. Primera prueba en la placa: carga ESP-IDF (`idf.py -p COMx flash monitor`), revisa en el monitor que el BME280 diga "OK", que el chip V/I de la página esté en verde y que el LED del TCRT5000 cambie al pasar la marca, entra a la página, tara y calibra **sin hélice**.

## Arquitectura nueva

```
01_firmware_ESP32/
  comun/        banco_core.c/.h + banco_config.h   ← lógica en C puro, ÚNICA fuente
  arduino/      banco_motores_v3/ (sketch: sensores, almacen, red_web + copias de comun)
  esp-idf/      proyecto ESP-IDF (mismo comun/ como componente)
  sitl/         planta simulada + pruebas + servidor web de simulación
```
Lo que antes estaba mezclado (lógica, hardware y web en un solo archivo) ahora queda así:
el núcleo `banco_core` **no toca hardware**. Recibe lecturas crudas y regresa el throttle y el JSON.
Por eso Arduino, ESP-IDF y SITL corren *exactamente* el mismo código de seguridad.

## Cambios respecto a v2

| Cambio | Por qué |
|---|---|
| Brazo de torque por defecto 5.0 → **3.5 cm** (CAD v3) → **2.27 cm** (ensamble final) | El CAD v3 ponía las celdas a 35 mm y con 5 cm el torque salía 43 % alto; el ensamble final las pone a 22.7 mm. Si la NVS tiene el 5.0 viejo, se corrige al cargar. |
| RPM por **periodo** entre pulsos en lugar de contar pulsos en 250 ms | Con 1 imán, contar daba saltos de 240 RPM. Ahora el error es < 1 %. |
| Indicadores de celda `r1..r3` = "dato fresco en los últimos 500 ms" | Antes era `is_ready()` del instante, casi siempre falso con HX711 a 10 SPS. |
| Escapado JSON de mensajes | Un `"` en un aviso rompía la página. |
| `/config` es "todo o nada" | Antes guardaba la mitad de los campos si uno venía mal. |
| Tara/calibración con timeout | La librería HX711 se quedaba bloqueada para siempre si una celda estaba desconectada. |
| Tara/offset propios en el núcleo | El mismo cálculo en Arduino, IDF y SITL. |
| `build.py` con rutas relativas | Tenía rutas de Linux de otra máquina y no corría en Windows. |
| Contraseña del AP `CAMBIA_ESTA_CLAVE` → `CAMBIA_ESTA_CLAVE` (en `banco_config.h`) | La anterior la adivina cualquiera; quien se conecte puede mover el motor. |
| Validación de `thr` no numérico | Antes `"abc"` se convertía en 0 sin avisar. |

## Validación hecha

- `python 01_firmware_ESP32/sitl/correr_sitl.py` → **22 escenarios, 209 verificaciones, 0 fallas**.
- Prueba de mutación: con el bug viejo del brazo y el failsafe desactivado el SITL **sí falla** (5 fallas), o sea que las pruebas detectan errores reales.
- Sketch Arduino para ESP32-S3 compilado con `arduino-cli` (core esp32 3.3.11): 1 048 535 bytes (79 %). Se compiló con una HX711 *de prueba*; instala la real (bogde) en el IDE.
- Página real + núcleo real + planta simulada: `servidor_sitl.py` responde la API completa.
- ESP-IDF v6.1, target esp32s3: `idf.py build` correcto, binario de 967 584 B (62 % de la partición de 1.5 MB), sin warnings. Usa SPIFFS (2.4 MB) para los CSV y las mismas claves de NVS que Arduino.
- Después de la migración se volvió a correr el SITL: 209/209. ESP-IDF compila `comun/banco_core.c` directamente, no una copia.

## Lo que el SITL NO valida

- Tiempos reales del bus I2C, del HX711 y del WiFi.
- Interferencia eléctrica del ESC sobre las celdas.
- Que la estructura impresa no flexione.
- Bloqueos del servidor web mientras tara (1 s), que en la placa sí detienen el loop. El motor ya está parado, así que no es peligroso.

## Pendientes / ideas (no hechas, por mantenerlo simple)

- Autenticación en la página (hoy solo la protege la contraseña del WiFi).
- HX711 a 80 SPS (pin RATE a VCC en el módulo) → `MUESTREO_MS` podría bajar.
- Guardar offsets de tara en NVS (hoy se tara al arrancar, como en v2).
