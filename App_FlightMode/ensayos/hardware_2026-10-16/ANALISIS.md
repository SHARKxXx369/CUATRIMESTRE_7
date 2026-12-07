# Primeros vuelos con Raspberry Pi 4 + Pixhawk 6X (2026-10-16)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Tres vuelos reales del Bixler con la Raspberry Pi 4 como computadora acompañante y el modo
StepTest. **En ningún vuelo se ejecutó un doublet**: PX4 nunca activó DirectActuators. Los datos
sirven para validar el enlace y el comportamiento seguro del modo, **no para identificación**.

## Contenido de esta carpeta

| Ruta | Contenido |
|---|---|
| `ulog/` | ULog de la Pixhawk de los tres vuelos (`log_165`, `log_167`, `log_168`) |
| `procesado/<log>/` | Salida de la pestaña Datos: CSV del vuelo, `analysis/summary.json`, `figures/overview.png`, `LEEME.txt` |
| `logs/` | Registros de las terminales de la Pi (agente, nodo, estado), copiados de `~/flightmode_ensayos/logs` |
| `Step_Test.YAML` | Parámetros del nodo en la Pi (al final de la sesión: tolerancias relajadas) |
| `parametros/` | Respaldos que hizo la app antes de cada guardado del YAML: historial de parámetros |
| `ros_log/` | Registros internos de ROS 2 de la Pi (`~/.ros/log`) |

Gráficas del manual: `manual/figuras/hw_*.png`. La hora de la Pi no estaba sincronizada (no hay
internet ni reloj con batería), así que los registros de la Pi se emparejaron con los ULog por
duración y secuencia de eventos.

## Parámetros del nodo en cada vuelo (de `parametros/`)

| Vuelo | Archivo | Diferencias relevantes |
|---|---|---|
| 1 | `Step_Test.YAML.20261031-060732` (estado previo al primer guardado) | `enable_surface_doublet: false`, amplitud 0.05, sin `step_variable` |
| 2 | `Step_Test.YAML.20261031-065821` | `enable_surface_doublet: true`, amplitud 0.03, `step_variable: surface_doublet`, timeouts de posición y airspeed 2.0 s; trim con valores por defecto (\|V − V₀\| ≤ 0.5 m/s, τ = 0.5 s) |
| 3 | `Step_Test.YAML` (final) | Igual que el vuelo 2, más `trim_airspeed_tolerance_mps: 2.0`, `trim_wait_timeout_s: 25`, `trim_filter_tau_s: 0.9` |

En ningún vuelo el YAML define `airspeed_baseline_mps`, así que el nodo usó V₀ = 15 m/s.

**GPS y posición:** en los tres ULogs la posición XY fue válida el 100 % del tiempo, con fix
3D/RTK, 26–32 satélites y eph < 0.5 m. Los avisos `VehicleLocalPosition XY no valido` de
`ros_log/` son de sesiones en tierra, antes de que el GPS tuviera posición; no coinciden con los
vuelos.

## Configuración común (del ULog)

| Parámetro | Valor | Comentario |
|---|---|---|
| `UXRCE_DDS_CFG` / `SER_TEL2_BAUD` | TELEM 2 / 921600 | Enlace con la Pi |
| `MAV_0_CONFIG` / `SER_TEL1_BAUD` | TELEM 1 / 57600 | Telemetría hacia QGC |
| `SDLOG_PROFILE` | 155 | Servos registrados a ~280 Hz: correcto para doublets |
| `COM_FLTMODE3` | 100 (External 1 = StepTest) | Posición 3 del selector de modos (canal 16) |
| `NAV_RCL_ACT` / `NAV_DLL_ACT` | 2 (RTL) / 0 | Pérdida de RC → RTL; pérdida de enlace con QGC no actúa |
| `TRIM_PITCH` | 0.0 | Integrador de *pitch rate* en crucero: −0.12 a −0.13 (por debajo de 0.15: aceptable) |

La Pi no tuvo bajo voltaje en ningún momento (`vcgencmd get_throttled` = `0x0`).

## Resumen por vuelo

