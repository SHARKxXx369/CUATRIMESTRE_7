# App_FlightMode — modo StepTest (PX4 + ROS 2) e identificación del Bixler

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Identificación longitudinal (periodo corto y fugoide) de un Bixler con doublets de elevador.
El doublet lo genera un modo de vuelo externo de PX4 escrito en ROS 2 (`step_test_mode`), y
**FlightMode Studio** orquesta las terminales, diseña los parámetros y procesa los datos.

Plataforma: Pixhawk 6X con PX4 v1.17.0 · Raspberry Pi 5 (8 GB) con ROS 2 Jazzy · Micro XRCE-DDS por
TELEM2 · QGroundControl en Windows 11 · SITL en WSL2 (Ubuntu 24.04, Gazebo `gz_rc_cessna`).

## Estructura

```text
App_FlightMode/
├── README.md                 este archivo
├── manual/                   documento LaTeX completo
│   ├── main.tex              teoría, instalación, implementación, ensayos, hallazgos
│   ├── referencias.bib       bibliografía (BibTeX, estilo unsrt)
│   ├── main.pdf              compilado (latexmk -pdf -bibtex main.tex, dentro de manual/)
│   └── figuras/              gráficas incluidas en el manual (pruebas en vuelo)
├── docs/
│   ├── GUIA_PX4_ROS2_MODOS.md   guía práctica: qué es PX4/ROS 2 y cómo crear un modo nuevo
│   ├── CONEXION_RASPBERRY.md    conectarse a la Pi en campo desde laptop o teléfono
│   └── referencia/              material previo y de consulta (guía de septiembre, PDF de modos)
├── ros2/                     paquetes ROS 2 (se copian a ~/ros2_ws/src/)
│   ├── step_test_mode/       el modo StepTest (código vigente, igual al de WSL)
│   └── mi_modo_fw/           plantilla mínima para crear un modo nuevo
├── studio/                   FlightMode Studio (app web) — manual en studio/README.md
├── firmware/                 PX4 v1.17.0 para Pixhawk 6X con dds_topics.yaml corregido
├── ensayos/                  ensayos: ULog, registros, procesado y ANALISIS.md por fecha
└── instaladores/             QGroundControl para Windows
```

## Por dónde empezar

| Quiero… | Ir a |
|---|---|
| Usar la app (SITL o hardware) | [`studio/README.md`](studio/README.md) → *Inicio rápido* |
| Entender PX4/ROS 2 y crear un modo | [`docs/GUIA_PX4_ROS2_MODOS.md`](docs/GUIA_PX4_ROS2_MODOS.md) |
| Compilar o instalar `step_test_mode` | [`ros2/README.md`](ros2/README.md) |
| Conectarme a la Raspberry Pi en campo (laptop o teléfono, sin teclado) | [`docs/CONEXION_RASPBERRY.md`](docs/CONEXION_RASPBERRY.md) |
| Flashear la Pixhawk | [`firmware/LEEME.md`](firmware/LEEME.md) |
| Teoría, ecuaciones y procedimiento completo | [`manual/main.tex`](manual/main.tex) (PDF: `manual/main.pdf`) |

## Estado (2026-11-27)

- **SITL validado** desde la app el 2026-10-09 y de nuevo el 2026-10-15 (regresión tras mover el
  proyecto a `D:\ESCUELA\...`):
  - secuencia completa;
  - doublets limpios en el ULog;
  - ABORTAR;
  - procesamiento de datos y ZIP.
- **Raspberry Pi 4 preparada:**
  - Ubuntu 24.04 y ROS 2 Jazzy;
  - `step_test_mode` compilado;
  - UART `/dev/ttyAMA0`;
  - app que arranca sola;
  - acceso por cable, Wi-Fi o la red propia `FlightMode` ([`docs/CONEXION_RASPBERRY.md`](docs/CONEXION_RASPBERRY.md)).
- **Primeros vuelos (2026-10-16)**, tres vuelos reales del Bixler con la Pi 4:
  - enlace TELEM2 con los 12 tópicos;
  - aborto por trim y *handoff* a LOITER validados;
  - **todavía no hubo ningún doublet**;
  - en el vuelo 3, PX4 retiró StepTest por falta de respuesta (*failsafe* → RTL): los mensajes
    PX4 → Pi se degradaron en vuelo.

  Análisis, ULog y gráficas en [`ensayos/hardware_2026-10-16/ANALISIS.md`](ensayos/hardware_2026-10-16/ANALISIS.md).
- **Lanzamientos del 22 y 23 de octubre** (logs 201–229), sin StepTest (modos MANUAL y STAB):
  - **dos pérdidas de control con impacto el 23 de octubre** (logs 226 en STAB y 229 en MANUAL), además de tres lanzamientos fallidos;
  - causa más probable, aún sin confirmar: **vuelo por debajo de la velocidad de pérdida** (CAS de 5–8 m/s con `FW_AIRSPD_STALL` = 7);
  - descartados: pérdida de RC, mando invertido, nodo ROS 2 y viento fuerte;
  - hallazgos: Pitot con offset en reposo (−2 a −4 m/s), `create entities failed` del agente DDS (log 228) y `manual_control_signal_lost` en banco (log 222);
  - los logs del 22 de octubre (ids 169–222) siguen **sin analizar**;
  - análisis y gráficas en [`ensayos/hardware_2026-10-22_23/ANALISIS.md`](ensayos/hardware_2026-10-22_23/ANALISIS.md).
