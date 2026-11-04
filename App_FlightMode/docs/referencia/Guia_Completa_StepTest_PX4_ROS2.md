# Guía Completa: Caracterización de Modos Dinámicos Longitudinales en PX4 con ROS 2

**Autor compilado de**: César Alejandro Duarte Sánchez, Rubén Torres  
**Plataforma**: Windows 11 (WSL2 - Ubuntu 24.04 LTS)  
**Stack**: PX4-Autopilot v1.17.0, ROS 2 Jazzy, Gazebo Harmonic, Micro-XRCE-DDS  
**Hardware objetivo**: Holybro Pixhawk 6x + Raspberry Pi 5

---

## PARTE I: MARCO TEÓRICO Y ESPECIFICACIÓN

### 1.1 Dinámica Longitudinal de Ala Fija

La identificación de sistemas en aeronaves de ala fija requiere excitar dos modos dinámicos desacoplados mediante perturbaciones en timón de profundidad (δₑ) o velocidad comandada (V∞):

#### Modo de Tiempos Cortos (Short Period)
- Oscilación **alta frecuencia, alto amortiguamiento**
- Observables: tasa de cabeceo (q), ángulo de ataque (α), aceleración normal (aᵧ)
- FT: $\frac{q(s)}{\delta_e(s)} = \frac{K_q s (s + 1/T_\theta)}{s^2 + 2\zeta_{sp}\omega_{sp} s + \omega_{sp}^2}$

#### Modo Fugoide (Phugoid)
- Oscilación **baja frecuencia, bajo amortiguamiento**
- Observables: V∞, θ (ángulo de cabeceo), h (altitud)
- FT: $\frac{V_\infty(s)}{\delta_e(s)} = \frac{K_v}{s^2 + 2\zeta_{ph}\omega_{ph} s + \omega_{ph}^2}$

**Estrategia de excitación**: Aplicar escalón unitario en airspeed de magnitud conocida (+4 m/s típicamente) tras ventana de estabilización (5 s) para capturar respuesta transitoria.

---

## PARTE II: PREPARACIÓN DEL ENTORNO (Windows 11 + WSL2)

### 2.1 Instalación de WSL 2 con Ubuntu 24.04

**Verificar si WSL 2 ya está instalado:**

Abre **PowerShell** como Administrador:
```powershell
wsl -l -v
```

Si no está instalado, ejecuta:
```powershell
wsl --install -d Ubuntu-24.04
```

Se te pedirá crear usuario (`devcontainers`) y contraseña. **Recuerda la contraseña**.

**Nota**: Si olvidas la contraseña, restablécela:
```powershell
wsl -u root
passwd devcontainers
exit
```

### 2.2 Descarga e Instalación de PX4 v1.17.0

Entra a la terminal de Linux:
```powershell
wsl
```

Clona el repositorio recursivamente (incluye NuttX):
```bash
cd ~
git clone -b v1.17.0 https://github.com/PX4/PX4-Autopilot.git --recursive
```

Instala el toolchain ARM GCC y dependencias:
```bash
bash ~/PX4-Autopilot/Tools/setup/ubuntu.sh
```

**Reinicia el kernel** para aplicar permisos `dialout` (crítico para serial/uORB):
```bash
exit
```

Desde PowerShell:
```powershell
wsl --shutdown
wsl
```

**Verifica la instalación:**
```bash
cd ~/PX4-Autopilot
make px4_sitl gz_standard_vtol
```

Si compila sin errores y Gazebo abre, ✓ instalación exitosa.

---

## PARTE III: CONFIGURACIÓN DEL MIDDLEWARE (Micro-XRCE-DDS + ROS 2)

### 3.1 Instalación del Agente Micro-XRCE-DDS

En WSL2 (Ubuntu):
```bash
cd ~
git clone -b v2.4.3 https://github.com/eProsima/Micro-XRCE-DDS-Agent.git
cd Micro-XRCE-DDS-Agent
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install
sudo ldconfig /usr/local/lib/
```

**Verifica instalación:**
```bash
MicroXRCEAgent --help
```

### 3.2 Creación del Workspace ROS 2 Jazzy

```bash
mkdir -p ~/ros2_ws/src
cd ~/ros2_ws/src
```

Clona px4_msgs (v1.17):
```bash
git clone --recursive https://github.com/PX4/px4_msgs.git
cd px4_msgs
git checkout release/1.17
cd ..
```

Clona px4-ros2-interface-lib (v1.17):
```bash
git clone --recursive https://github.com/Auterion/px4-ros2-interface-lib.git
cd px4-ros2-interface-lib
git checkout release/1.17
cd ..
```

### 3.3 Compilación del Workspace

```bash
source /opt/ros/jazzy/setup.bash
cd ~/ros2_ws
rosdep update
rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
source install/setup.bash
```

**Verifica compilación:**
```bash
ros2 interface package px4_msgs
```

