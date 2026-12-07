# PCB v2: placa de adquisición del banco de empuje

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Placa base del banco de pruebas de empuje del motor SP-275. Recibe tres celdas de carga, las digitaliza con tres módulos HX711 y entrega las lecturas a un ESP32-S3. El ESP32-S3 graba cada ensayo en su memoria flash y lo sirve por Wi-Fi (ver `05_Software/firmware_esp32s3_idf`).

Es un rediseño de la placa original hecha en EasyEDA, que se conserva en `../v1_original_EasyEDA/`. Sigue usando **módulos enchufables**: si un DevKit o un HX711 se daña en el banco, se cambia en segundos sin desoldar nada.

---

## 1. Cómo funciona la placa

```
                      ┌──────────────────────── 5 V ─────────────────────────┐
 7-24 V DC            │                                                      ▼
 ──► J1 ─► F1 ─┬─► D1 ─► C1 ─► U1 TSR 1-2450 ─► C2 ─► D2 ─► +5V ─► ESP32-S3-DevKitC-1
   bornera  polyfuse  │  Schottky     DC-DC 5 V                  Schottky   (J2, J3)
               D3 TVS │                                                      │ 3.3 V (LDO del DevKit)
               a GND  ┘                                                      ▼
                                                     ┌──────────── +3V3 ─────┴───────────┐
                                                     ▼                ▼                  ▼
 Celda 1 ─► GX16 ─► arnés ─► J10 ─► J7 ┤HX711 C1├ J4 ─ SCK GPIO4  / DOUT GPIO5  ─► ESP32-S3
 Celda 2 ─► GX16 ─► arnés ─► J11 ─► J8 ┤HX711 C2├ J5 ─ SCK GPIO6  / DOUT GPIO7  ─► ESP32-S3
 Celda 3 ─► GX16 ─► arnés ─► J12 ─► J9 ┤HX711 C3├ J6 ─ SCK GPIO15 / DOUT GPIO16 ─► ESP32-S3
                                                                         J13 EXP ◄─ GPIO17/18/8/9
```

La placa tiene tres bloques:

1. **Alimentación protegida.** Acepta de 7 a 24 V de una batería, una fuente de banco o el sistema de 12/24 V del banco. Los protege contra cortos, picos y polaridad invertida, y los convierte a 5 V para el DevKit.
2. **Control.** El ESP32-S3-DevKitC-1 genera sus propios 3.3 V con su regulador interno y con ellos alimenta a los tres HX711.
3. **Medición.** Cada celda de carga es un puente de Wheatstone. El HX711 la excita (E+/E-), lee la diferencia de voltaje (A+/A-) con un convertidor analógico-digital de 24 bits y manda el resultado por un bus serie de dos hilos (SCK/DOUT).

El programa del ESP32-S3 que lee, calcula, graba y sirve los datos se explica en el §10.

---

## 2. Por qué cada componente

### 2.1 Entrada y protección

| Ref. | Componente | Función | Por qué este valor |
|---|---|---|---|
| J1 | Bornera Phoenix MKDS 1,5/2-5.08 | Entrada de alimentación | Bornera de tornillo de 5.08 mm: acepta cable de 14 a 26 AWG y no se suelta con la vibración del motor. Lleva serigrafía de polaridad (+/-). |
| F1 | Polyfuse Bourns MF-RHT050 | Protección contra sobrecorriente y cortos | Corriente de sostenimiento de 0.5 A y disparo a ~0.92 A, para 30 V máx. El consumo normal no pasa de ~0.4 A a 7 V (ver §3). Es **rearmable**: al quitar la falla y dejarlo enfriar vuelve a conducir. En el banco no hay que cambiar fusibles. |
| D3 | TVS P6KE30A (unidireccional, 600 W) | Absorbe picos de voltaje | No conduce por debajo de 25.6 V, así que no consume nada con 24 V nominales. Empieza a conducir entre 28.5 y 31.5 V y recorta los picos que genera el arranque del motor o de un relevador en la misma fuente. Si la entrada se conecta **al revés**, el TVS conduce en directo y hace corto controlado: el polyfuse se dispara y nada se daña. |
| D1 | Schottky 1N5819 (1 A, 40 V) | Bloquea la polaridad invertida | Es la segunda barrera contra conectar al revés, en serie con la entrada. Se eligió Schottky porque solo cae ~0.3-0.45 V, contra ~0.9 V de un 1N4007. Eso deja más margen con 7 V de entrada. |
| C1 | 47 µF / 50 V electrolítico | Reserva de energía en la entrada del convertidor | Estabiliza la entrada del TSR cuando la fuente está lejos (cables largos = inductancia). 50 V es el doble del máximo de operación, el margen típico para electrolíticos. |

