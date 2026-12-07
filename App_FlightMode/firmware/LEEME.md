# Firmware PX4 para StepTest (Pixhawk 6X)

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

| Archivo | Contenido |
|---|---|
| `px4_fmu-v6x_v1.17.0_steptest.px4` | PX4 **v1.17.0** para Pixhawk 6X, compilado el 2026-10-09 en WSL2 (`make px4_fmu-v6x_default`, gcc-arm 13.2.1) con el `dds_topics.yaml` de esta carpeta. |
| `dds_topics.yaml` | Lista de tópicos que PX4 publica por DDS, con 4 tópicos añadidos que necesita `step_test_mode`. |
| `dds_topics.patch` | Diferencia respecto al archivo original de PX4 v1.17.0 (`git diff`). |

## Por qué hace falta

PX4 v1.17.0 de fábrica **no publica** por DDS estos tópicos que usa el nodo:

| Tópico | Sin él… |
|---|---|
| `/fmu/out/vehicle_angular_velocity` | el modo entra en QGC pero el nodo responde *"No se puede iniciar StepTest: VehicleAngularVelocity no esta disponible o esta obsoleto"* |
| `/fmu/out/actuator_servos` | *"No se inicia el doublet: actuator_servos no tiene muestra valida y reciente"* |
| `/fmu/out/actuator_motors` | igual, con `actuator_motors` |
| `/fmu/out/vehicle_acceleration` | `acceleration_forward` siempre en 0 |

Validado en SITL: con este cambio la secuencia completa corre (SETTLING → STEP_1 → TURN_1 →
CRUISE_2 → STEP_2 → TURN_2 → HANDOFF_HOLD). Ver `manual/main.tex`, sección *Tópicos publicados por
el firmware*, y `docs/GUIA_PX4_ROS2_MODOS.md` §2.7.

## Cargarlo en la Pixhawk 6X

1. **Antes:** guarda tus parámetros en QGC (*Vehicle Setup → Parameters → Tools → Save to
   file*). Normalmente se conservan al actualizar dentro de la misma versión, pero así tienes
   respaldo.
2. QGroundControl → **Vehicle Setup → Firmware**.
3. Desconecta y vuelve a conectar la Pixhawk por **USB** (no por telemetría).
4. En el diálogo, marca **Advanced settings → Custom firmware file** → **OK** y elige
   `px4_fmu-v6x_v1.17.0_steptest.px4`.
5. Espera a que termine y se reinicie. Verifica en *Summary* que la versión sea v1.17.0.

## Comprobar en la Raspberry Pi

```bash
# Raspberry Pi, con MicroXRCEAgent corriendo y la Pixhawk encendida
source /opt/ros/jazzy/setup.bash && source ~/ros2_ws/install/setup.bash
ros2 topic hz /fmu/out/vehicle_angular_velocity      # ≈ 100 Hz
ros2 topic info /fmu/out/actuator_servos             # Publisher count: 1
ros2 topic info /fmu/out/actuator_motors             # Publisher count: 1
```

O en FlightMode Studio → Diagnóstico → *Suscripciones sin publicador* (con el nodo corriendo).

## Ancho de banda

Añade ≈ 16 kB/s al enlace TELEM2 (≈ 18 % de 921 600 baud): velocidad angular a 100 Hz y el
resto a 50 Hz. Cálculo en la GUIA §2.7.