Debe devolver lista de tipos de mensajes disponibles.

---

## PARTE IV: DESARROLLO DEL NODO STEPTEST

### 4.1 Estructura del Paquete

Crea directorio y estructura:
```bash
cd ~/ros2_ws/src
mkdir -p step_test_mode/include
mkdir -p step_test_mode/src
cd step_test_mode
```

### 4.2 Archivo de Cabecera: `include/step_test_mode.hpp`

```bash
nano include/step_test_mode.hpp
```

**Contenido completo:**

```cpp
#pragma once
#include <rclcpp/rclcpp.hpp>
#include <px4_ros2/components/mode.hpp>
#include <px4_ros2/control/setpoint_types/experimental/fw_lateral_longitudinal.hpp>
#include <px4_msgs/msg/manual_control_setpoint.hpp>
#include <px4_msgs/msg/airspeed_validated.hpp>
#include <px4_msgs/msg/vehicle_acceleration.hpp>
#include <px4_msgs/msg/vehicle_local_position.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

enum class StepState { INACTIVE, SETTLING, STEP_ACTIVE, RECOVERY };
enum class StepVariable { AIRSPEED, HEIGHT_RATE, THROTTLE };

class StepTestMode : public px4_ros2::ModeBase {
public:
    explicit StepTestMode(rclcpp::Node & node);
    void onActivate() override;
    void onDeactivate() override;
    void updateSetpoint(float dt_s) override;

private:
    struct Params {
        std::string trigger_source{"time"};
        StepVariable step_variable{StepVariable::AIRSPEED};
        double settle_duration_s{5.0};
        double step_duration_s{6.0};
        double recovery_duration_s{5.0};
        double airspeed_baseline_mps{15.0};
        double airspeed_step_amplitude_mps{4.0};
        double height_rate_step_mps{2.0};
        double throttle_baseline{0.5};
        double throttle_step_amplitude{0.15};
        double airspeed_min_mps{12.0};
        double airspeed_max_mps{22.0};
        int rc_aux_channel{1};
        double rc_trigger_level{0.5};
        bool repeat{false};
    };

    void declareParameters();
    void loadParameters();
    void onParametersUpdated(const std::vector<rclcpp::Parameter> & params);
    bool triggerFired();
    void resetTrigger();
    void applySetpoint(float commanded_value);
    void publishTelemetry(float commanded_value);
    void onManualControl(const px4_msgs::msg::ManualControlSetpoint::SharedPtr msg);
    void onAirspeedValidated(const px4_msgs::msg::AirspeedValidated::SharedPtr msg);
    void onVehicleAcceleration(const px4_msgs::msg::VehicleAcceleration::SharedPtr msg);
    void onVehicleLocalPosition(const px4_msgs::msg::VehicleLocalPosition::SharedPtr msg);

    rclcpp::Node & node_;
    std::shared_ptr<px4_ros2::FwLateralLongitudinalSetpointType> setpoint_;
    
    rclcpp::Subscription<px4_msgs::msg::ManualControlSetpoint>::SharedPtr rc_sub_;
    rclcpp::Subscription<px4_msgs::msg::AirspeedValidated>::SharedPtr airspeed_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleAcceleration>::SharedPtr accel_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleLocalPosition>::SharedPtr local_pos_sub_;
    
    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr trigger_srv_;
    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr abort_srv_;
    
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr commanded_pub_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr airspeed_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr acceleration_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr altitude_pub_;
    
    rclcpp::node_interfaces::PostSetParametersCallbackHandle::SharedPtr param_cb_;

    Params p_;
    StepState state_{StepState::INACTIVE};
    rclcpp::Time phase_start_;
    std::atomic<bool> service_trigger_{false};
    std::atomic<bool> rc_trigger_{false};
    std::atomic<bool> abort_requested_{false};

    float last_airspeed_mps_{0.0f};
    float last_acceleration_fwd_mps2_{0.0f};
    float last_altitude_m_{0.0f};
};
```

Guarda con `Ctrl+O`, `Enter`, `Ctrl+X`.

### 4.3 Implementación: `src/step_test_mode.cpp`

```bash
nano src/step_test_mode.cpp
```

**Contenido:**