### 2.2 Conversión a 5 V

| Ref. | Componente | Función | Por qué este valor |
|---|---|---|---|
| U1 | TRACO TSR 1-2450 | Convertidor DC-DC de 6.5-36 V a 5 V / 1 A | Tiene el mismo tamaño y pines que un 7805, pero es conmutado con eficiencia de hasta ~94 %. Un 7805 lineal con 24 V de entrada y 0.4 A disiparía (24 - 5) × 0.4 ≈ **7.6 W** y necesitaría disipador. El TSR disipa menos de 0.5 W y no lo necesita. Es de grado industrial (-40 a +85 °C) y está protegido contra cortos en la salida. |
| C2 | 47 µF / 16 V electrolítico | Reserva de energía a la salida | El ESP32-S3 consume picos de corriente de ~300-500 mA en microsegundos al transmitir por Wi-Fi. C2 entrega esos picos para que el voltaje no baje y el ESP32 no se reinicie (*brownout*). |
| D2 | Schottky 1N5819 | Separa la fuente del USB | Si el DevKit está conectado a la computadora y a la vez a la fuente, el USB y el TSR quedarían unidos. D2 deja pasar corriente solo del TSR al DevKit, así que **nunca entra corriente del USB al convertidor**. El DevKit recibe ~4.6 V, suficiente para su regulador de 3.3 V. |
| R1 + D4 | 1 kΩ + LED verde de 3 mm | Indicador de encendido | Prende cuando llegan 5 V al DevKit. Con (4.6 V - 2.1 V) / 1 kΩ ≈ 2.5 mA se ve bien sin desperdiciar corriente. |

### 2.3 Control y medición

| Ref. | Componente | Función | Por qué |
|---|---|---|---|
| J2, J3 | Tiras hembra 1×22, 2.54 mm | Base para el ESP32-S3-DevKitC-1 | El DevKit es enchufable. Trae USB para programar, regulador de 3.3 V, botones de BOOT/RESET y antena certificada. Integrar el chip en la placa obligaría a ensamblar piezas de montaje superficial (SMD) y a validar el radio. |
| J4-J6 | Tiras hembra 1×4 | Lado digital de cada HX711 (GND, DT, SCK, VCC) | Los módulos HX711 también son enchufables. |
| J7-J9 | Tiras hembra 1×6 | Lado de celda de cada HX711 (E+, E-, A-, A+, B-, B+) | Solo se usa el canal A (ganancia de 128, la de mayor resolución). El canal B queda sin conectar. |
| C3-C5 | 100 nF cerámicos | Desacoplo local de cada HX711 | Los módulos traen sus propios capacitores, pero el riel de 3.3 V es compartido con el Wi-Fi del ESP32. Un capacitor junto a cada módulo filtra ese ruido justo donde entra al convertidor analógico. Es una medida barata que mejora la estabilidad de las lecturas. |

**Por qué los HX711 van a 3.3 V y no a 5 V:** el ESP32-S3 no tolera 5 V en sus pines. Alimentando el HX711 a 3.3 V, la señal DOUT llega ya con el nivel correcto y no hace falta convertir niveles. A cambio, el puente de la celda se excita con un poco menos de voltaje, y la señal baja en la misma proporción. La medición es *ratiométrica*: el HX711 compara la señal contra su propia excitación, así que la calibración absorbe ese cambio y la exactitud no se ve afectada.

**Por qué esos pines del ESP32-S3:**

| Celda | SCK | DOUT |
|---|---|---|
| C1 | GPIO4 | GPIO5 |
| C2 | GPIO6 | GPIO7 |
| C3 | GPIO15 | GPIO16 |