| Vuelo | ULog | Duración | En vuelo | CAS media | h máx | Viento estimado (media / máx) | StepTest |
|---|---|---|---|---|---|---|---|
| 1 | `log_165` (12:14) | 183 s | 157 s | 13.0 m/s | 70 m | 7.2 / 10.1 m/s | No se activó |
| 2 | `log_167` (12:34) | 306 s | 287 s | 12.3 m/s | 97 m | 5.9 / 9.9 m/s | 1 activación: aborto por trim a los 20 s → HOLD |
| 3 | `log_168` (12:57) | 285 s | 258 s | 12.9 m/s | 90 m | 7.0 / 10.7 m/s | 4 activaciones: retiradas por *failsafe* de PX4 → RTL |

### Vuelo 1: sin StepTest

Vuelo en Stabilized/Manual. Al arrancar, PX4 reportó seis `dataman_client timeout after 5000 ms`
y un `vehicle_command_ack lost`. *dataman* es el almacenamiento de misiones en la microSD de la
Pixhawk; esos avisos suelen indicar una SD lenta o con problemas. **Revisar o reemplazar la
microSD de la Pixhawk** (clase A1/U3, formateada en FAT32).

### Vuelo 2: el criterio de trim funcionó (`hw_vuelo2_trim.png`)

Secuencia: STAB → LOITER (77 s) → STAB → **StepTest (186 s)** → LOITER (207 s) → STAB.

| Criterio (filtro τ = 0.5 s) | Valor | Tolerancia | Evaluaciones fuera |
|---|---|---|---|
| \|V − V₀\| (V₀ = 15 m/s, valor por defecto del código) | 3.81 m/s | 0.5 | 100 % |
| \|p\| | 0.036 rad/s | 0.020 | 57 % |
| \|q\| | 0.019 rad/s | 0.015 | 43 % |
| \|r\| | 0.010 rad/s | 0.020 | 35 % |
| \|φ\| | 1.0° | 5.0° | 0 % |

**Interpretación.**
- El avión volaba a 11–13.5 m/s con viento de ~6 m/s, mientras que la referencia era 15 m/s:
  `airspeed_baseline_mps` **no está en el YAML de la Pi** y el código usa 15.
- El trim nunca se alcanzó. A los 20 s el nodo abortó (`No se alcanzo condicion de trim`),
  pasó a HANDOFF_HOLD y **PX4 confirmó LOITER**.
- Es la **primera validación en hardware del aborto seguro y del *handoff***. No hubo
  excitación.

### Vuelo 3: PX4 retiró el modo por falta de respuesta (`hw_vuelo3_modos.png`, `hw_vuelo3_trim.png`)

Tolerancias relajadas (\|V − V₀\| ≤ 2.0 m/s, τ = 0.9 s, espera 25 s).

| # | Inicio | Duración en StepTest | Cómo terminó |
|---|---|---|---|
| 1 | 65.0 s | 23.4 s | `No response from 0, flagging unresponsive` → *Failsafe* → RTL |
| 2 | 88.7 s | 17.6 s | ídem |
| 3 | 106.5 s | 10.5 s | ídem |
| 4 | 117.2 s | 2.3 s | ídem; el RTL continuó hasta *loiter* (150 s) |

- **Por qué se reactivaba en 0.2–0.3 s:** el selector del RC seguía en la posición 3 (StepTest).
  Al limpiarse el *failsafe*, PX4 volvía a aplicar el modo pedido por el RC. No fue ruido del
  canal (el canal 16 cambió solo 4 veces en todo el vuelo).
- **Qué dice PX4:** `health_and_arming_checks` pide periódicamente a cada modo externo una
  respuesta (`arming_check_request` → `arming_check_reply`). Si no llega a tiempo, declara el modo
  sin respuesta y activa el *failsafe*. Es una protección de PX4 y actuó correctamente: el avión
  volvió solo.
- **Qué dice la Pi:**
  - el nodo solo registró las desactivaciones;
  - tras la primera, la librería avisó `Registration id 0 is flagged as invalid`;
  - al final el nodo **se cerró** con `Timeout, no request received from FMU, exiting`: dejaron de
    llegarle las peticiones de PX4;
  - a los 230 s PX4 respondió `Switching to External 1 is currently not available`, porque el modo
    ya no estaba registrado.
- **Conclusión:** los mensajes de PX4 hacia la Pi dejaron de llegar, o llegaron tarde, **en vuelo**.
  Los intervalos cada vez más cortos (23 → 18 → 10 → 2 s) indican que el enlace se degradó
  progresivamente. En tierra, y en el vuelo 2 (20 s), funcionó.