```cpp
#include "step_test_mode.hpp"
#include <algorithm>
#include <cmath>

namespace {
    constexpr const char * kModeName = "StepTest";
    StepVariable parseStepVariable(const std::string & s) {
        if (s == "height_rate") { return StepVariable::HEIGHT_RATE; }
        if (s == "throttle")    { return StepVariable::THROTTLE; }
        return StepVariable::AIRSPEED;
    }
    const char * stateName(StepState s) {
        switch (s) {
            case StepState::INACTIVE:    return "INACTIVE";
            case StepState::SETTLING:    return "SETTLING";
            case StepState::STEP_ACTIVE: return "STEP_ACTIVE";
            case StepState::RECOVERY:    return "RECOVERY";
        }
        return "UNKNOWN";
    }
}

StepTestMode::StepTestMode(rclcpp::Node & node)
: px4_ros2::ModeBase(node, px4_ros2::ModeBase::Settings{kModeName}), node_(node) {
    setpoint_ = std::make_shared<px4_ros2::FwLateralLongitudinalSetpointType>(*this);
    declareParameters();
    loadParameters();

    param_cb_ = node_.add_post_set_parameters_callback(
        std::bind(&StepTestMode::onParametersUpdated, this, std::placeholders::_1));

    rclcpp::QoS px4_qos(rclcpp::KeepLast(5));
    px4_qos.best_effort().durability_volatile();

    rc_sub_ = node_.create_subscription<px4_msgs::msg::ManualControlSetpoint>(
        "/fmu/out/manual_control_setpoint", px4_qos,
        std::bind(&StepTestMode::onManualControl, this, std::placeholders::_1));
    airspeed_sub_ = node_.create_subscription<px4_msgs::msg::AirspeedValidated>(
        "/fmu/out/airspeed_validated", px4_qos,
        std::bind(&StepTestMode::onAirspeedValidated, this, std::placeholders::_1));
    accel_sub_ = node_.create_subscription<px4_msgs::msg::VehicleAcceleration>(
        "/fmu/out/vehicle_acceleration", px4_qos,
        std::bind(&StepTestMode::onVehicleAcceleration, this, std::placeholders::_1));
    local_pos_sub_ = node_.create_subscription<px4_msgs::msg::VehicleLocalPosition>(
        "/fmu/out/vehicle_local_position", px4_qos,
        std::bind(&StepTestMode::onVehicleLocalPosition, this, std::placeholders::_1));

    trigger_srv_ = node_.create_service<std_srvs::srv::Trigger>(
        "~/trigger",
        [this](const std_srvs::srv::Trigger::Request::SharedPtr,
               std_srvs::srv::Trigger::Response::SharedPtr res) {
            service_trigger_ = true;
            res->success = true;
            res->message = "Disparo de escalon solicitado.";
        });
    abort_srv_ = node_.create_service<std_srvs::srv::Trigger>(
        "~/abort",
        [this](const std_srvs::srv::Trigger::Request::SharedPtr,
               std_srvs::srv::Trigger::Response::SharedPtr res) {
            abort_requested_ = true;
            res->success = true;
            res->message = "Aborto solicitado: retorno a consigna base.";
        });

    commanded_pub_ = node_.create_publisher<std_msgs::msg::Float32>("~/commanded_value", 10);
    state_pub_ = node_.create_publisher<std_msgs::msg::String>("~/state", 10);
    airspeed_pub_ = node_.create_publisher<std_msgs::msg::Float32>("~/airspeed_feedback", 10);
    acceleration_pub_ = node_.create_publisher<std_msgs::msg::Float32>("~/acceleration_forward", 10);
    altitude_pub_ = node_.create_publisher<std_msgs::msg::Float32>("~/altitude", 10);
}

void StepTestMode::declareParameters() {
    node_.declare_parameter<std::string>("trigger_source", p_.trigger_source);
    node_.declare_parameter<std::string>("step_variable", "airspeed");
    node_.declare_parameter<double>("settle_duration_s", p_.settle_duration_s);
    node_.declare_parameter<double>("step_duration_s", p_.step_duration_s);
    node_.declare_parameter<double>("recovery_duration_s", p_.recovery_duration_s);
    node_.declare_parameter<double>("airspeed_baseline_mps", p_.airspeed_baseline_mps);
    node_.declare_parameter<double>("airspeed_step_amplitude_mps", p_.airspeed_step_amplitude_mps);
    node_.declare_parameter<double>("height_rate_step_mps", p_.height_rate_step_mps);
    node_.declare_parameter<double>("throttle_baseline", p_.throttle_baseline);
    node_.declare_parameter<double>("throttle_step_amplitude", p_.throttle_step_amplitude);
    node_.declare_parameter<double>("airspeed_min_mps", p_.airspeed_min_mps);
    node_.declare_parameter<double>("airspeed_max_mps", p_.airspeed_max_mps);
    node_.declare_parameter<int>("rc_aux_channel", p_.rc_aux_channel);
    node_.declare_parameter<double>("rc_trigger_level", p_.rc_trigger_level);
    node_.declare_parameter<bool>("repeat", p_.repeat);
    node_.declare_parameter<bool>("trigger_step", false);
}

void StepTestMode::loadParameters() {
    p_.trigger_source = node_.get_parameter("trigger_source").as_string();
    p_.step_variable = parseStepVariable(node_.get_parameter("step_variable").as_string());
    p_.settle_duration_s = node_.get_parameter("settle_duration_s").as_double();
    p_.step_duration_s = node_.get_parameter("step_duration_s").as_double();
    p_.recovery_duration_s = node_.get_parameter("recovery_duration_s").as_double();
    p_.airspeed_baseline_mps = node_.get_parameter("airspeed_baseline_mps").as_double();
    p_.airspeed_step_amplitude_mps = node_.get_parameter("airspeed_step_amplitude_mps").as_double();
    p_.height_rate_step_mps = node_.get_parameter("height_rate_step_mps").as_double();
    p_.throttle_baseline = node_.get_parameter("throttle_baseline").as_double();
    p_.throttle_step_amplitude = node_.get_parameter("throttle_step_amplitude").as_double();
    p_.airspeed_min_mps = node_.get_parameter("airspeed_min_mps").as_double();
    p_.airspeed_max_mps = node_.get_parameter("airspeed_max_mps").as_double();
    p_.rc_aux_channel = static_cast<int>(node_.get_parameter("rc_aux_channel").as_int());
    p_.rc_trigger_level = node_.get_parameter("rc_trigger_level").as_double();
    p_.repeat = node_.get_parameter("repeat").as_bool();
}

void StepTestMode::onParametersUpdated(const std::vector<rclcpp::Parameter> &) { loadParameters(); }

void StepTestMode::onManualControl(const px4_msgs::msg::ManualControlSetpoint::SharedPtr msg) {
    if (!msg->valid) { return; }
    float aux = 0.0f;
    switch (p_.rc_aux_channel) {
        case 1: aux = msg->aux1; break;
        case 2: aux = msg->aux2; break;
        case 3: aux = msg->aux3; break;
        case 4: aux = msg->aux4; break;
        case 5: aux = msg->aux5; break;
        case 6: aux = msg->aux6; break;
        default: aux = msg->aux1; break;
    }
    rc_trigger_ = (aux > static_cast<float>(p_.rc_trigger_level));
}

void StepTestMode::onAirspeedValidated(const px4_msgs::msg::AirspeedValidated::SharedPtr msg) {
    if (std::isfinite(msg->calibrated_airspeed_m_s)) {
        last_airspeed_mps_ = msg->calibrated_airspeed_m_s;
    }
}

void StepTestMode::onVehicleAcceleration(const px4_msgs::msg::VehicleAcceleration::SharedPtr msg) {
    last_acceleration_fwd_mps2_ = msg->xyz[0];
}

void StepTestMode::onVehicleLocalPosition(const px4_msgs::msg::VehicleLocalPosition::SharedPtr msg) {
    if (msg->z_valid) { last_altitude_m_ = -msg->z; }
}

bool StepTestMode::triggerFired() {
    if (p_.trigger_source == "time") {
        return (node_.now() - phase_start_).seconds() >= p_.settle_duration_s;
    }
    if (p_.trigger_source == "param") {
        return node_.get_parameter("trigger_step").as_bool();
    }
    if (p_.trigger_source == "service") {
        return service_trigger_.load();
    }
    if (p_.trigger_source == "rc") {
        return rc_trigger_.load();
    }
    return (node_.now() - phase_start_).seconds() >= p_.settle_duration_s;
}

void StepTestMode::resetTrigger() {
    service_trigger_ = false;
    abort_requested_ = false;
    if (node_.get_parameter("trigger_step").as_bool()) {
        node_.set_parameter(rclcpp::Parameter("trigger_step", false));
    }
}

void StepTestMode::onActivate() {
    loadParameters();
    resetTrigger();
    state_ = StepState::SETTLING;
    phase_start_ = node_.now();
    RCLCPP_INFO(node_.get_logger(), "StepTest ACTIVADO | variable=%s | disparo=%s",
        node_.get_parameter("step_variable").as_string().c_str(), p_.trigger_source.c_str());
}

void StepTestMode::onDeactivate() {
    state_ = StepState::INACTIVE;
    RCLCPP_INFO(node_.get_logger(), "StepTest DESACTIVADO.");
}

void StepTestMode::updateSetpoint(float dt_s) {
    (void)dt_s;
    if (state_ == StepState::INACTIVE) { return; }

    const auto now = node_.now();
    const double elapsed = (now - phase_start_).seconds();
    bool stepping = false;

    if (abort_requested_.load() && state_ == StepState::STEP_ACTIVE) {
        state_ = StepState::RECOVERY;
        phase_start_ = now;
        abort_requested_ = false;
        RCLCPP_WARN(node_.get_logger(), "Escalon ABORTADO.");
    }

    switch (state_) {
        case StepState::SETTLING:
            if (triggerFired()) {
                state_ = StepState::STEP_ACTIVE;
                phase_start_ = now;
                RCLCPP_INFO(node_.get_logger(), "ESCALON APLICADO (t=0).");
            }
            break;
        case StepState::STEP_ACTIVE:
            stepping = true;
            if (elapsed >= p_.step_duration_s) {
                state_ = StepState::RECOVERY;
                phase_start_ = now;
                stepping = false;
                RCLCPP_INFO(node_.get_logger(), "Escalon finalizado.");
            }
            break;
        case StepState::RECOVERY:
            if (p_.repeat && elapsed >= p_.recovery_duration_s) {
                state_ = StepState::SETTLING;
                phase_start_ = now;
                resetTrigger();
                RCLCPP_INFO(node_.get_logger(), "Re-armado (repeat=true).");
            }
            break;
        case StepState::INACTIVE:
            return;
    }

    float commanded = 0.0f;
    switch (p_.step_variable) {
        case StepVariable::AIRSPEED:
            commanded = static_cast<float>(p_.airspeed_baseline_mps + 
                       (stepping ? p_.airspeed_step_amplitude_mps : 0.0));
            commanded = std::clamp(commanded, static_cast<float>(p_.airspeed_min_mps),
                                 static_cast<float>(p_.airspeed_max_mps));
            break;
        case StepVariable::HEIGHT_RATE:
            commanded = stepping ? static_cast<float>(p_.height_rate_step_mps) : 0.0f;
            break;
        case StepVariable::THROTTLE:
            commanded = static_cast<float>(p_.throttle_baseline +
                       (stepping ? p_.throttle_step_amplitude : 0.0));
            commanded = std::clamp(commanded, 0.0f, 1.0f);
            break;
    }
    applySetpoint(commanded);
    publishTelemetry(commanded);
}

void StepTestMode::applySetpoint(float commanded) {
    px4_ros2::FwLateralSetpoint lateral{};
    lateral.lateral_acceleration = 0.0f;

    px4_ros2::FwLongitudinalSetpoint longitudinal{};
    switch (p_.step_variable) {
        case StepVariable::AIRSPEED:
            longitudinal.equivalent_airspeed = commanded;
            longitudinal.height_rate = 0.0f;
            break;
        case StepVariable::HEIGHT_RATE:
            longitudinal.equivalent_airspeed = static_cast<float>(p_.airspeed_baseline_mps);
            longitudinal.height_rate = commanded;
            break;
        case StepVariable::THROTTLE:
            longitudinal.throttle_direct = commanded;
            break;
    }
    setpoint_->update(lateral, longitudinal);
}

void StepTestMode::publishTelemetry(float commanded) {
    std_msgs::msg::Float32 v;
    v.data = commanded;
    commanded_pub_->publish(v);

    std_msgs::msg::String s;
    s.data = stateName(state_);
    state_pub_->publish(s);

    std_msgs::msg::Float32 airspeed_msg;
    airspeed_msg.data = last_airspeed_mps_;
    airspeed_pub_->publish(airspeed_msg);

    std_msgs::msg::Float32 accel_msg;
    accel_msg.data = last_acceleration_fwd_mps2_;
    acceleration_pub_->publish(accel_msg);

    std_msgs::msg::Float32 altitude_msg;
    altitude_msg.data = last_altitude_m_;
    altitude_pub_->publish(altitude_msg);
}
```