- Coinciden con los valores por defecto del firmware ESP-IDF (`menuconfig` → *Banco de empuje*), así que no hay que modificar el código.
- Son pines 4 a 9 consecutivos de la tira J1 del DevKit, junto a los módulos, y por eso las pistas son muy cortas.
- Se evitaron los pines que causan problemas en el ESP32-S3:
  - pines de arranque (*strapping*): GPIO0, 3, 45 y 46,
  - USB nativo: GPIO19 y 20 (la v1 usaba GPIO20),
  - PSRAM octal de los módulos N16R8: GPIO35-37,
  - JTAG: GPIO39-42.

### 2.4 Conectores externos

| Ref. | Componente | Función | Por qué |
|---|---|---|---|
| J10-J12 | JST-XH B5B-XH-A (5 pines, con traba) | Llegada de cada celda | La traba mecánica evita que el arnés se suelte con la vibración. Clasificado para 3 A. Pines: 1 E+, 2 E-, 3 A+, 4 A-, 5 malla. |
| — | Conector de aviación GX16 de 5 pines (en la caja) | Unión desmontable con el cable de la celda | Cuerpo metálico roscado: soporta vibración, polvo y conexiones repetidas. El arnés une cada GX16 con su JST. |
| J13 | Tira macho 1×6 "EXP" | Expansión | 3V3, GPIO17, GPIO18, GPIO8, GPIO9 y GND. GPIO17/18 son los pines por defecto de la UART1 del ESP32-S3 y GPIO8/9 se usan comúnmente para I2C. Sirve para agregar después un sensor de RPM (pulsos o UART) o de temperatura (I2C) sin rediseñar la placa. |

**Malla del cable:** el pin 5 del JST lleva la malla del cable de la celda a GND en un solo punto, la placa. En el extremo de la celda la malla se deja sin conectar: si se aterriza en ambos extremos se forma un lazo de tierra que capta el ruido de la ignición del motor.

### 2.5 Mecánica

- **4 barrenos M3 sin metalizar** en las esquinas. No van conectados a GND, para que el chasis del banco no forme un segundo camino de tierra.
- **Contorno cerrado de 104 × 66 mm con esquinas redondeadas.** La v1 tenía el contorno abierto, y eso puede hacer que el fabricante rechace el archivo.

---

## 3. Consumo estimado

| Carga | Corriente típica a 5 V | Pico |
|---|---|---|
| ESP32-S3 con Wi-Fi en modo AP | ~100-150 mA | ~350-500 mA (ráfagas de transmisión) |
| 3 × HX711 (más el puente de cada celda) | ~3 × 5-10 mA | — |
| LED de encendido | ~2.5 mA | — |
| **Total** | **~130-180 mA** | **~0.5 A** |

Corriente en la entrada, considerando una eficiencia de ~90 % del TSR:

| Entrada | Corriente típica | Pico |
|---|---|---|
| 7 V | ~0.10-0.14 A | ~0.4 A |
| 12 V | ~0.06-0.08 A | ~0.23 A |
| 24 V | ~0.03-0.04 A | ~0.12 A |

Todo queda por debajo de los 0.5 A del polyfuse y del 1 A del TSR, con buen margen. *Son estimaciones de hoja de datos: conviene medir el consumo real con el banco operando.*

---

## 4. Diseño de la placa (layout)

```
 ┌──────────────────────────────────────────────────────────────────────┐
 │ H1   F1  D1      │JST│  ┌──HX711 C1──┐   │  ANTENA (sin cobre)  │  H2 │
 │ J1   D3          │C1 │  │            │   ├──────────────────────┤     │
 │ 7-24V  C1  U1    │JST│  ┌──HX711 C2──┐   │  ESP32-S3-DevKitC-1  │     │
 │        C2        │C2 │  │            │   │   J2 (J1)   J3 (J3)  │     │
 │     D2           │JST│  ┌──HX711 C3──┐   │                      │     │
 │ R1 D4 PWR        │C3 │  │            │   │                      │     │
 │ H3  BANCO FAM v2.0      EXP (J13)        │         USB          │  H4 │
 └──────────────────────────────────────────────────────────────────────┘
   alimentación          celdas     medición          control
```