- **Hipótesis, sin confirmar:**
  1. *Integridad de la señal UART a 921600 con el motor encendido*: interferencia del ESC/motor
     sobre cables sueltos sin trenzar, tierra compartida ruidosa. Es la más compatible con
     "funciona en tierra, falla en vuelo".
  2. *Saturación del enlace*: el tráfico estimado PX4 → Pi (tamaño de mensaje × frecuencia del ULog)
     es **~48 kB/s, ~53 % de los ~92 kB/s útiles a 921600**. Es una cota superior (`vehicle_attitude`
     llega a la Pi a 100 Hz, no a 200). Aun así deja poco margen para la sobrecarga de XRCE y los
     reintentos.
- **Aunque el enlace hubiera aguantado, no habría habido doublet:** en la 1.ª activación los
  valores filtrados \|p̄\| ≈ 0.15–0.23 rad/s superan en un orden de magnitud la tolerancia de
  0.02 rad/s. Es lo esperable con viento de 6–10 m/s.

## Corrección en la app durante este análisis

La pestaña **Datos** detectaba "doublets" en el vuelo 2 que eran movimientos del elevador hechos
por el controlador con viento. Ahora un doublet solo cuenta si coincide con
`vehicle_control_mode.flag_control_allocation_enabled = 0` (DirectActuators), y avisa cuando PX4
nunca activó DirectActuators. Verificado: 0 doublets en los tres vuelos y 2 doublets reales en el
ULog de control SITL del 15 oct.

## Qué hacer antes del siguiente vuelo

| Prioridad | Acción |
|---|---|
| 1 | **Probar el enlace con el motor encendido en tierra** (avión sujeto, sin hélice o con la hélice y el área despejada): tarjeta **Enlace PX4** de la app en OK y `arming_check_request` estable en ~3.2 Hz (la app registra cualquier degradación en `logs/<fecha>_enlace.log`) durante 2–3 min a varias potencias. |
| 2 | Cable TELEM2 ↔ Pi **corto, trenzado (TX/GND y RX/GND), con conector con seguro, lejos del ESC y de los cables del motor**. |
| 3 | Bajar el tráfico: `rate_limit` de 50 Hz en `vehicle_attitude` y `vehicle_angular_velocity`, y quitar `sensor_combined` si el nodo no lo usa. Requiere recompilar el firmware; lo preparo cuando lo decidan. |
| 4 | YAML de la Pi: activar `airspeed_baseline_from_current` (V₀ = velocidad al activar; ya instalado en la Pi) o definir `airspeed_baseline_mps` ≈ 13 m/s, y regresar las tolerancias de vuelo (\|V − V₀\| 1.0–1.5 m/s, τ 0.8–1.0 s). |
| 5 | Volar StepTest **con viento < 4–5 m/s**: con 6–10 m/s las velocidades angulares no bajan de la tolerancia. |
| 6 | Revisar la microSD de la Pixhawk (avisos de *dataman* en el vuelo 1). |
| 7 | Telemetría de QGC (TELEM1 a 57600): comprobar el módulo o radio para ver el estado en vuelo. |

## Actualización (2026-10-16, noche)

Mejoras derivadas de este análisis, validadas en SITL e instaladas en la Pi 4:

| Mejora | Qué aporta para el próximo vuelo |
|---|---|
| Monitor de enlace | Muestra en vivo si los mensajes PX4 → Pi bajan de frecuencia y lo registra en `~/flightmode_ensayos/logs/<fecha>_enlace.log` |
| Motivo de salida | El nodo registra si salió por fin del ensayo, por *failsafe* de PX4 o por cambio de modo (RC/QGC) |
| Informe del trim cada 5 s | Indica qué criterio impide excitar |
| V₀ automática | Evita una V₀ fija distinta del crucero real (causa del aborto del vuelo 2) |
| Escalones del timesync | Ya no provocan abortos falsos |

**En SITL**, congelar el nodo 3 s reprodujo exactamente los mensajes de PX4 del vuelo 3, mientras
el monitor de enlace seguía en verde. El *failsafe* por modo sin respuesta puede venir del enlace o
del propio nodo. El cierre final del vuelo 3 (`no request received from FMU`) apunta al enlace.

