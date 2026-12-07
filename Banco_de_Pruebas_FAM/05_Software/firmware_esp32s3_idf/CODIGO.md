# Firmware del banco de empuje — explicación del código

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Firmware en C para **ESP32-S3** con **ESP-IDF v6.1** que:

- lee 3 celdas de carga con amplificadores **HX711**,
- graba cada ensayo en un CSV dentro de la flash interna (**LittleFS**),
- crea su propia red **Wi-Fi** y sirve una **interfaz web** para operar el banco.

Es una reescritura desde cero de `../firmware_esp32s3_arduino/banco/banco.ino`. Conserva lo que hacía el sketch y corrige sus problemas. Cómo usar el banco ya instalado: [GUIA_DE_USO.md](GUIA_DE_USO.md).

---

## 1. Qué cambió respecto al sketch de Arduino

| Tema | Arduino (`banco.ino`) | ESP-IDF (este proyecto) |
|---|---|---|
| Lectura de las HX711 | Una por una con SCK compartido: los 25 pulsos de `scale1` también desplazaban bits en `scale2` y `scale3`, lo que causaba lecturas corruptas o "picos". | Las 3 se leen **a la vez** con un solo tren de pulsos. Funciona con SCK compartido o independiente. |
| Filtro anti-picos | Rechazaba todo salto > 5 kg. Si el empuje real subía de golpe, la lectura **se quedaba congelada**. | Rechaza un pico aislado, pero acepta el salto si la siguiente lectura lo confirma. |
| Frecuencia de muestreo | Fija a 50 ms, duplicando datos si la HX711 iba más lenta. | Se graba **cada conversión real** de las HX711 (10 u 80 por segundo, según el módulo). La interfaz muestra los Hz reales. |
| Archivos | Un solo `/telemetria.csv` que se **sobrescribía** en cada ensayo. | Un archivo por ensayo (`E001_nombre.csv`, `E002…`), con lista, descarga y borrado desde la web. |
| Escritura en flash | En el mismo `loop()` que lee las celdas y atiende la web: una escritura lenta frenaba el muestreo. | Tarea dedicada con una cola de 512 muestras, así el muestreo nunca espera a la flash. |
| Concurrencia | Todo en un `loop()`. Calibrar bloqueaba el servidor con `delay()`. | Tareas de FreeRTOS con mutex y colas (ver §3). |
| JSON | Concatenación de `String`, lo que fragmentaba el heap. | `snprintf` en buffers fijos, sin memoria dinámica salvo la descarga. |
| Interfaz | Monitor y botones básicos. | Además: gráfica de los últimos 30 s, estado de conexión, nombre del ensayo, gestión de archivos y uso de memoria. |

Se conservan las mismas columnas del CSV (`Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N`), así que los scripts de análisis anteriores siguen funcionando. También se usa el mismo espacio NVS (`calib`, claves `f1/f2/f3`) que usaba `Preferences` en Arduino (ver §8).

---

## 2. Estructura del proyecto

```
firmware_esp32s3_idf/
├── CMakeLists.txt          Proyecto (nombre, versión PROJECT_VER)
├── sdkconfig.defaults      Opciones base: ESP32-S3, flash 4 MB, tick 1 ms
├── partitions.csv          Tabla de particiones (app + datos)
├── dependencies.lock       Versión exacta de los componentes externos
├── main/
│   ├── main.c              Arranque: NVS → flash → celdas → Wi-Fi → web
│   ├── Kconfig.projbuild   Menú "Banco de empuje" de menuconfig
│   ├── idf_component.yml   Dependencia: joltwallet/littlefs
│   ├── hx711.c/.h          Driver de bajo nivel de las HX711
│   ├── celdas.c/.h         Muestreo, filtro, tara, calibración
│   ├── registro.c/.h       Ensayos en CSV sobre LittleFS
│   ├── wifi_ap.c/.h        Punto de acceso Wi-Fi
│   ├── servidor_web.c/.h   Servidor HTTP y API JSON
│   └── web/index.html      Interfaz (se incrusta en el firmware)
├── diagram.json            Circuito para el simulador Wokwi
├── wokwi.toml              Configuración de Wokwi (firmware, puerto web)
├── sdkconfig.wokwi         Opciones extra solo para la simulación
├── compilar_wokwi.ps1      Compila la variante de simulación en build_wokwi/
├── test/                   Prueba automática en Wokwi (ver §9)
│   ├── ejecutar_autoprueba.ps1
│   ├── escenario_autoprueba.yaml
│   ├── sdkconfig.autoprueba
│   └── wokwi.toml
├── CODIGO.md               Este documento
└── GUIA_DE_USO.md          Manual de operación
```