- **Mejoras tras los vuelos**, validadas en SITL e instaladas en la Pi 4:
  - **monitor de enlace PX4 → Pi** (tarjeta, aviso rojo y `logs/<fecha>_enlace.log`);
  - **motivo de salida** del modo e informe del trim cada 5 s;
  - **V₀ automática** (`airspeed_baseline_from_current`);
  - aceptación de los escalones del timesync.

  SITL con viento **no es representativo**: el sensor de airspeed simulado ignora el viento.
  El mundo `studio/config/worlds/pirrupista.sdf` queda solo como referencia.
- **Vuelo del 6 de noviembre** (logs 234–242), sin StepTest:
  - **un solo vuelo de 4 min en STAB** (log 242), con buen lanzamiento a motor completo;
  - **pérdida del ala derecha en el giro final** a baja altura (CAS ≈ 5 m/s, viento de cola,
    `fd_roll`); el piloto la recuperó y aterrizó;
  - **el avión necesita ≈ 27 % de alerón izquierdo para volar recto** (momento de alabeo a la
    derecha constante): corregir mecánicamente antes de volar;
  - el pitot sigue sin recalibrar; aviso de interferencia magnética;
  - los logs 234 y 240 no fueron lanzamientos sino el avión manipulado en tierra.

  Análisis en [`ensayos/hardware_2026-11-06/ANALISIS.md`](ensayos/hardware_2026-11-06/ANALISIS.md).
- **Raspberry Pi 5** (12 nov) en lugar de la Pi 4, con la misma microSD: enlace DDS con la
  Pixhawk por `/dev/ttyAMA0` a 921600 verificado y StepTest registrado. Parámetros de la Pi
  corregidos: el índice del elevador era **2 (timón en el Bixler)** y pasó a **1**; amplitud del
  doublet 0.5 → 0.05; V₀ automática; `airspeed_min_mps` 8 → 11.
- **Mejoras del 12 nov**, validadas en SITL y WSL e instaladas en la Pi 5:
  - **aborto por envolvente de vuelo** en el nodo (CAS < 10 m/s, |alabeo| > 45°, |cabeceo| > 30°
    durante 0.5 s → HOLD);
  - diagnóstico del índice de servo contra la Pixhawk (ULog), límites de vuelo con **modo banco**
    y UART ocupado;
  - **monitor de alimentación** de la Pi; sincronización de la hora desde el navegador;
  - **Revisar vuelo** (triage de ULog) y **descarga de logs de la Pixhawk** por USB desde la app.
- **Vuelo del 13 de noviembre: pérdida del Bixler 3** (logs 243–256, descargados por USB), sin StepTest:
  - entre los logs 245 y 246 se cambió `PWM_MAIN_REV` de 7 a 0 (se quitó la inversión de las
    salidas 1–3) y `SENS_DPRES_OFF` de 32.06 a 29.91;
  - **log 256, lanzamiento final (3 s en el aire, impacto):** con el motor al 100 % y el RC sin
    pérdidas, STAB mandó el elevador a tope hacia «bajar la nariz» y el cabeceo siguió subiendo
    (+55° a los 0.25 s, +83° a 1 s); el avión entró en pérdida, rodó a 178° y cayó. Es la firma de
    un **elevador invertido**, no una falla de motor ni de enlace;
  - causa probable: el cambio de `PWM_MAIN_REV` (o de la mecánica del servo) sin repetir la
    prueba de sentidos;
  - la CAS marcó −12 a −17 m/s al lanzar: **mangueras del pitot posiblemente cruzadas**;
  - `PWM_MAIN_REV = 0` también afecta alerón y timón: verificar sus sentidos en el avión nuevo;
  - **lista de comprobación obligatoria antes de cada lanzamiento** (MANUAL y STAB, pitot en
    reposo ≈ 0 y positivo al soplar), a repetir tras cualquier cambio de `PWM_MAIN_REV`, `CA_SV_*`
    o de la mecánica.

  Análisis en [`ensayos/hardware_2026-11-13/ANALISIS.md`](ensayos/hardware_2026-11-13/ANALISIS.md).
- **Hardware pendiente:**
  - revisar la aeronave tras los impactos (CG, centrado lateral, alas y alerones, juego de superficies) y recalibrar el Pitot;
  - antes de volver a volar: lanzar con motor a fondo y mantener CAS ≥ 11–12 m/s (límite de pérdida 7 m/s); entrar a STAB solo con velocidad y altura;
  - probar el enlace TELEM2 con el motor encendido en tierra; cable corto y trenzado;
  - volar StepTest con viento < 4–5 m/s (V₀ automática ya activa en la Pi 5);
  - en la Pi, una vez: `sudo bash ~/App_FlightMode/studio/tools/permitir_hora.sh` (botón de hora);
  - enlace de QGC por telemetría (módulo de TELEM1);
  - RC por SBUS;
  - verificar físicamente que el índice 1 mueve el elevador (QGC → Actuators) y calibrar δe = f(u);
  - revisar el integrador de *pitch rate* del Bixler en crucero;
  - el YAML de la Pi define 23 parámetros; los demás usan el default del código.

  La validación en SITL no sustituye a la de hardware.
