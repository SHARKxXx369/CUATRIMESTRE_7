# SITL (Software-In-The-Loop)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

El SITL compila el núcleo real del firmware (`comun/banco_core.c`) en la PC y lo conecta a un **modelo físico** del banco en lugar de a los sensores. El tiempo es virtual (1 ms por paso), así que 60 s de prueba corren en milisegundos.

## Modelo de la planta

- Motor 2212 de ~920 KV en 4S con hélice de 10": `rpm = 11800 · (thr/50)^0.92 · V/16.6`, con una constante de tiempo de 0.15 s.
- Empuje `k_T · rpm²` y torque `k_Q · rpm²`; eficiencia motor+ESC de 60 %.
- Batería de 16.6 V con resistencia interna de 35 mΩ (el voltaje cae con la carga).
- HX711 a 10 SPS con offset, factor real distinto al del firmware y ruido de ±40 cuentas.
- Divisor FZ0430 y ACS758 entregados como milivoltios con ruido, igual que los lee el ADC. TCRT5000 como pulsos con tiempo interpolado.
- Fallas que se pueden inyectar: celda desconectada, picos, escalones de carga, corriente extra, ADC sin lectura válida, batería baja y flash llena.

## Uso

```
python correr_sitl.py            # pruebas automáticas
python correr_sitl.py --dll      # también compila build/banco_sitl.dll
python servidor_sitl.py          # página real en http://127.0.0.1:8765
```

## Escenarios (209 verificaciones)

| Escenario | Qué verifica |
|---|---|
| Arranque | Celdas listas, tara, brazo 2.27 cm, desarmado |
| Armado y límite | Throttle sin armar rechazado, recorte al 50 %, valores no numéricos |
| Rampa | 20 % a 1 s, 40 % a 2.2 s, bajada inmediata |
| Calibración | Factor dentro de 0.5 % del real, guardado en NVS, celda inválida o muerta |
| Medición a 40 % | RPM < 1 %, empuje < 3 %, torque < 5 %, V e I < 1 %, eficiencia |
| RPM baja | Precisión a 4 % de throttle, regreso a 0 |
| Failsafe | No para antes de 3 s; sí para después, con aviso |
| Sobrecorriente | Ignora un pico de 150 ms; para con uno sostenido |
| Voltaje bajo | Para cuando la batería cae |
| Barrido 10–50 % | 5 puntos, empuje creciente y cercano al real, CSV y grabación ligada |
| PARO en barrido | Corte inmediato, puntos conservados, parámetros inválidos rechazados |
| Filtro de picos | Rechaza un pico de 8 kg; acepta un cambio real de 8 kg |
| Grabación | ~20 líneas/s, corte de celda reportado, descarga bloqueada mientras graba |
| Flash llena | Detiene la grabación con aviso |
| Configuración | Todo o nada, JSON escapado, ruta desconocida |
| ADC sin lectura válida | Ignora un fallo de 150 ms; para el motor con uno sostenido |
| ACS758 | Cero automático, cable invertido sin perder el límite, sensor mal conectado; sin cero válido no inventa corriente al armar |
| Divisor de voltaje | Desconectado: se marca inválido y para el motor en marcha |
| BME280 | Compensación contra el ejemplo de la hoja de datos: 25.08 °C y 100 653 Pa |
| Ambiente | Densidad, empuje normalizado, columnas del CSV; una falla del sensor no para el motor |

**Prueba de mutación:** si se reintroduce el brazo de 5 cm de v2 y se desactiva el failsafe, el SITL reporta 5 fallas. Es decir, las pruebas sí detectan errores reales.

## Límites

El SITL no reproduce tiempos reales de I2C, HX711 y WiFi, ni el ruido eléctrico del ESC, ni la rigidez de la estructura. Tampoco prueba la capa de hardware (`sensores.c`, `red_web.c`); esa se valida en la placa.