`main/autoprueba.c` solo se compila en la variante de prueba.

`build/`, `build_wokwi/`, `build_autoprueba/`, `managed_components/` y `sdkconfig` se generan al compilar (están en `.gitignore`).

---

## 3. Arquitectura

```
          núcleo 1                                 núcleo 0
 ┌──────────────────────────┐   cola (512)   ┌──────────────────────┐
 │ tarea "muestreo" (pri 6) │ ─────────────► │ tarea "escritura"    │ ──► LittleFS
 │  HX711 → kg → filtro     │  muestras      │  (pri 4) CSV + fsync │     /datos/E001.csv
 └────────────┬─────────────┘                └──────────▲───────────┘
              │ s_lectura (mutex)                       │ abrir / cerrar
              ▼                                         │
 ┌──────────────────────────────────────────────────────┴─────────┐
 │ servidor HTTP (tarea de esp_http_server)                       │ ◄── navegador
 │  /api/monitor lee la lectura · /api/tarar envía un comando ──► │     (Wi-Fi AP)
 └────────────────────────────────────────────────────────────────┘
```

Reglas que hacen que esto sea seguro:

1. **Solo la tarea de muestreo toca las HX711.** Tarar y calibrar no leen el bus desde el servidor web: mandan un comando por una cola y esperan la respuesta. Nunca hay dos lecturas simultáneas.
2. **Solo la tarea de escritura toca el archivo abierto.** Abrir y cerrar viajan por la **misma cola** que las muestras. Como la cola es FIFO, al detener un ensayo todas las muestras anteriores ya quedaron escritas antes de cerrar el archivo.
3. El estado compartido (lectura vigente, factores, contadores) se protege con un mutex y se copia completo al leerlo.
4. El muestreo va en el núcleo 1 y el Wi-Fi en el núcleo 0, para que el tráfico de red no meta jitter en las lecturas.

---

## 4. Módulos

### 4.1 `hx711.c` — driver

La HX711 entrega cada dato como 24 bits en complemento a 2, que se leen con pulsos en SCK. Uno o más pulsos extra fijan canal y ganancia para la **siguiente** conversión; aquí se usa 1 pulso extra (canal A, ganancia 128).

- `hx711_canales_listos()`: un canal está listo cuando su DOUT baja a 0.
- `hx711_leer(bus, mascara, crudo)`: genera **un solo tren** de 25 pulsos en los SCK de los canales pedidos y, en cada pulso, lee el DOUT de todos. Con SCK compartido es la única forma correcta de leer. Con SCK independiente solo se pulsa el reloj de los chips listos.
- Los pulsos van dentro de una sección crítica (`portENTER_CRITICAL`): si SCK queda en alto más de 60 µs (por ejemplo, por una interrupción), la HX711 se apaga. La sección dura unos 60 µs.
- Los DOUT tienen pull-up interno: una celda desconectada se ve como "nunca lista" en vez de entregar ruido.

### 4.2 `celdas.c` — muestreo, tara y calibración

Ciclo de `tarea_muestreo`:

1. Atiende un comando pendiente (tarar o calibrar), si lo hay.
2. Espera a que **todas** las celdas activas tengan dato, con un tiempo máximo de `BANCO_HX711_TIMEOUT_MS`. Sondea cada 1 ms gracias a `CONFIG_FREERTOS_HZ=1000`.
3. Lee las listas y convierte a kg: `kg = (crudo − offset) / factor`.
4. Aplica el filtro anti-picos.
5. Publica la lectura para la web y entrega la muestra a `registro` por un callback.

Detalles:

- **Celdas caídas.** Tras 3 timeouts seguidos se deja de esperar a una celda, para que las demás sigan a su ritmo. En cuanto vuelve a responder se reincorpora.
- **En línea / cortes.** Una celda está "en línea" si entregó datos en los últimos `BANCO_UMBRAL_CORTE_MS`. Cada paso de en línea a sin datos cuenta como un *corte*. El contador se reinicia al iniciar un ensayo y se reporta al detenerlo.
- **Tara.** Promedia `BANCO_MUESTRAS_PROMEDIO` lecturas crudas y las guarda como `offset`. Se hace sola al encender, igual que en Arduino, así que **el banco debe encenderse sin carga**. Los offsets no se guardan en flash.
- **Calibración.** Con la celda tarada sin carga y un peso conocido `P` encima:
  `factor = (promedio_crudo − offset) / P`, en cuentas por kg.
  Si el cambio es menor a 1000 cuentas, se rechaza con el mensaje "¿colocaste el peso?". El factor se guarda en NVS y sobrevive a reinicios. Un factor negativo es normal: solo indica la polaridad del cableado.