| Decisión | Motivo |
|---|---|
| DevKit vertical: antena arriba, USB abajo | La antena queda en la orilla y sobre una **zona sin cobre** (el cobre bajo la antena reduce el alcance del Wi-Fi). Los conectores USB quedan en la orilla opuesta y el cable entra sin estorbar. |
| Flujo de izquierda a derecha: fuente → celdas → HX711 → ESP32 | Cada bloque solo se conecta con su vecino. El convertidor conmutado queda en el extremo contrario a los HX711, lejos de las señales analógicas. |
| Señales analógicas (E±, A±) muy cortas | Las pistas de JST a HX711 miden menos de 10 mm. La señal de una celda es de apenas unos milivoltios, y cuanto más corta la pista, menos ruido capta. |
| SCK/DOUT directos a la tira J1 | Pistas cortas y sin cruces. El ruteo completo no necesitó **ninguna vía**. |
| Plano de GND en ambas caras | Retorno de baja impedancia, blindaje contra el ruido del motor y mejor disipación. Los pads de GND usan alivio térmico para que se puedan soldar con cautín. |
| Pistas de 0.8 mm en alimentación y 0.4 mm en señal | 0.8 mm en cobre de 1 oz soporta de sobra la corriente de la placa, que es menor a 1 A, con caída de voltaje despreciable. 0.4 mm es amplio para señales digitales y fácil de fabricar y reparar. |
| Solo componentes de inserción (THT) | Se pueden soldar a mano con cautín, revisar a simple vista y reparar en el taller. |

**Reglas de diseño:**

| Regla | Valor |
|---|---|
| Separación mínima | 0.25 mm; 0.3 mm en la clase *Potencia* |
| Vías | 0.8 mm de diámetro / 0.4 mm de barreno (el ruteo final no las usa) |
| Separación del cobre al borde | 0.5 mm |

Todas están dentro de las capacidades estándar de JLCPCB y PCBWay.

**Verificación:**
- DRC: 0 errores y 0 conexiones pendientes.
- ERC del esquemático: 0 errores.
- Paridad entre esquemático y placa: 0 diferencias.

---

## 5. Qué cambió respecto a la v1

| Tema | v1 (EasyEDA) | v2 |
|---|---|---|
| Pines de las celdas | GPIO 1/2, 4/20 y 5/6. No coinciden con ningún firmware, y GPIO20 es el USB D+ | 4/5, 6/7 y 15/16: los valores por defecto del firmware ESP-IDF |
| Capas | Todo en la cara superior, sin plano de tierra | 2 capas con GND en ambas y ruteo sin vías |
| Pistas | 0.38 mm, también en alimentación | 0.8 mm en alimentación y 0.4 mm en señal |
| Alimentación | Módulo MB102 sin protección | Polyfuse, TVS, protección de polaridad, TSR 1-2450 y aislamiento del USB |
| Antena Wi-Fi | Sobre cobre | En la orilla, sobre una zona sin cobre |
| USB del DevKit | Hacia el interior de la placa | En la orilla, accesible |
| Celdas | Bornera de 4 pines, sin malla | JST-XH de 5 pines con traba y malla, más GX16 en la caja |
| Montaje | Sin barrenos | 4 barrenos M3 |
| Contorno | Abierto | Cerrado, con esquinas redondeadas |
| Tamaño | 132 × 83 mm | 104 × 66 mm (-37 % de área) |
| Extras | — | LED de encendido, desacoplo por HX711 y conector de expansión |

---

## 6. Limitaciones y precauciones

