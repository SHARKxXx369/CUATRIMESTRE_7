# Guía: modos de vuelo externos con PX4 + ROS 2

<!-- equipo -->
> **Universidad Aeronáutica en Querétaro · Subdirección de Investigación y Posgrado**  
> Equipo: César Alejandro Duarte Sánchez · Alejandro Flores López · Ruben Torres  
> Actualizado: 27 de noviembre de 2026
<!-- /equipo -->

Esta guía explica qué son PX4 y ROS 2, cómo se comunican y cómo **crear, compilar y registrar
un modo de vuelo nuevo**, desde cero hasta verlo en QGroundControl. La versión extendida, con
ecuaciones y referencias, está en [`manual/main.tex`](../manual/main.tex) (secciones *Fundamentos*, *Plantilla*,
*Versionado de mensajes* y *Contenido espectral del doublet*).

**Versiones de referencia:** PX4 v1.17.0 · ROS 2 Jazzy · Ubuntu 24.04 · `px4_msgs` y
`px4-ros2-interface-lib` en la rama `release/1.17`.

---

## 1. Las piezas

```
 QGroundControl (Windows) ◄── MAVLink ──► PX4 (Pixhawk 6X o SITL)
                                            │ uORB (bus interno)
                                            │ uxrce_dds_client
                                            ▼
                               MicroXRCEAgent (Pi 5 / WSL2)
                                            │ DDS
                                            ▼
                                 Nodo ROS 2 con tu modo
                              (px4-ros2-interface-lib)
```

| Pieza | Qué es | Para qué la necesitas |
|---|---|---|
| **PX4** | Firmware del autopiloto. Sus módulos (estimador EKF2, commander, controladores, asignación de control) se comunican por **uORB**. | Vuela el avión, aplica protecciones y *failsafes*. |
| **Modo de vuelo** | Lo que decide qué consignas recibe la cadena de control. | Tu modo inyecta consignas; PX4 conserva lo demás. |
| **ROS 2** | Framework de nodos que intercambian **tópicos**, **servicios** y **parámetros** sobre DDS. | Donde escribes la lógica del modo (C++), en la Pi. |
| **uXRCE-DDS** | Puente: cliente dentro de PX4 + **agente** en la computadora. | Expone uORB como tópicos `/fmu/out/*` (salida) y `/fmu/in/*` (entrada). |
| **px4_msgs** | Definiciones de los mensajes de PX4 para ROS 2. | **Debe coincidir con la versión del firmware.** |
| **px4-ros2-interface-lib** | Librería C++ (`px4_ros2_cpp`) para modos externos. | Registro, requisitos, *watchdog* y consignas, ya resueltos. |

---

## 2. Conceptos clave

### 2.1 Modo externo vs Offboard

Desde PX4 v1.15 un nodo ROS 2 puede **registrar un modo** que PX4 trata como propio:

- aparece en QGC con su nombre y se puede asignar a un switch del RC;
- PX4 verifica sus requisitos (posición, actitud, …) antes de dejarlo activarse;
- si el nodo deja de responder, un *watchdog* lo detecta y PX4 aplica el *failsafe*;
- el modo puede avisar que terminó con `completed(Result)`.

Offboard es el mecanismo antiguo: un único modo genérico que requiere un flujo continuo de
mensajes. Para un ensayo como `StepTest` el modo externo es mejor.

### 2.2 La librería en cinco elementos

| Elemento | Qué hace |
|---|---|
| `px4_ros2::ModeBase` | Clase base. Implementas `onActivate()`, `onDeactivate()` y `updateSetpoint(float dt_s)`; esta última se llama periódicamente mientras el modo está activo. |
| `Settings("Nombre")` | Nombre visible en QGC (menos de 25 caracteres). Opciones: `activateEvenWhileDisarmed`, `preventArming`, `replace_internal_mode`. |
| `doRegister()` | Espera a PX4, comprueba que `px4_msgs` sea compatible y registra el modo. Devuelve `false` si falla. |
| `modeRequirements()` | Requisitos (`local_position`, `attitude`, `manual_control`, …). Los tipos de consigna activan los suyos solos. |
| `completed(Result::Success)` | Avisa que el modo terminó; PX4 decide la transición siguiente. |

### 2.3 Tipos de consigna: en qué nivel actúa tu modo