- **Filtro anti-picos.** Si `|nuevo − último| > BANCO_FILTRO_SALTO_MAX_G`, la muestra queda como *candidata* y se repite el valor anterior. Si la siguiente lectura está cerca de la candidata, el salto es real y se acepta. Con 0 el filtro se desactiva.
- **Empuje.** `Total_kg = C1 + C2 + C3` y `Empuje_N = Total_kg × 9.80665`.

### 4.3 `registro.c` — ensayos en flash

- Monta LittleFS en `/datos` (partición `datos`). LittleFS tolera cortes de energía, a diferencia de FAT.
- **Nombre del archivo:** `E` + número consecutivo guardado en NVS + `_nombre` opcional. El nombre se limpia a `[A-Za-z0-9_-]` y a 24 caracteres como máximo, por ejemplo `E007_34x12_PULL.csv`. Si el archivo ya existe, se toma el siguiente número.
- **Tiempo_ms** se cuenta desde que se pulsó *Iniciar*, a partir de la marca de tiempo de cada lectura real, no de cuándo se escribió.
- **Guardado seguro:** cada `BANCO_SYNC_MS` (1 s por defecto) se hace `fflush` + `fsync`. Un corte de luz pierde como máximo ese intervalo.
- **Detención automática** con un aviso que se muestra en la web cuando:
  - el espacio libre baja de `BANCO_ESPACIO_MINIMO_KB` (lo grabado queda a salvo), o
  - hay 5 errores de escritura seguidos.
- Si la cola se llena (la flash se atrasó más de unos segundos), las muestras se descartan y se cuentan en `descartadas`. Nunca se bloquea el muestreo.
- Los nombres que llegan de la web se validan (`nombre_valido`) para que no se pueda acceder a rutas fuera de `/datos`.
- El ensayo en curso no se puede descargar ni borrar. Los demás sí, incluso mientras se graba.

### 4.4 `wifi_ap.c`

Crea una red WPA2 (SSID y contraseña en menuconfig). La IP de la placa es **192.168.4.1** y entrega IP por DHCP a los dispositivos. Se desactiva el ahorro de energía del Wi-Fi para tener latencia estable, y la potencia se limita a 11 dBm (como en Arduino) para reducir picos de corriente. La configuración vive en RAM; nada de Wi-Fi se guarda en NVS.

### 4.5 `servidor_web.c` — API

| Método | Ruta | Parámetros | Respuesta |
|---|---|---|---|
| GET | `/` | — | Interfaz (`index.html` incrustado) |
| GET | `/api/estado` | — | versión, SSID, IP, clientes, memoria, factores |
| GET | `/api/monitor` | — | kg por celda, total, empuje, en línea, Hz, estado del ensayo, último aviso |
| GET | `/api/ensayos` | — | `{"archivos":[{"nombre","bytes"}]}` |
| GET | `/api/descargar` | `archivo` | el CSV como descarga |
| POST | `/api/tarar` | `celda` (0 = todas, 1-3) | `{"ok","mensaje"}` |
| POST | `/api/calibrar` | `celda` (1-3), `peso` (kg) | `{"ok","mensaje"}` |
| POST | `/api/ensayo/iniciar` | `nombre` (opcional) | `{"ok","mensaje"}` |
| POST | `/api/ensayo/detener` | — | `{"ok","mensaje"}` con el resumen |
| POST | `/api/borrar` | `archivo` | `{"ok","mensaje"}` |

Las acciones usan POST para que un navegador no las repita al recargar. Cualquier ruta desconocida redirige a `/`. Los avisos llevan un `aviso_id`: la interfaz lo compara para mostrar cada aviso una sola vez por pestaña, aunque haya varios dispositivos conectados.

La API también se puede usar desde scripts (Python, MATLAB) conectados a la red del banco, por ejemplo:

```python
import requests, time
B = "http://192.168.4.1"
requests.post(f"{B}/api/tarar?celda=0")
requests.post(f"{B}/api/ensayo/iniciar?nombre=auto")
time.sleep(10)
print(requests.post(f"{B}/api/ensayo/detener").json()["mensaje"])
```