Guarda con `Ctrl+O`, `Enter`, `Ctrl+X`.

### 4.4 Inicializador: `src/main.cpp`

```bash
nano src/main.cpp
```

**Contenido:**

```cpp
#include <rclcpp/rclcpp.hpp>
#include "step_test_mode.hpp"

int main(int argc, char * argv[]) {
    rclcpp::init(argc, argv);
    auto node = std::make_shared<rclcpp::Node>("step_test_node");
    auto mode = std::make_shared<StepTestMode>(*node);

    if (!mode->doRegister()) {
        RCLCPP_ERROR(node->get_logger(),
            "Fallo al registrar StepTest. Verifica que MicroXRCEAgent este corriendo "
            "y que px4_msgs coincida con el firmware.");
        rclcpp::shutdown();
        return 1;
    }
    RCLCPP_INFO(node->get_logger(), "Modo StepTest registrado. Seleccionalo desde QGC.");
    rclcpp::spin(node);
    rclcpp::shutdown();
    return 0;
}
```

Guarda.

### 4.5 Build: `CMakeLists.txt`

```bash
nano CMakeLists.txt
```

**Contenido:**

```cmake
cmake_minimum_required(VERSION 3.8)
project(step_test_mode)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(px4_msgs REQUIRED)
find_package(px4_ros2_cpp REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)

add_executable(step_test_node
  src/main.cpp
  src/step_test_mode.cpp
)

target_include_directories(step_test_node PRIVATE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

ament_target_dependencies(step_test_node
  rclcpp
  px4_msgs
  px4_ros2_cpp
  std_msgs
  std_srvs
)

install(TARGETS step_test_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()
```