| Clase | Uso |
|---|---|
| `FwLateralLongitudinalSetpointType` | **Ala fija.** Rumbo o aceleración lateral, más altitud o razón de altura, más velocidad equivalente o acelerador. Lo usa `StepTest`. |
| `DirectActuatorsSetpointType` | Comandos directos a servos y motores. **Puentea los controladores de PX4**: tu modo se hace responsable de toda la estabilidad mientras lo usa. |
| `AttitudeSetpointType`, `RatesSetpointType` | (experimental) actitud o velocidad angular más empuje. |
| `TrajectorySetpointType`, `MulticopterGotoSetpointType` | Multirrotor. |

### 2.4 Telemetría

Usa las clases de la librería, que ya resuelven el nombre correcto del tópico:
`px4_ros2::OdometryAirspeed` (`trueAirspeed()`), `OdometryLocalPosition` (`positionNed()`,
`heading()`), `OdometryAttitude` (`pitch()`), `OdometryAngularVelocity`, `VehicleStatus`
(`navState()`). Todas tienen `lastValid(500ms)` para comprobar que los datos son recientes.

### 2.5 ⚠️ Versionado de mensajes: el error más silencioso

Desde PX4 v1.16 los mensajes tienen versión. Si `MESSAGE_VERSION > 0`, el tópico lleva el
sufijo `_vN`:

| Mensaje | Versión | Tópico real en PX4 v1.17 |
|---|---|---|
| `AirspeedValidated` | 1 | `/fmu/out/airspeed_validated_v1` |
| `VehicleLocalPosition` | 1 | `/fmu/out/vehicle_local_position_v1` |
| `VehicleStatus` | 1 | `/fmu/out/vehicle_status_v1` |
| `VehicleAttitude`, `VehicleAngularVelocity`, `ActuatorServos`, `ManualControlSetpoint`, `VehicleCommandAck` | 0 | sin sufijo |

Si te suscribes al nombre sin `_v1`, **el nodo compila, se registra y no da errores, pero
nunca recibe datos**. Ocurrió en este proyecto con una versión antigua del nodo en SITL: la
velocidad y la altitud marcaban 0 mientras QGC mostraba 14 m/s y 29 m. La versión consolidada
(la de la Pi, hoy en [`ros2/step_test_mode/`](../ros2/step_test_mode/)) ya lo resuelve con su helper `px4Topic<T>`.

**Cómo detectarlo:**

```bash
ros2 topic info /fmu/out/airspeed_validated      # Publisher count: 0  → nombre incorrecto
ros2 topic info /fmu/out/airspeed_validated_v1   # Publisher count: 1  → correcto
```

**Cómo evitarlo:** usa las clases de 2.4, o construye el nombre con
`px4_ros2::getMessageNameVersion<T>()`:

```cpp
#include <px4_ros2/utils/message_version.hpp>
"/fmu/out/airspeed_validated" + px4_ros2::getMessageNameVersion<px4_msgs::msg::AirspeedValidated>()
```

`step_test_mode` usa un equivalente propio que lee `MESSAGE_VERSION` en compilación:

```cpp
template<typename T>
std::string px4Topic(const std::string & base)
{
  if constexpr (HasMessageVersion<T>::value) {        // ¿el mensaje define MESSAGE_VERSION?
    if constexpr (T::MESSAGE_VERSION == 0) { return base; }
    else { return base + "_v" + std::to_string(T::MESSAGE_VERSION); }
  } else { return base; }
}
// uso: px4Topic<px4_msgs::msg::VehicleStatus>("/fmu/out/vehicle_status")  →  ..._v1
```

Al arrancar, el nodo imprime `PX4 topics resueltos:` con los nombres finales; ahí debe aparecer
`_v1` en `airspeed_validated`, `vehicle_local_position` y `vehicle_status`.

**Revisarlo sin volar:**

- *Estático* (sin Pixhawk): `studio/tools/revisar_mensajes.sh step_test_mode ~/ros2_ws`.
  Compara cada tópico del código con `MESSAGE_VERSION` y reconoce `px4Topic` y
  `getMessageNameVersion` (buscar sólo las cadenas `"/fmu/out/..."` da falsos positivos).
- *En vivo* (nodo corriendo): FlightMode Studio → **Diagnóstico → Suscripciones sin
  publicador**.