### 4.6 `web/index.html`

HTML, CSS y JS en un solo archivo, sin librerías externas: la red del banco no tiene internet. Se incrusta en el binario con `EMBED_FILES`. La página consulta `/api/monitor` cada 250 ms y espera cada respuesta antes de la siguiente petición, para no apilar solicitudes. Tras 3 fallos seguidos marca "Sin conexión". La gráfica se dibuja en un `<canvas>`.

---

## 5. Configuración (menuconfig)

Barra de ESP-IDF en VS Code → ⚙ **SDK Configuration Editor** → sección **Banco de empuje**. También se puede usar `idf.py menuconfig`.

| Opción | Defecto | Notas |
|---|---|---|
| SSID / contraseña | `BANCO_EMPUJE` / `CAMBIA_ESTA_CLAVE` | **Cambia la contraseña** si el banco se usa fuera del laboratorio. |
| Canal, máx. clientes, potencia | 6, 4, 11 dBm | Sube la potencia si la señal no llega. |
| Pines SCK/DOUT C1-C3 | 4/5, 6/7, 15/16 | Ver §6. |
| Factores por defecto (×100) | los del sketch | Solo se usan si la celda nunca se calibró. |
| Timeout HX711 | 200 ms | Debe ser mayor que el periodo de conversión (100 ms a 10 SPS). |
| Lecturas al tarar/calibrar | 10 | Con 10 SPS son unos 1 s de promedio. |
| Filtro anti-picos | 5000 g | 0 = desactivado. |
| Umbral de corte | 500 ms | |
| Guardado seguro | 1000 ms | |
| Espacio mínimo | 32 KB | |

---

## 6. Pines y PCB

### Asignación recomendada (valores por defecto)

| Celda | SCK | DOUT (DT) | Header DevKitC-1 |
|---|---|---|---|
| C1 | GPIO4 | GPIO5 | J1 pines 4-5 |
| C2 | GPIO6 | GPIO7 | J1 pines 6-7 |
| C3 | GPIO15 | GPIO16 | J1 pines 8-9 |
| VCC de las HX711 | 3V3 | | J1 pines 1-2 |
| GND | GND | | J1 pin 22 / J3 pines 1, 21, 22 |

Por qué estos pines: son **6 pines consecutivos** del mismo lado del DevKit (ruteo sencillo), junto a los pines de 3V3, y ninguno tiene función especial:

| Evitar | Motivo |
|---|---|
| GPIO0, 3, 45, 46 | Pines de arranque (*strapping*): pueden impedir que la placa arranque. |
| GPIO19, 20 | USB nativo (D−/D+): se pierde el puerto USB de programación. |
| GPIO26-32 | Flash interna. |
| GPIO33-37 | PSRAM octal en módulos N8R8/N16R8. |
| GPIO39-42 | JTAG (MTCK/MTDO/MTDI/MTMS). |
| GPIO43, 44 | UART0: monitor serie del puerto "UART". |
| GPIO38 / 48 | LED RGB del DevKitC-1, según la revisión de la placa. |

Las HX711 deben alimentarse a **3.3 V** desde la ESP32 para que sus niveles lógicos sean compatibles.

### PCB v2 (`06_PCB/v2_optimizada`)

La PCB rediseñada usa exactamente la asignación recomendada de arriba: el firmware se carga sin cambiar nada en menuconfig. Ver el `LEEME.md` de esa carpeta.

### PCB v1 (`06_PCB/v1_original_EasyEDA`, Gerbers del 11-sep-2026)

Analizando las pistas de los Gerbers, la placa original conecta:

| Conector | SCK | DT |
|---|---|---|
| J11 | GPIO5 | GPIO6 |
| J12 | GPIO4 | **GPIO20** (USB D+) |
| J13 | GPIO1 | GPIO2 |

Para el rediseño basta con llevar cada conector a los pines de la tabla recomendada. Si se quiere usar la PCB actual sin cambios, configura en menuconfig C1 = 5/6, C2 = 4/20 y C3 = 1/2, pero GPIO20 inutiliza el puerto USB nativo: en ese caso programa y monitorea por el puerto **UART**.

Con SCK compartido (cableado tipo protoboard), pon el mismo GPIO en los tres campos SCK: el driver lo soporta.

---

## 7. Particiones y capacidad