- **No conectar al bus aeronáutico de 28 V.** El TVS P6KE30A empieza a conducir desde 28.5 V. Con 28 V nominales, más las variaciones del bus, se calentaría y haría disparar el polyfuse. Para usar 28 V hay que cambiar D3 por un **P6KE39A** (no conduce por debajo de 33.3 V). El TSR acepta hasta 36 V, así que no hay que cambiarlo.
- **Con picos grandes, el TVS recorta a ~41 V,** un poco más de los 36 V que acepta el TSR. Para los picos de una fuente de banco o batería es suficiente, porque el polyfuse limita la energía. Para un entorno con transitorios severos (cargas inductivas grandes en la misma línea) convendría agregar un filtro LC en la entrada.
- **Separación entre las tiras del DevKit:** 25.4 mm, igual que la v1. **Mídela en tu tarjeta** antes de fabricar: algunos clones usan otra separación.
- **Módulos HX711:** se supone el módulo verde común, con filas a 20.32 mm y pines GND-DT-SCK-VCC / E+-E- A- A+ B- B+. Confírmalo en tus módulos.
- **Frecuencia de muestreo:** el módulo HX711 sale de fábrica a 10 muestras por segundo. Para 80 muestras por segundo hay que llevar el pin RATE (pin 15 del chip) a VCC. En la mayoría de los módulos eso implica cortar la pista que lo une a GND y soldar un puente; revisa tu módulo antes. El firmware graba cada conversión y muestra la frecuencia real en la interfaz.

---

## 7. Armado y primera prueba

**Orden de soldadura** (de lo más bajo a lo más alto, para que la placa se apoye plana):

1. R1, D1, D2, D3.
2. C3-C5, D4 y F1.
3. C1, C2 y U1.
4. J1 y los JST.
5. Las tiras hembra.

**Cuidar la polaridad de:**

| Componente | Cómo identificarla |
|---|---|
| C1, C2 | Pata larga = +. La franja del cuerpo marca el −. |
| D1, D2, D3 | La franja del diodo es el cátodo, marcado "K" en la serigrafía |
| D4 | Pata larga = ánodo |
| U1 | Pin 1 = Vin, en el pad cuadrado |

**Prueba antes de enchufar el DevKit:**

1. **Medición en frío:** sin módulos y sin alimentar, mide con el multímetro entre +5V y GND, y entre la entrada y GND. No debe haber corto.
2. **Primer encendido:** alimenta con 12 V usando una fuente de banco con límite de corriente de 200 mA. El LED debe encender y el consumo sin carga debe ser de unos 10-20 mA.
3. **Voltajes:** en el pin 5V de J2 deben leerse ~4.5-4.8 V (por la caída de D2).
4. **Polaridad invertida (opcional):** con límite de corriente, invierte la entrada. La placa no debe encender y no debe dañarse nada.
5. **Con el DevKit:** enchúfalo, enciende y confirma que aparece la red Wi-Fi `BANCO_EMPUJE`. Mide que el pin 3V3 tenga ~3.3 V.
6. **Con los HX711:** enchufa los módulos y las celdas. En la interfaz web, los tres indicadores de celda deben ponerse verdes. Haz la tara y la calibración (ver `GUIA_DE_USO.md` del firmware).

---

## 8. Archivos

| Archivo | Contenido |
|---|---|
| `BancoFAM_v2.kicad_pro/.kicad_sch/.kicad_pcb` | Proyecto de KiCad 10 (esquemático y placa enlazados) |
| `BancoFAM.kicad_sym` | Símbolos propios: tiras del DevKit, HX711 y celda |
| `fabricacion/BancoFAM_v2_gerbers.zip` | El archivo que se sube a JLCPCB o PCBWay |
| `fabricacion/ensamble/` | BOM y posiciones; en `JLCPCB/` en el formato de su servicio de ensamble |
| `fabricacion/docs/` | Esquemático en PDF, caras de la placa en PDF, modelo STEP y renders |
| `scripts/` | Generadores: `diseno.py` es la fuente única de componentes, redes y posiciones |

Para regenerar todo después de cambiar `scripts/diseno.py`:

```powershell
.\scripts\generar_todo.ps1
```

Este script genera el esquemático, coloca los componentes, rutea con Freerouting, vierte los planos de GND, corre el DRC y la paridad con el esquemático, y exporta los archivos de fabricación.

### Abrirlo en Altium Designer

1. File → Import Wizard → **KiCad design files** y selecciona `BancoFAM_v2.kicad_pro`.
2. El asistente convierte el esquemático (`.SchDoc`) y la placa (`.PcbDoc`) conservando las redes, el ruteo, los planos y las reglas.
3. Revisa las clases de red en Design → Classes: *Potencia* lleva 0.8 mm de ancho y 0.3 mm de separación.