Guarda.

### 4.6 Compilar el Paquete

```bash
cd ~/ros2_ws
colcon build --symlink-install
```

Si hay error de congelamiento:
```bash
rm -rf build/px4_ros2_cpp install/px4_ros2_cpp log
export MAKEFLAGS="-j1"
export CMAKE_BUILD_PARALLEL_LEVEL=1
colcon build --symlink-install --parallel-workers 1 --cmake-args -DCMAKE_BUILD_TYPE=Release
source install/setup.bash
```

Si compila exitosamente:
```bash
source install/setup.bash
```

---

## PARTE V: SIMULACIÓN SITL (Gazebo + PX4)

### 5.1 Descarga de QGroundControl Daily Build

Descarga desde: https://docs.px4.io/main/en/dev_setup/qgc_daily_build

Instala en Windows.

### 5.2 Lanzar la Simulación (Terminal 1 - WSL2)

```bash
cd ~/PX4-Autopilot
make px4_sitl gz_standard_vtol
```

Gazebo abrirá. La aeronave estará en tierra. En la **consola de PX4** (que aparecerá tras Gazebo):
```
pxh> commander arm
pxh> commander takeoff
```

La aeronave despega y orbita.

### 5.3 Iniciar Agente DDS (Terminal 2 - WSL2)