`partitions.csv` está pensado para flash de **4 MB**, el mínimo de cualquier ESP32-S3:

| Partición | Tamaño | Uso |
|---|---|---|
| nvs | 20 KB | Factores de calibración y contador de ensayos |
| factory | 1.5 MB | Firmware (usa ~0.85 MB) |
| datos | ~2.4 MB | Ensayos CSV (LittleFS) |

Cada línea del CSV ocupa ~38 bytes. Capacidad aproximada:

- **10 SPS**: unas **1.8 horas** de grabación.
- **80 SPS**: unos **14 minutos**.

Si tu módulo tiene 8 o 16 MB (dice `N8`/`N16` en la etiqueta del módulo, o `idf.py flash` lo muestra como "Detected flash size"):

1. En menuconfig → *Serial flasher config* → *Flash size*, elige el tamaño real.
2. En `partitions.csv`, agranda `datos`: `0x670000` para 8 MB, `0xE70000` para 16 MB.

Al cambiar la partición `datos`, LittleFS se formatea solo y **se borran los ensayos guardados**.

---

## 8. Compilar y cargar desde VS Code

Requisitos: extensión **ESP-IDF** con ESP-IDF v6.1 instalado (ya está en `C:\Espressif\v6.1`).

1. **Archivo → Abrir carpeta…** → `05_Software/firmware_esp32s3_idf`.
2. En la barra inferior de ESP-IDF:
   - **Target** → `esp32s3` (con *ESP32-S3 chip (via builtin USB-JTAG)* o *via ESP-PROG*, según el cable).
   - **Puerto** → el COM de la placa.
3. **Build** (🔧). La primera vez tarda unos minutos.
4. **Flash** (⚡). Método **UART**.
5. **Monitor** (🖥) para ver los mensajes de arranque (`Red "BANCO_EMPUJE" lista… Abrir http://192.168.4.1`).

O todo junto con *Build, Flash and Monitor* (🔥). Desde una terminal ESP-IDF:

```powershell
idf.py build
idf.py -p COM5 flash monitor     # cambia COM5 por tu puerto; salir con Ctrl+]
```

El DevKitC-1 tiene dos USB. Ambos sirven para cargar y ambos muestran los mensajes del monitor: **UART** usa el chip USB-serie y **USB** usa el USB nativo del S3. Si la carga falla, mantén presionado **BOOT**, pulsa **RST** y suelta **BOOT**.

**Calibración de Arduino.** La partición `nvs` está en la misma posición y tamaño que en Arduino, y se usan las mismas claves. Si al arrancar el monitor muestra los factores que tenías calibrados, se conservaron. Si muestra los valores por defecto o el aviso "NVS con formato distinto", **recalibra las tres celdas**.

---

## 9. Simulación en Wokwi