Si tu versión de Altium no reconoce el formato de KiCad 10, abre el proyecto en KiCad, guárdalo en formato de KiCad 8 y vuelve a importarlo.

### Fabricación sugerida (JLCPCB)

- 2 capas, FR-4, 1.6 mm, cobre de 1 oz, HASL y máscara verde, 5 piezas (el mínimo).
- En la cotización de octubre de 2026, las 5 placas costaron **$7.40 USD** más **$6.34** de envío a México con *Global Standard Direct Line*, unos **$13.74** en total. PCBWay cotizó $33.81 por lo mismo.

---

## 9. Lista de materiales

| Ref. | Cant. | Componente | LCSC | Nota |
|---|---|---|---|---|
| U1 | 1 | TRACO TSR 1-2450 | C6886877 | Comprar en Mouser, DigiKey o TME (original) |
| F1 | 1 | Bourns MF-RHT050 | — | Polyfuse de 0.5 A / 30 V |
| D3 | 1 | P6KE30A | C2848301 | P6KE39A si se usa con 28 V |
| D1, D2 | 2 | 1N5819 | C402218 | Schottky de 1 A / 40 V |
| C1 | 1 | 47 µF / 50 V electrolítico, Ø 6.3 mm, paso 2.5 mm | — | |
| C2 | 1 | 47 µF / 16 V electrolítico, Ø 6.3 mm, paso 2.5 mm | — | |
| C3-C5 | 3 | 100 nF cerámico, paso 5 mm | — | |
| R1 | 1 | 1 kΩ, 1/4 W | — | |
| D4 | 1 | LED verde de 3 mm | — | |
| J1 | 1 | Bornera de 2 pines, 5.08 mm | — | Phoenix MKDS 1,5/2-5,08 o equivalente (KF128 / DG128) |
| J2, J3 | 2 | Tira hembra 1×22, 2.54 mm | — | |
| J4-J6 | 3 | Tira hembra 1×4, 2.54 mm | C2718488 | |
| J7-J9 | 3 | Tira hembra 1×6, 2.54 mm | C40877 | |
| J10-J12 | 3 | JST-XH B5B-XH-A | C157991 | Más 3 carcasas XHP-5 con terminales para el arnés |
| J13 | 1 | Tira macho 1×6, 2.54 mm | — | Opcional |
| Externo | 3 pares | GX16 de 5 pines (macho y hembra) | — | Montados en la caja |
| Externo | 1 + 3 | ESP32-S3-DevKitC-1 y módulos HX711 | — | Los del banco actual |

---

## 10. Firmware del ESP32-S3

El programa está en `05_Software/firmware_esp32s3_idf/`. Está escrito en C con **ESP-IDF v6.1**, el framework oficial de Espressif, y es una reescritura del sketch de Arduino `banco.ino`.

Esta sección resume cómo usa el firmware la placa. Para más detalle:
- [`CODIGO.md`](../../05_Software/firmware_esp32s3_idf/CODIGO.md): explicación completa del código.
- [`GUIA_DE_USO.md`](../../05_Software/firmware_esp32s3_idf/GUIA_DE_USO.md): manual de operación.

### 10.1 Qué hace

1. **Lee las tres celdas** de forma continua, a la frecuencia real de los HX711: 10 u 80 muestras por segundo.
2. **Convierte a kilogramos y a newtons**, filtra los picos de ruido eléctrico y detecta las celdas desconectadas.
3. **Graba cada ensayo** en un archivo CSV propio dentro de la memoria flash del ESP32-S3. No necesita computadora conectada.
4. **Crea su propia red Wi-Fi** (`BANCO_EMPUJE`) y sirve una página web para operar el banco desde un teléfono o una laptop: ver las lecturas en vivo, tarar, calibrar, iniciar y detener ensayos, y descargar o borrar archivos.

### 10.2 Organización del programa