```bash
MicroXRCEAgent udp4 -p 8888
```

Verás mensajes de conexión UDP.

### 5.4 Ejecutar Nodo StepTest (Terminal 3 - WSL2)

```bash
source /opt/ros/jazzy/setup.bash
source ~/ros2_ws/install/setup.bash
ros2 run step_test_mode step_test_node --ros-args \
  -p trigger_source:=time \
  -p settle_duration_s:=5.0 \
  -p airspeed_step_amplitude_mps:=4.0
```

**Explicación de parámetros:**
- `trigger_source:=time` → escalón automático tras settle_duration_s
- `settle_duration_s:=5.0` → espera 5 segundos antes de aplicar escalón
- `airspeed_step_amplitude_mps:=4.0` → amplitud de salto: +4 m/s

Verás logs en la terminal:
```
[step_test_node] INFO: StepTest ACTIVADO | variable=airspeed | disparo=time
```

### 5.5 Seleccionar Modo en QGroundControl

1. En QGC (Windows), en la esquina superior izquierda verás **Flight Mode**
2. Despliega el dropdown y selecciona **StepTest**
3. Observa en la pantalla de telemetría que la aeronave:
   - Mantiene airspeed base (15 m/s) durante 5 s (SETTLING)
   - Salta a 19 m/s (+4 m/s) durante 6 s (STEP_ACTIVE)
   - Retorna a 15 m/s (RECOVERY)

**Terminal 1** (PX4) mostrará telemetría de aceleración, altitud, velocidad.

---

## PARTE VI: EXTRACCIÓN Y PROCESAMIENTO DE TELEMETRÍA

### 6.1 Extraer Archivo ULog

El simulador registra automáticamente en la SD virtual. En **Terminal WSL2**:

```bash
cp $(ls -t ~/PX4-Autopilot/build/px4_sitl_default/rootfs/log/2026-09-21/*.ulg | head -n 1) /mnt/c/Users/cesar/Desktop/ensayo_escalon.ulg
```

Reemplaza la fecha con el día actual.

### 6.2 Convertir ULog a CSV (PowerShell - Windows)

```powershell
cd C:\Users\cesar\Desktop
pip install pyulog
ulog2csv ensayo_escalon.ulg
```

Se generarán múltiples CSV. Los críticos:
- `ensayo_escalon_fixed_wing_longitudinal_setpoint_0.csv` (input u(t))
- `ensayo_escalon_airspeed_validated_0.csv` (respuesta V∞)
- `ensayo_escalon_vehicle_angular_velocity_0.csv` (tasa q)
- `ensayo_escalon_vehicle_acceleration_0.csv` (aceleraciones)

### 6.3 Análisis con Python

Script para visualizar fugoide y tiempos cortos:

```python
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

# Carga
setpoint = pd.read_csv('ensayo_escalon_fixed_wing_longitudinal_setpoint_0.csv')
airspeed = pd.read_csv('ensayo_escalon_airspeed_validated_0.csv')
rates = pd.read_csv('ensayo_escalon_vehicle_angular_velocity_0.csv')

# Normaliza tiempo (microsegundos a segundos relativos)
t0_sp = setpoint['timestamp'].iloc[0]
t0_as = airspeed['timestamp'].iloc[0]
t0_ra = rates['timestamp'].iloc[0]

setpoint['t'] = (setpoint['timestamp'] - t0_sp) / 1e6
airspeed['t'] = (airspeed['timestamp'] - t0_as) / 1e6
rates['t'] = (rates['timestamp'] - t0_ra) / 1e6

# Plot
fig, (ax1, ax2) = plt.subplots(2, 1, sharex=True, figsize=(12, 8))

# Fugoide
ax1.plot(setpoint['t'], setpoint['equivalent_airspeed'], 'r--', linewidth=2,
         label='Airspeed Comandado u(t)')
ax1.plot(airspeed['t'], airspeed['calibrated_airspeed_m_s'], 'b-', linewidth=1.5,
         label='Airspeed Real V∞')
ax1.set_ylabel('Velocidad Aérea (m/s)', fontsize=11)
ax1.legend(loc='best')
ax1.grid(True, alpha=0.3)
ax1.set_title('Modo Fugoide (Dinámica Lenta)', fontsize=12, fontweight='bold')

# Tiempos Cortos
ax2.plot(rates['t'], rates['xyz[1]'], 'g-', linewidth=1.5,
         label='Tasa de Cabeceo q(t)')
ax2.set_xlabel('Tiempo t (s)', fontsize=11)
ax2.set_ylabel('Tasa Angular q (rad/s)', fontsize=11)
ax2.legend(loc='best')
ax2.grid(True, alpha=0.3)
ax2.set_title('Modo Tiempos Cortos (Dinámica Rápida)', fontsize=12, fontweight='bold')

plt.tight_layout()
plt.show()

# Análisis de parámetros (opcional)
# Máximo y estado estable
v_max = airspeed['calibrated_airspeed_m_s'].max()
v_base = airspeed['calibrated_airspeed_m_s'].iloc[int(len(airspeed)*0.1)]  # primeros 10%
v_steady = airspeed['calibrated_airspeed_m_s'].iloc[-100:].mean()  # últimos muestras

Mp = (v_max - v_steady) / (v_steady - v_base)
zeta = np.sqrt(np.log(Mp)**2 / (np.pi**2 + np.log(Mp)**2))
print(f"Máximo: {v_max:.2f} m/s")
print(f"Estado Estable: {v_steady:.2f} m/s")
print(f"Sobretiro Mp: {Mp:.3f}")
print(f"Factor Amortiguamiento ζ: {zeta:.3f}")
```

---

## PARTE VII: PRUEBAS DE VUELO CON HARDWARE (Pixhawk 6x + Pi 5)

### 7.1 Configuración de Hardware

**Conexión Serial UART (Pixhawk 6x ↔ Raspberry Pi 5):**

| Pixhawk 6x TELEM 2 | Raspberry Pi 5 GPIO |
|---|---|
| Pin 2 (TXD) | GPIO 15 (RXD, pin físico 10) |
| Pin 3 (RXD) | GPIO 14 (TXD, pin físico 8) |
| Pin 6 (GND) | GND (pin físico 6) |

**⚠️ CRÍTICO**: NO conectes Pin 1 (5V) de TELEM 2 al GPIO de Pi 5. Ambas deben tener fuentes de poder independientes.

### 7.2 Instalación de Software en Raspberry Pi 5

En la Pi 5 (Ubuntu 24.04):

```bash
sudo apt update && sudo apt install -y git build-essential cmake \
  python3-colcon-common-extensions python3-rosdep
sudo rosdep init
rosdep update
```

Instala PX4 v1.17 en la Pi:
```bash
cd ~
git clone -b v1.17.0 https://github.com/PX4/PX4-Autopilot.git
```

Instala Micro-XRCE-DDS Agent:
```bash
cd ~
git clone -b v2.4.3 https://github.com/eProsima/Micro-XRCE-DDS-Agent.git
cd Micro-XRCE-DDS-Agent
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install
```

Crea workspace ROS 2:
```bash
mkdir -p ~/ros2_ws/src
cd ~/ros2_ws/src
git clone --recursive https://github.com/PX4/px4_msgs.git
cd px4_msgs && git checkout release/1.17 && cd ..
git clone --recursive https://github.com/Auterion/px4-ros2-interface-lib.git
cd px4-ros2-interface-lib && git checkout release/1.17 && cd ..
source /opt/ros/jazzy/setup.bash
cd ~/ros2_ws
rosdep install --from-paths src --ignore-src -r -y
colcon build --symlink-install
source install/setup.bash
```

Copia el paquete `step_test_mode`:
```bash
# Desde tu laptop Windows (WSL2), copia la carpeta step_test_mode a la Pi 5
# En la Pi 5:
cd ~/ros2_ws/src
# Pega el directorio step_test_mode aquí
cd ~/ros2_ws
colcon build --symlink-install
source install/setup.bash
```

### 7.3 Configuración de Parámetros en QGroundControl

1. Conecta Pixhawk 6x a laptop con QGC
2. **Parameters** → busca `SER_TEL2_BAUD` → establece a **921600**
3. **Parameters** → busca `UXRCE_DDS_CFG` → establece a **2** (cliente UART en puerto serial)
4. **Parameters** → busca `MAV_0_MODE` → establece modo correspondiente

Guarda parámetros.

### 7.4 Protocolo de Banco (Before Flight Test)

1. **Retira hélice** (seguridad)
2. **Alimenta** Pixhawk + Pi 5
3. **En Pi 5, inicia agente DDS:**
   ```bash
   MicroXRCEAgent serial --dev /dev/ttyAMA0 -b 921600
   ```