[Wokwi](https://wokwi.com) simula la ESP32-S3 con las 3 HX711. En la simulación se puede cambiar el peso de cada celda y usar la interfaz web real desde el navegador, sin hardware.

**Diferencia con la placa real:** Wokwi no soporta el modo punto de acceso, así que en la simulación la placa **se conecta** a la red virtual `Wokwi-GUEST` en lugar de crear `BANCO_EMPUJE`. Esto lo activa la opción `BANCO_WIFI_SIMULADOR`, que solo se enciende en la variante compilada con `sdkconfig.wokwi` en `build_wokwi/`. El resto del código es idéntico.

### Primera vez

1. La extensión **Wokwi Simulator** ya está instalada en VS Code. Actívala con **F1 → "Wokwi: Request a New License"**: abre el navegador para iniciar sesión en wokwi.com (es gratuita). La licencia se renueva cada 30 días con el mismo comando.

### Cada vez

1. En una terminal de VS Code, dentro de `firmware_esp32s3_idf`:
   ```powershell
   .\compilar_wokwi.ps1
   ```
2. Abre `diagram.json` en VS Code (se ve el circuito) y usa **F1 → "Wokwi: Start Simulator"**.
3. Espera en el monitor serie el mensaje `SIMULADOR: conectado a Wokwi-GUEST con IP …`.
4. Abre **http://localhost:8180** en tu navegador: es la interfaz del banco.
5. **Haz clic en una HX711** del diagrama para mover su peso (0-50 kg) y ver la respuesta en la interfaz.

### Qué conviene probar

- **Tara:** pon peso, pulsa *Tarar*; la celda debe volver a ~0.
- **Calibración:** la HX711 simulada usa otra escala que la real, así que al principio los kg no coinciden. Tara en 0 kg, pon por ejemplo 10 kg en el simulador, escribe `10` y pulsa *Calibrar*. Después debe marcar 10 kg.
- **Ensayo:** inicia, mueve los pesos, detén, descarga el CSV y revísalo.
- **Celda desconectada:** borra un cable DT en `diagram.json` y verifica el punto rojo, el reporte de cortes y que las otras celdas sigan midiendo.
- **Filtro anti-picos:** un salto grande de peso debe aparecer una lectura después.

### Prueba automática (sin abrir VS Code)

`test/ejecutar_autoprueba.ps1` compila una variante con `BANCO_AUTOPRUEBA` y la ejecuta en **Wokwi CLI**. Dentro de la simulación, `main/autoprueba.c` hace peticiones HTTP reales a la API del propio firmware. Cuando necesita otro peso imprime `AP> PASO n PESO cX kg`, y el escenario `test/escenario_autoprueba.yaml` mueve esa HX711.

Requisitos (una sola vez):

```powershell
iwr https://wokwi.com/ci/install.ps1 -useb | iex     # instala wokwi-cli
setx WOKWI_CLI_TOKEN "<token de wokwi.com/dashboard/ci>"
```

Ejecución (tarda ~1 minuto y el resultado sale al final):

```powershell
.\test\ejecutar_autoprueba.ps1
...
AUTOPRUEBA RESULTADO: 42 OK, 0 FALLAS
```

Qué verifica (42 comprobaciones):

- La interfaz y el estado responden, la flash está disponible y las 3 celdas están en línea a 10 Hz.
- Tara al arrancar, y calibración de cada celda con 10 kg: factor 420.00, que es la escala de la HX711 de Wokwi.
- Totales y empuje en N, tara con carga y sin carga, y rechazo de calibraciones inválidas.
- Un ensayo completo con un salto de 10 a 30 kg:
  - no se puede iniciar dos veces ni descargar o borrar mientras graba;
  - en el CSV descargado, el encabezado es compatible, el tiempo siempre crece, `Total = C1 + C2 + C3` y `Empuje = Total × g` en cada línea, y no hay valores corruptos.
- Numeración `E002.csv` para un ensayo sin nombre, rechazo de rutas `..`, borrado de archivos y redirección de rutas desconocidas.

El plan gratuito de Wokwi limita cada simulación a 5 minutos de tiempo real; la prueba dura ~1 minuto.

### Lo que la simulación no cubre

Ruido eléctrico, la frecuencia real de la HX711 (10/80 SPS), el comportamiento del Wi-Fi real (alcance, varios clientes, modo AP) y la duración de la flash. Para eso hay que probar en el banco.

> No cargues `build_wokwi/` en la placa real: no crearía la red `BANCO_EMPUJE`. Para la placa usa siempre *Build/Flash* normal (`build/`).

---

## 10. Limitaciones y pendientes

- **Falta probarlo en hardware.** Compila sin errores ni warnings con ESP-IDF v6.1 y pasa la prueba automática en Wokwi (§9). Falta verificar en el banco el ruido real, el modo AP con teléfonos y laptops, y grabaciones largas.
- El retraso de una muestra del filtro anti-picos no se pudo distinguir en la simulación, porque el salto cae entre dos lecturas. Conviene confirmarlo en el banco con un golpe controlado.
- La **frecuencia** la fija la HX711: pin RATE a GND = 10 SPS, a VCC = 80 SPS (en muchos módulos es un puente soldable). La interfaz muestra los Hz reales.
- Durante un borrado de sector de flash (decenas de ms) **ambos núcleos** se detienen. A 80 SPS puede perderse alguna conversión, pero la marca de tiempo de las demás sigue siendo correcta. A 10 SPS no ocurre.
- Si una celda no entrega dato en un ciclo, el CSV repite su último valor, igual que en Arduino. Los cortes de señal se reportan al detener el ensayo.
- Los offsets de tara no se guardan: tras un reinicio, el banco se tara solo, así que debe estar sin carga.
- La API no tiene autenticación: cualquiera conectado a la red puede operar el banco. La protección es la contraseña del Wi-Fi.
- `../pc_adquisicion_udp_legacy/adquisicion.py` era para una versión anterior del firmware que enviaba por **UDP**. **No es compatible** ni con `banco.ino` ni con este firmware. Para automatizar, usa la API HTTP (§4.5).