```
              núcleo 1                                    núcleo 0
 ┌────────────────────────────────┐  cola de 512   ┌───────────────────────┐
 │ tarea de muestreo (prioridad 6)│ ─────────────► │ tarea de escritura    │ ──► flash (LittleFS)
 │ HX711 → kg → filtro anti-picos │   muestras     │ CSV + guardado seguro │     /datos/E001_nombre.csv
 └───────────────┬────────────────┘                └───────────────────────┘
                 │ lectura vigente (protegida con mutex)
                 ▼
 ┌────────────────────────────────────────────────┐
 │ servidor web (API JSON + página incrustada)    │ ◄── navegador por Wi-Fi
 │ tarar / calibrar se piden a la tarea de        │
 │ muestreo por una cola (nunca leen el bus)      │
 └────────────────────────────────────────────────┘
```

El programa reparte el trabajo en tareas independientes de FreeRTOS:

- **El muestreo va solo en un núcleo y el Wi-Fi en el otro.** El tráfico de red no retrasa las lecturas.
- **La escritura en flash va en otra tarea, con una cola de 512 muestras.** Una escritura lenta, que puede tardar decenas de milisegundos, nunca detiene la medición. Con 80 muestras por segundo, la cola cubre unos 6 segundos de atraso.
- **Solo la tarea de muestreo toca los HX711.** La página web nunca lee el bus directamente: tarar y calibrar se piden por una cola, así que no puede haber dos lecturas al mismo tiempo.

| Archivo | Responsabilidad |
|---|---|
| `main.c` | Arranque: memoria NVS → flash de datos → celdas → Wi-Fi → servidor web |
| `hx711.c` | Driver de bajo nivel: lee los tres HX711 **al mismo tiempo** con un solo tren de 25 pulsos de reloj (24 bits de dato + 1 pulso que selecciona canal A y ganancia 128) |
| `celdas.c` | Muestreo, conversión a kg, filtro anti-picos, tara, calibración y detección de cortes |
| `registro.c` | Ensayos en CSV sobre LittleFS, numeración automática y guardado seguro |
| `wifi_ap.c` | Punto de acceso Wi-Fi WPA2, IP fija 192.168.4.1 |
| `servidor_web.c` | Servidor HTTP con la API JSON |
| `web/index.html` | Interfaz web con gráfica en vivo. Va incrustada en el firmware y no necesita internet. |
| `Kconfig.projbuild` | Menú de configuración *Banco de empuje* (pines, Wi-Fi, filtros, tiempos) |

### 10.3 De la celda al archivo: los cálculos

1. **Lectura cruda.** Cada HX711 entrega un número de 24 bits con signo, proporcional a la fuerza sobre la celda.
2. **Tara.** Se promedian 10 lecturas sin carga y el resultado se guarda como `offset`. Se hace **sola al encender**, así que **el banco debe encenderse sin carga**. También se puede repetir desde la web, para todas las celdas o una por una.
3. **Calibración.** Con la celda tarada se coloca un peso conocido `P`:

   ```
   factor = (promedio_crudo − offset) / P        [cuentas por kg]
   ```

   El factor se guarda en la memoria NVS y sobrevive a los reinicios. Que sea negativo es normal: solo indica la polaridad del cableado.
4. **Conversión de cada muestra:**

   ```
   kg_i      = (crudo_i − offset_i) / factor_i
   Total_kg  = kg_C1 + kg_C2 + kg_C3
   Empuje_N  = Total_kg × 9.80665
   ```

5. **Filtro anti-picos.** Un salto mayor a 5 kg respecto a la lectura anterior se toma como sospechoso, y se mantiene el valor anterior una muestra. Si la siguiente lectura confirma el nuevo nivel, se acepta. Así se eliminan los picos aislados por ruido de la ignición sin bloquear un cambio real, como el arranque del motor. El umbral se configura y con 0 se desactiva.
6. **Archivo CSV.** Cada ensayo crea su propio archivo: `E001_nombre.csv`, `E002…`. El número es consecutivo y nunca sobrescribe un ensayo anterior. Las columnas son las mismas que en la versión de Arduino, así que los scripts de análisis existentes siguen funcionando:

   ```
   Tiempo_ms,C1_kg,C2_kg,C3_kg,Total_kg,Empuje_N
   ```

   `Tiempo_ms` se cuenta desde que se pulsa *Iniciar*. Cada segundo el archivo se guarda de forma segura en flash (`fsync`): ante un corte de energía se pierde como máximo el último segundo.