4. **En otra terminal Pi 5, ejecuta nodo:**
   ```bash
   source /opt/ros/jazzy/setup.bash
   source ~/ros2_ws/install/setup.bash
   ros2 run step_test_mode step_test_node --ros-args \
     -p trigger_source:=rc -p rc_aux_channel:=1 -p rc_trigger_level:=0.5
   ```
5. **Abre QGC, verifica telemetría**
6. **Selecciona modo StepTest desde QGC o RC switch**
7. **Observa respuesta de superficies de control** (elevador debe responder)

### 7.5 Vuelo de Prueba

1. **Instala hélice**
2. **Despega manualmente** o en modo Auto
3. **Alcanza altitud de 100 m mínimo**
4. **Activa modo StepTest** desde RC o QGC
5. **Registra datos** (telemetría descargable en SD)
6. **Retorna a piloto manual si es necesario**
7. **Aterriza**

**Extrae archivos ULog de la Pixhawk y procesa con Python** (sección 6.3).

---

## PARTE VIII: TROUBLESHOOTING

| Problema | Causa | Solución |
|---|---|---|
| `MicroXRCEAgent` no se conecta | Baud rate incorrecto | Verifica `SER_TEL2_BAUD` = 921600 en QGC |
| Nodo no registra modo | `px4_msgs` versión mismatch | Verifica `ros2 interface package px4_msgs` |
| Gazebo no abre | Drivers gráficos | `sudo apt install nvidia-driver-xxx` (si aplica) |
| ULog vacío | Modo no grabó datos | Activa modo en QGC antes de iniciar grabación |
| CSV conversion falla | Archivo ULog corrupto | Re-ejecuta ensayo, vuelve a extraer |

---

## REFERENCIA DE COMANDOS

### Setup One-Liner (después de WSL2 instalado)
```bash
cd ~ && git clone -b v1.17.0 https://github.com/PX4/PX4-Autopilot.git --recursive && \
bash ~/PX4-Autopilot/Tools/setup/ubuntu.sh && \
mkdir -p ~/ros2_ws/src && cd ~/ros2_ws/src && \
git clone -b v2.4.3 https://github.com/eProsima/Micro-XRCE-DDS-Agent.git && \
cd Micro-XRCE-DDS-Agent && mkdir build && cd build && cmake .. && make -j$(nproc) && sudo make install && \
cd ~/ros2_ws/src && \
git clone --recursive https://github.com/PX4/px4_msgs.git && \
cd px4_msgs && git checkout release/1.17 && cd .. && \
git clone --recursive https://github.com/Auterion/px4-ros2-interface-lib.git && \
cd px4-ros2-interface-lib && git checkout release/1.17
```

### Simulación (3 terminales paralelas)
```bash
# Terminal 1
cd ~/PX4-Autopilot && make px4_sitl gz_standard_vtol

# Terminal 2
MicroXRCEAgent udp4 -p 8888

# Terminal 3
source /opt/ros/jazzy/setup.bash && source ~/ros2_ws/install/setup.bash && \
ros2 run step_test_mode step_test_node --ros-args \
  -p trigger_source:=time -p settle_duration_s:=5.0 \
  -p airspeed_step_amplitude_mps:=4.0
```

---

## ANEXOS

### A. Interpretación de Parámetros de Identificación

Tras procesar CSV y obtener **Máximo (Vₘₐₓ)**, **Estado Estable (Vₛₛ)**, **Línea Base (Vᵦₐₛₑ)**:

$$M_p = \frac{V_{max} - V_{ss}}{V_{ss} - V_{base}}$$

$$\zeta = \sqrt{\frac{\ln^2(M_p)}{\pi^2 + \ln^2(M_p)}}$$

$$\omega_n = \frac{2\pi}{T_d \sqrt{1 - \zeta^2}}$$ 
(donde Tₐ es período entre picos sucesivos)

Estos parámetros caracterizan el **Modo Fugoide**. El **Modo de Tiempos Cortos** se identifica a partir de `vehicle_angular_velocity` (q).

### B. Parámetros ROS 2 Dinámicos

| Parámetro | Rango | Significado |
|---|---|---|
| `trigger_source` | `time`, `param`, `service`, `rc` | Método de disparo del escalón |
| `step_variable` | `airspeed`, `height_rate`, `throttle` | Variable a perturbar |
| `settle_duration_s` | > 0 | Tiempo de estabilización inicial |
| `step_duration_s` | > 0 | Duración del escalón aplicado |
| `recovery_duration_s` | > 0 | Tiempo de retorno a consigna base |
| `airspeed_step_amplitude_mps` | ±N | Amplitud del salto en m/s |
| `repeat` | true/false | Re-armar automáticamente tras RECOVERY |

Modifica en **tiempo de ejecución**:
```bash
ros2 param set /step_test_node airspeed_step_amplitude_mps 3.5
```

---

**Documento Consolidado**: Versión 1.0 | Septiembre 2026
