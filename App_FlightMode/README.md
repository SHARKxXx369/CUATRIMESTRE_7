# App_FlightMode — modo StepTest (PX4 + ROS 2) e identificación del Bixler

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 4 de noviembre de 2026
<!-- /equipo -->

Identificación longitudinal (periodo corto y fugoide) de un Bixler con doublets de elevador.
El doublet lo genera un modo de vuelo externo de PX4 escrito en ROS 2 (`step_test_mode`), y
**FlightMode Studio** orquesta las terminales, diseña los parámetros y procesa los datos.

Plataforma: Pixhawk 6X con PX4 v1.17.0 · Raspberry Pi 4 (2 GB) con ROS 2 Jazzy · Micro XRCE-DDS por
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

## Estado (2026-10-27)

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
- **Hardware pendiente:**
  - revisar la aeronave tras los impactos (CG, centrado lateral, alas y alerones, juego de superficies) y recalibrar el Pitot;
  - antes de volver a volar: lanzar con motor a fondo y mantener CAS ≥ 11–12 m/s (límite de pérdida 7 m/s); entrar a STAB solo con velocidad y altura;
  - probar el enlace TELEM2 con el motor encendido en tierra; cable corto y trenzado;
  - activar `airspeed_baseline_from_current` (o `airspeed_baseline_mps` ≈ 13 m/s), regresar las tolerancias de vuelo y volar StepTest con viento < 4–5 m/s;
  - enlace de QGC por telemetría (módulo de TELEM1);
  - RC por SBUS;
  - verificar físicamente el índice de servo y calibrar δe = f(u);
  - revisar el integrador de *pitch rate* del Bixler en crucero;
  - revisar los parámetros del YAML de la Pi (solo define 9).

  La validación en SITL no sustituye a la de hardware.