### 10.4 Relación con la placa

| Lo que define la placa | Dónde se configura en el firmware |
|---|---|
| C1: SCK GPIO4 / DOUT GPIO5 | `menuconfig` → *Banco de empuje* → Pines (valores por defecto) |
| C2: SCK GPIO6 / DOUT GPIO7 | ídem |
| C3: SCK GPIO15 / DOUT GPIO16 | ídem |
| HX711 alimentados a 3.3 V | Niveles lógicos directos, sin conversión |
| SCK independiente por celda | El driver también funciona con SCK compartido, como en la protoboard original |
| Pull-up interno en DOUT | Una celda desconectada se ve como "sin datos" y se marca con un punto rojo en la web, en vez de mostrar ruido |

**Los pines de la PCB v2 coinciden con los valores por defecto del firmware: se carga tal cual, sin configurar nada.** Si en el futuro se cambia un pin en `scripts/diseno.py`, hay que cambiarlo también en `menuconfig`, y viceversa.

### 10.5 Uso en el banco

1. Encender el banco **sin carga en las celdas**: se hace la tara automática.
2. Conectarse a la red Wi-Fi **`BANCO_EMPUJE`**. La contraseña de fábrica es `CAMBIA_ESTA_CLAVE`: cámbiala en `menuconfig` para uso fuera del laboratorio.
3. Abrir **http://192.168.4.1** en el navegador.
4. Revisar que las tres celdas estén en verde. Tarar si hace falta.
5. Escribir un nombre de ensayo (por ejemplo `34x12_PULL`) y pulsar **Iniciar ensayo**. Al terminar, pulsar **Detener**. El resumen muestra cuántas muestras se grabaron, la duración y si hubo cortes de señal.
6. Descargar el CSV desde la lista de ensayos.

También se puede automatizar desde Python o MATLAB con la API HTTP (`/api/monitor`, `/api/tarar`, `/api/ensayo/iniciar`, `/api/ensayo/detener`, `/api/descargar`). Ver `CODIGO.md` §4.5.

**Capacidad de grabación con flash de 4 MB** (~2.4 MB para datos):
- A 10 muestras por segundo, unas **1.8 horas**.
- A 80 muestras por segundo, unos **14 minutos**.

Con un módulo de 8 o 16 MB se puede ampliar la partición de datos (`CODIGO.md` §7).

### 10.6 Compilar y cargar

Con la extensión **ESP-IDF** de VS Code:

1. Abrir la carpeta `05_Software/firmware_esp32s3_idf`.
2. En la barra inferior de ESP-IDF, elegir el target `esp32s3` y el puerto COM del DevKit.
3. Usar **Build, Flash and Monitor** (🔥).

El monitor muestra `Red "BANCO_EMPUJE" lista… Abrir http://192.168.4.1` cuando todo arrancó.

El proyecto también se puede probar **sin hardware** en el simulador Wokwi, con 3 HX711 virtuales (`compilar_wokwi.ps1`). La prueba automática `test/ejecutar_autoprueba.ps1` hace 42 comprobaciones sobre la API, la tara, la calibración y el contenido de los CSV.

### 10.7 Estado y pendientes

| Aspecto | Estado |
|---|---|
| Compilación | Sin errores ni advertencias con ESP-IDF v6.1. El binario ocupa ~57 % de la partición de la app. |
| Simulación | Pasa la prueba automática en Wokwi |
| Hardware real | **Pendiente:** ruido real con el motor encendido, alcance del Wi-Fi y grabaciones largas |
| Lecturas viejas en el CSV | Si una celda deja de responder, el CSV repite su último valor. Los cortes se reportan al detener el ensayo, pero cada línea no indica qué celda estaba sin datos. Para reportes formales conviene agregar una columna de validez. |
| Seguridad | La API no pide usuario ni contraseña. La protección es la contraseña del Wi-Fi. |
| Tara | Los offsets no se guardan; tras un reinicio el banco se vuelve a tarar solo |