- *Definiciones* (en la PC con el código fuente de PX4): comparar `~/PX4-Autopilot/msg` con
  `~/ros2_ws/src/px4_msgs/msg`. Con PX4 v1.17.0 y `release/1.17`: 235 mensajes, 0 distintos.

### 2.6 Otras reglas aprendidas

1. **QoS**: los tópicos `/fmu/out/*` son *best effort* → suscríbete con
   `rclcpp::SensorDataQoS()`. Con QoS *reliable* no llega nada.
2. **Un solo reloj para medir duraciones**: mezclar fuentes produce
   `can't subtract times with different time sources`. Acumula `dt_s` de `updateSetpoint`.
3. **Parámetros congelados**: léelos en `onActivate()` y no los cambies durante el ensayo.
4. **YAML**: un `double` se escribe `5.0`, no `5` (si no, `InvalidParameterTypeException`). Un
   parámetro que el código no declara se ignora sin aviso.
5. **Un ACK no es una transición**: tras un `VehicleCommand`, confirma el modo final en
   `VehicleStatus` (¡`_v1`!), con *timeout* y una política segura si no se confirma.
6. **El piloto manda**: el switch RC debe poder sacar el avión del modo siempre.
7. **No confíes ciegamente en el `timestamp` recibido por DDS**: el timesync de uXRCE-DDS
   lo traduce a otra base de tiempo y, ocasionalmente, llega **una** muestra con el tiempo
   crudo de PX4. En SITL se observó un salto de −1.79·10⁹ s en un solo mensaje de
   `vehicle_local_position`. Si esa muestra se usa como "última muestra válida", la edad
   calculada es enorme y el *watchdog* aborta en falso ("Heading perdido…"), de forma
   intermitente. Además, el offset del timesync se corrige **a escalones**: en SITL se
   midieron saltos simultáneos de +1.25…1.35 s en todos los tópicos sin ningún hueco en la
   recepción. Si el reloj del ensayo es "el mayor timestamp PX4 visto", el escalón envejece de
   golpe al tópico más lento (airspeed a ~5–10 Hz, *timeout* 1 s → aborto "AirspeedValidated
   perdido") y adelanta los cronómetros de fase (puede recortar un pulso del doublet).
   **Regla**: mide edades y duraciones con el **reloj del nodo** (`node.now()`: tiempo
   simulado con `use_sim_time` en SITL, tiempo del sistema en hardware), como hace la propia
   librería, y usa el `timestamp` PX4 sólo para descartar muestras de otra base de tiempo (en
   `step_test_mode`: `acceptPx4Timestamp` sigue el offset reloj del nodo − timestamp y
   rechaza desviaciones > 2 s). Corrección del 16 oct: en SITL los escalones llegaron a
   3.8–4.8 s y ese umbral rechazaba muestras legítimas hasta resincronizar. `vehicle_status`
   (2 Hz) superaba su *timeout* de 1 s y el nodo abortaba. Ahora los saltos entre 2 s y 1 h se
   aceptan como escalón (resincronización inmediata), y solo se descartan los mayores (tiempo
   crudo de PX4, ~10⁹ s).
8. **Cambiar de tipo de consigna: no llames a `setActive(true)` tú mismo.** La librería sólo
   envía a PX4 la configuración de control (`vehicle_control_mode`, p. ej.
   `flag_control_allocation_enabled`) cuando haces `update()` sobre un tipo **inactivo**
   (`SetpointBase::onUpdate` → `ModeBase::activateSetpointType`). Si antes marcas el tipo como
   activo, el envío se suprime y PX4 conserva la configuración anterior. Con
   `DirectActuatorsSetpointType` eso deja el asignador de control publicando `actuator_servos`
   a 250 Hz en paralelo con tus comandos: en el ULog el doublet aparece **intercalado** (sólo
   ~1 de cada 5 muestras tiene tu valor). Lo correcto es llamar `update()` del tipo deseado;
   si necesitas forzar el reenvío, marca **inactivos** ambos tipos (`setActive(false)`).
   Compruébalo en el ULog: `vehicle_control_mode.flag_control_allocation_enabled` debe valer 0
   exactamente durante la excitación.
9. **Al volver de `DirectActuators`, el integrador de rate de PX4 parte de cero.** Con
   `flag_control_rates_enabled = false`, `FixedwingRateControl` ejecuta `resetIntegral()` en
   cada ciclo. Si en crucero el integrador de *pitch* sostiene parte del trim (en el
   `gz_rc_cessna` de serie está **saturado** en `FW_PR_IMAX` = 0.40 porque `TRIM_PITCH` = −0.15
   está lejos del trim real ≈ +0.31), al devolver el control el par cae de golpe y aparece un
   picado mucho mayor que el propio doublet (medido: δe 0.42 bajo el trim, θ −6.5°). Antes de
   identificar, ajusta `TRIM_PITCH` (y `FW_DTRIM_P_*` si cambia con la velocidad) para que
   `rate_ctrl_status.pitchspeed_integ` ≈ 0 en crucero.
10. **Si PX4 dice que el rumbo no es confiable, aborta.** `vehicle_local_position` trae
   `heading_good_for_control` y `heading_reset_counter`. Una alineación del magnetómetro en
   vuelo (en SITL ocurrió al volar dos veces sin reiniciar PX4) dejó el rumbo no confiable
   1.0 s con un reinicio de rumbo; StepTest abortó por *Heading perdido*. Ese aborto es
   correcto: una excitación con un salto de rumbo del EKF no sirve para identificar.
11. **Vigila la envolvente, no sólo la telemetría.** Los *watchdogs* detectan datos perdidos, pero
   no un avión que vuela lento. En los vuelos del 23 oct (sin StepTest) el Bixler entró en pérdida
   con CAS de 5–8 m/s. Un modo que toma el control debe soltarlo si la CAS cae bajo un mínimo o la
   actitud se sale de rango de forma **sostenida** (persistencia ~0.5 s para no reaccionar a una
   ráfaga). Mide la persistencia con el reloj del nodo, no con el de PX4: un escalón del timesync
   la acortaría. `step_test_mode` lo hace con `envelope_*` y entrega a HOLD. Y verifica el índice
   de cada servo contra `CA_SV_CS<i>_TYPE` de PX4: el 2 del `gz_rc_cessna` es el timón del Bixler.

### 2.7 ⚠️ Qué tópicos publica PX4: `dds_topics.yaml`

PX4 **no publica todos sus tópicos uORB por DDS**: sólo los listados en
`PX4-Autopilot/src/modules/uxrce_dds_client/dds_topics.yaml` (sección `publications:`), y
esa lista se compila dentro del firmware. Un tópico que no esté ahí no existe para ROS 2,
por más correcto que sea el nodo.

En **PX4 v1.17 de fábrica** faltan cuatro tópicos que `step_test_mode` necesita:

| Tópico | En v1.17 de fábrica | Síntoma en el nodo |
|---|---|---|
| `/fmu/out/vehicle_angular_velocity` | **comentado** | El modo entra en QGC pero el nodo responde *"No se puede iniciar StepTest: VehicleAngularVelocity no esta disponible o esta obsoleto"* |
| `/fmu/out/actuator_servos` | sólo como entrada `/fmu/in` | *"No se inicia el doublet: actuator_servos no tiene muestra valida y reciente"* |
| `/fmu/out/actuator_motors` | sólo como entrada `/fmu/in` | Igual, con `actuator_motors` |
| `/fmu/out/vehicle_acceleration` | no está | `acceleration_forward` siempre en 0 |

**Corrección** (en `publications:`; sustituye a las dos líneas comentadas de
`vehicle_angular_velocity`):

```yaml
  - topic: /fmu/out/vehicle_angular_velocity
    type: px4_msgs::msg::VehicleAngularVelocity
    rate_limit: 100.

  - topic: /fmu/out/vehicle_acceleration
    type: px4_msgs::msg::VehicleAcceleration
    rate_limit: 50.

  - topic: /fmu/out/actuator_servos
    type: px4_msgs::msg::ActuatorServos
    rate_limit: 50.

  - topic: /fmu/out/actuator_motors
    type: px4_msgs::msg::ActuatorMotors
    rate_limit: 50.
```

**Ancho de banda en hardware** (UART 921600 baud, 8N1 → 92 160 B/s útiles). Tamaño CDR de
cada mensaje más ≈ 20 B de cabecera XRCE y entramado serie:

| Tópico | Carga útil | Frecuencia | Flujo |
|---|---|---|---|
| `vehicle_angular_velocity` (2×u64 + 6×f32) | 40 B | 100 Hz | ≈ 6.0 kB/s |
| `actuator_servos` (2×u64 + 8×f32) | 48 B | 50 Hz | ≈ 3.4 kB/s |
| `actuator_motors` (2×u64 + u16 + 12×f32) | ≈ 68 B | 50 Hz | ≈ 4.4 kB/s |
| `vehicle_acceleration` (2×u64 + 3×f32) | 28 B | 50 Hz | ≈ 2.4 kB/s |
| **Total añadido** | | | **≈ 16 kB/s (≈ 18 % del enlace)** |

Sin `rate_limit`, la velocidad angular saldría a la frecuencia del giroscopio (cientos de Hz)
y saturaría el UART.

**Recompilar y cargar:**

```bash
# PC, terminal Ubuntu (WSL2)
cd ~/PX4-Autopilot
make px4_sitl                    # SITL
make px4_fmu-v6x_default         # Pixhawk 6X → build/px4_fmu-v6x_default/px4_fmu-v6x_default.px4
```

Pixhawk: **QGroundControl → Vehicle Setup → Firmware**, desconecta y reconecta el USB, marca
*Advanced settings → Custom firmware file* y elige el `.px4`. Después comprueba en la Pi que
lleguen los datos:

```bash
# Raspberry Pi, con el agente corriendo
ros2 topic hz /fmu/out/vehicle_angular_velocity     # ≈ 100 Hz
ros2 topic info /fmu/out/actuator_servos            # Publisher count: 1
```

**Cómo detectarlo antes de volar:** FlightMode Studio → Diagnóstico → *Tópicos publicados
por el firmware* (SITL), o `studio/tools/revisar_mensajes.sh`. En hardware, con el nodo
corriendo, sirve *Suscripciones sin publicador*.

> La plantilla `mi_modo_fw` también usa `vehicle_angular_velocity` (criterio de trim), así que
> necesita el mismo cambio en el firmware.

---

## 3. Preparar el entorno (resumen)

El procedimiento detallado está en `manual/main.tex` (instalación de PX4, ROS 2 y agente).

```bash
# Workspace ROS 2 con las ramas que coinciden con PX4 v1.17
mkdir -p ~/ros2_ws/src && cd ~/ros2_ws/src
git clone https://github.com/PX4/px4_msgs.git -b release/1.17
git clone --recursive https://github.com/Auterion/px4-ros2-interface-lib.git -b release/1.17
cd ~/ros2_ws
source /opt/ros/jazzy/setup.bash
rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
source install/setup.bash
```

---

## 4. Crear un modo nuevo con la plantilla

La carpeta [`ros2/mi_modo_fw/`](../ros2/mi_modo_fw/) contiene un modo de ala fija
completo: `SETTLING (+ trim sostenido) → PULSO (escalón de razón de altura) → RECUPERACION →
COMPLETO`. Antes de excitar exige la misma condición de trim que `StepTestMode::trimReadyForStep`:
|V − V_ref|, |p|, |q|, |r| y |φ| dentro de tolerancia durante `trim_hold_duration_s`. Si no lo
logra en `trim_wait_timeout_s`, termina sin excitar (`completed(Result::Timeout)`).

**Verificado:** compila sin advertencias (`-Wall -Wextra -Wpedantic`; última compilación
2026-10-09, con el trim) y PX4 v1.17 SITL lo registró (`External Mode 2: nav_state: 24, name:
MiModoFW`, 2026-10-08), con todas sus suscripciones conectadas a un publicador.

### 4.1 Estructura

```
mi_modo_fw/
├── CMakeLists.txt          dependencias y ejecutable
├── package.xml             paquetes ROS de los que depende
├── config/mi_modo_fw.yaml  parámetros (se leen al lanzar el nodo)
├── include/mi_modo_fw.hpp  clase del modo
└── src/
    ├── main.cpp            crea el nodo, registra el modo, spin
    └── mi_modo_fw.cpp      lógica: máquina de estados y consignas
```

### 4.2 Lo esencial del código

```cpp
// Constructor: nombre en QGC, tipo de consigna y telemetría
MiModoFw::MiModoFw(rclcpp::Node & node)
: ModeBase(node, Settings("MiModoFW")), node_(node)
{
  fw_setpoint_    = std::make_shared<px4_ros2::FwLateralLongitudinalSetpointType>(*this);
  airspeed_       = std::make_shared<px4_ros2::OdometryAirspeed>(*this);       // _v1 automático
  local_position_ = std::make_shared<px4_ros2::OdometryLocalPosition>(*this);  // _v1 automático
  angular_velocity_ = std::make_shared<px4_ros2::OdometryAngularVelocity>(*this);  // p, q, r
  attitude_       = std::make_shared<px4_ros2::OdometryAttitude>(*this);       // φ
  modeRequirements().manual_control = false;   // no exige sticks
  declareParameters();
}

bool MiModoFw::trimEstable() const      // criterios de StepTestMode::trimReadyForStep
{
  const Eigen::Vector3f w = angular_velocity_->angularVelocityFrd();   // p, q, r [rad/s]
  return std::abs(airspeed_->trueAirspeed() - p_.airspeed_mps) <= p_.trim_airspeed_tolerance_mps &&
         std::abs(w.x()) <= p_.trim_roll_rate_tolerance_rad_s &&
         std::abs(w.y()) <= p_.trim_pitch_rate_tolerance_rad_s &&
         std::abs(w.z()) <= p_.trim_yaw_rate_tolerance_rad_s &&
         std::abs(attitude_->roll()) <= p_.trim_roll_tolerance_deg * M_PI / 180.0;
}

void MiModoFw::onActivate()            // el piloto seleccionó el modo
{
  loadParameters();                    // parámetros congelados
  fase_ = Fase::SETTLING; t_fase_s_ = 0.0;
  course_sp_ = local_position_->heading();
}

void MiModoFw::updateSetpoint(float dt_s)   // ~30 Hz mientras está activo
{
  t_fase_s_ += dt_s;                        // un solo dominio de reloj
  if (fase_ == Fase::SETTLING && t_fase_s_ >= p_.settle_duration_s && datos_ok) {
    t_trim_s_ = trimEstable() ? t_trim_s_ + dt_s : 0.0;      // trim continuo
    if (t_trim_s_ >= p_.trim_hold_duration_s) { cambiarFase(Fase::PULSO); }
    else if (t_fase_s_ >= p_.settle_duration_s + p_.trim_wait_timeout_s) {
      completed(px4_ros2::Result::Timeout);                   // sin trim: no excitar
    }
  }
  // ... PULSO → RECUPERACION → COMPLETO, aborto si datos viejos o velocidad baja
  const float hdot = (fase_ == Fase::PULSO) ? p_.height_rate_pulse_mps : 0.0f;
  fw_setpoint_->updateWithHeightRate(hdot, course_sp_, p_.airspeed_mps);
}
```

```cpp
// main.cpp
auto node = std::make_shared<rclcpp::Node>("mi_modo_fw_node");
auto mode = std::make_shared<MiModoFw>(*node);
if (!mode->doRegister()) { /* agente caído o px4_msgs incompatible */ return 1; }
rclcpp::spin(node);
```

### 4.3 Compilar, lanzar y verificar

```bash
# Raspberry Pi o WSL2
cp -r ~/App_FlightMode/ros2/mi_modo_fw ~/ros2_ws/src/
cd ~/ros2_ws && source /opt/ros/jazzy/setup.bash
colcon build --packages-select mi_modo_fw --symlink-install
source install/setup.bash

# Con PX4 y MicroXRCEAgent corriendo:
ros2 run mi_modo_fw mi_modo_fw_node --ros-args \
  --params-file ~/ros2_ws/src/mi_modo_fw/config/mi_modo_fw.yaml
#   → "Modo MiModoFW registrado."

# Consola de PX4 (pxh>):
commander status       # External Mode N: nav_state: 2x, name: MiModoFW
```

El modo aparece en la lista de modos de QGC y en *Vehicle Setup → Flight Modes* para
asignarlo a un switch. El identificador se asigna en el orden de registro: si cambias qué
nodos lanzas, verifica que el switch siga apuntando al modo correcto.

> Cambiar el YAML **no requiere recompilar**: reinicia el nodo. Recompila sólo si cambias
> `.cpp`, `.hpp`, `CMakeLists.txt` o `package.xml`.

### 4.4 Adaptarla a tu modo

1. Renombra el paquete, la clase, el nodo y `Settings("...")`.
2. Cambia la excitación en `updateSetpoint`: otra variable de la consigna de ala fija
   (velocidad, acelerador, rumbo) o, con precaución, `DirectActuatorsSetpointType` para mover
   una superficie (el *surface doublet* de `StepTest`).
3. Añade tus límites de seguridad (velocidad, altura, alabeo, frescura de datos) y la política
   de aborto.
4. Intégralo en FlightMode Studio: crea un perfil con `package`, `executable`, `node` y
   `params_file` (ver `studio/README.md`, sección 9).
5. Valida en este orden: **SITL → banco sin hélice → vuelo**.

---

## 5. Diseñar la excitación (resumen)

- Un doublet de semiduración `T½` tiene su máxima energía en **ω ≈ 2.33 / T½**. Para
  excitar el periodo corto elige `T½ ≈ 2.33 / ω_sp`.
- A baja frecuencia el doublet casi no tiene energía, porque su media es cero. El
  **fugoide** se observa en la respuesta libre, que necesita una recuperación ≥ 2·T_ph.
- Estimación previa del fugoide (Lanchester): ω_ph ≈ √2·g/V. Con V = 14 m/s → ω_ph ≈
  0.99 rad/s y T_ph ≈ 6.3 s, así que la recuperación debe ser de unos 13 s o más.
- Con los valores probados: `T½ = 0.5 s` → pico en 4.66 rad/s; `T½ = 2.0 s` → 1.17 rad/s,
  un compromiso que excita poco ambos modos. Conviene hacer dos corridas, una por modo.
- Calibra la superficie en banco con Δu positivos y negativos: K± = Σ(Δu·δ)/Σ(Δu²).

La pestaña **Diseñador** de FlightMode Studio calcula todo esto en vivo.

### 5.1 Registrar bien y comprobar en el ULog

- **Frecuencia de registro.** Con el perfil por defecto PX4 guarda `actuator_servos` a 10 Hz:
  un doublet de `T½ = 0.3 s` queda con 3 muestras por pulso. `SDLOG_PROFILE` es una máscara
  de bits: 131 (por defecto + réplica del estimador + visión) + 8 (*system identification*)
  + 16 (*high rate*) = **155** → servos y rates a 250 Hz. Rige desde el siguiente arranque.
- **Qué revisar en el ULog de cada ensayo:**
  1. `vehicle_control_mode.flag_control_allocation_enabled` = 0 exactamente durante `2·T½`
     (si no, el asignador se mezcla con tu doublet; §2.6, regla 8);
  2. δe constante en `δe0 ± A` en cada fase (sin muestras intercaladas);
  3. `rate_ctrl_status.pitchspeed_integ` ≈ 0 antes del doublet (§2.6, regla 9);
  4. `heading_good_for_control` = 1 y sin cambios de `heading_reset_counter` durante el ensayo
     (regla 10).
- La respuesta posterior al doublet es de **lazo cerrado**: al terminar los pulsos vuelven los
  controladores de PX4.
- La pestaña **Datos** de FlightMode Studio hace estas comprobaciones, genera CSV y figuras por
  doublet, y entrega todo en un ZIP (README §5.6).

---

## 6. Referencias

- PX4 ROS 2 Control Interface — https://docs.px4.io/v1.17/en/ros2/px4_ros2_control_interface
- uXRCE-DDS (puente PX4–ROS 2) — https://docs.px4.io/v1.17/en/middleware/uxrce_dds
- Versionado y traducción de mensajes — https://docs.px4.io/main/en/ros2/px4_ros2_msg_translation_node
- uORB — https://docs.px4.io/v1.17/en/middleware/uorb
- px4-ros2-interface-lib — https://github.com/Auterion/px4-ros2-interface-lib
- ROS 2 Jazzy — https://docs.ros.org/en/jazzy/
- Morelli & Klein, *Aircraft System Identification: Theory and Practice*, 2.ª ed., 2016.
- Jategaonkar, *Flight Vehicle System Identification*, 2.ª ed., AIAA, 2015.
- Etkin & Reid, *Dynamics of Flight: Stability and Control*, 3.ª ed., Wiley, 1996.
