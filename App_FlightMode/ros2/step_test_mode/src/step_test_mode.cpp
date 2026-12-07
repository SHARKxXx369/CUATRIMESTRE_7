#include "step_test_mode.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>
#include <type_traits>

namespace
{
    constexpr const char* kModeName = "StepTest";
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kHalfPi = 0.5 * kPi;

    // Desviación máxima de (reloj del nodo - timestamp PX4) respecto a su valor
    // seguido. Mayor = timestamp en otra base de tiempo (p. ej. tiempo crudo de
    // arranque de PX4 sin la traducción del timesync). Los escalones normales del
    // timesync uXRCE-DDS (~1.3 s medidos en SITL) quedan dentro y se absorben.
    constexpr double kMaxTimestampJumpS = 2.0;
    // Si la nueva base de tiempo se mantiene este numero de muestras seguidas,
    // se acepta como la nueva referencia (reinicio de PX4 o timesync re-convergido).
    constexpr uint32_t kTimestampRebaseSamples = 100;
    // Ganancia por muestra del seguimiento del offset (~500 muestras/s: tau ~ 0.2 s).
    constexpr double kTimestampOffsetGain = 0.01;
    // Saltos entre kMaxTimestampJumpS y este valor son escalones del timesync (en SITL se
    // midieron de 1.3 a 3.9 s): se aceptan y el offset se resincroniza al instante. Saltos
    // mayores son otra base de tiempo (tiempo crudo de PX4: ~1e9 s) y se descartan.
    constexpr double kMaxTimesyncStepS = 3600.0;

    // Calculando la versión de todos los tópicos PX4
    template<typename T, typename = void>
    struct HasMessageVersion : std::false_type
    {
    };

    template<typename T>
    struct HasMessageVersion<T, std::void_t<decltype(T::MESSAGE_VERSION)>> : std::true_type {};

    template<typename T>
    std::string px4Topic(const std::string& base)
    {
        if constexpr (HasMessageVersion<T>::value) {
            if constexpr (T::MESSAGE_VERSION == 0) {
                return base;
            }
            else {
                return base + "_v" + std::to_string(T::MESSAGE_VERSION);
            }
        }
        else {
            // Mensaje PX4 sin MESSAGE_VERSION: usa el nombre normal sin sufijo.
            return base;
        }
    }


    StepVariable parseStepVariable(const std::string& s)
    {
        if (s == "height_rate") { return StepVariable::HEIGHT_RATE; }
        if (s == "throttle") { return StepVariable::THROTTLE; }
        if (s == "surface_doublet") { return StepVariable::SURFACE_DOUBLET; }
        return StepVariable::AIRSPEED;
    }

    const char* stateName(StepState s)
    {
        switch (s) {
        case StepState::INACTIVE: return "INACTIVE";
        case StepState::SETTLING: return "SETTLING";
        case StepState::STEP_1_ACTIVE: return "STEP_1_ACTIVE";
        case StepState::TURN_1: return "TURN_1";
        case StepState::CRUISE_2: return "CRUISE_2";
        case StepState::STEP_2_ACTIVE: return "STEP_2_ACTIVE";
        case StepState::TURN_2: return "TURN_2";
        case StepState::HANDOFF_HOLD: return "HANDOFF_HOLD";
        case StepState::COMPLETE: return "COMPLETE";
        }
        return "UNKNOWN";
    }

}  // namespace

StepTestMode::StepTestMode(rclcpp::Node& node)
    : px4_ros2::ModeBase(node, px4_ros2::ModeBase::Settings{ kModeName }),
    node_(node)
{
    const auto clock_type =
        node_.get_clock()->get_clock_type();

    last_position_rx_time_ =
        rclcpp::Time(0, 0, clock_type);
    last_position_message_rx_time_ =
        rclcpp::Time(0, 0, clock_type);
    last_actuator_rx_time_ =
        rclcpp::Time(0, 0, clock_type);
    last_motor_rx_time_ =
        rclcpp::Time(0, 0, clock_type);
    last_airspeed_rx_time_ =
        rclcpp::Time(0, 0, clock_type);
    last_angular_velocity_rx_time_ =
        rclcpp::Time(0, 0, clock_type);
    last_attitude_rx_time_ =
        rclcpp::Time(0, 0, clock_type);

    // Interfaces de setpoint
    // Vuelo normal: controladores FW internos de PX4.
    fw_setpoint_ =
        std::make_shared<
        px4_ros2::FwLateralLongitudinalSetpointType>(*this);
    // Doublet: control directo de servos.
    direct_actuator_setpoint_ =
        std::make_shared<
        px4_ros2::DirectActuatorsSetpointType>(*this);
    setSetpointType(false);

    // Parametros
    declareParameters();
    loadParameters();

    doublet_surface_ =
        parseDoubletSurface(p_.surface_doublet_surface);
    param_cb_ =
        node_.add_post_set_parameters_callback(
            std::bind(
                &StepTestMode::onParametersUpdated,
                this,
                std::placeholders::_1));

    // QoS compatible con publicaciones PX4
    rclcpp::QoS px4_qos(rclcpp::KeepLast(5));
    px4_qos.best_effort();
    px4_qos.durability_volatile();

    // Construccion de nombres PX4 con MESSAGE_VERSION
    const std::string rc_topic =
        px4Topic<px4_msgs::msg::ManualControlSetpoint>(
            "/fmu/out/manual_control_setpoint");
    const std::string airspeed_topic =
        px4Topic<px4_msgs::msg::AirspeedValidated>(
            "/fmu/out/airspeed_validated");
    const std::string acceleration_topic =
        px4Topic<px4_msgs::msg::VehicleAcceleration>(
            "/fmu/out/vehicle_acceleration");
    const std::string local_position_topic =
        px4Topic<px4_msgs::msg::VehicleLocalPosition>(
            "/fmu/out/vehicle_local_position");
    const std::string angular_velocity_topic =
        px4Topic<px4_msgs::msg::VehicleAngularVelocity>(
            "/fmu/out/vehicle_angular_velocity");
    const std::string attitude_topic =
        px4Topic<px4_msgs::msg::VehicleAttitude>(
            "/fmu/out/vehicle_attitude");
    const std::string actuator_servos_topic =
        px4Topic<px4_msgs::msg::ActuatorServos>(
            "/fmu/out/actuator_servos");
    const std::string actuator_motors_topic =
        px4Topic<px4_msgs::msg::ActuatorMotors>(
            "/fmu/out/actuator_motors");
    const std::string vehicle_command_topic =
        px4Topic<px4_msgs::msg::VehicleCommand>(
            "/fmu/in/vehicle_command");
    const std::string vehicle_status_topic =
        px4Topic<px4_msgs::msg::VehicleStatus>(
            "/fmu/out/vehicle_status");
    const std::string vehicle_command_ack_topic =
        px4Topic<px4_msgs::msg::VehicleCommandAck>(
            "/fmu/out/vehicle_command_ack");

    // Suscripciones PX4 -> ROS 2
    rc_sub_ =
        node_.create_subscription<
        px4_msgs::msg::ManualControlSetpoint>(
            rc_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onManualControl,
                this,
                std::placeholders::_1));
    airspeed_sub_ =
        node_.create_subscription<
        px4_msgs::msg::AirspeedValidated>(
            airspeed_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onAirspeedValidated,
                this,
                std::placeholders::_1));
    accel_sub_ =
        node_.create_subscription<
        px4_msgs::msg::VehicleAcceleration>(
            acceleration_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onVehicleAcceleration,
                this,
                std::placeholders::_1));
    local_pos_sub_ =
        node_.create_subscription<
        px4_msgs::msg::VehicleLocalPosition>(
            local_position_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onVehicleLocalPosition,
                this,
                std::placeholders::_1));
    angular_velocity_sub_ =
        node_.create_subscription<
        px4_msgs::msg::VehicleAngularVelocity>(
            angular_velocity_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onVehicleAngularVelocity,
                this,
                std::placeholders::_1));
    attitude_sub_ =
        node_.create_subscription<
        px4_msgs::msg::VehicleAttitude>(
            attitude_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onVehicleAttitude,
                this,
                std::placeholders::_1));
    actuator_servos_sub_ =
        node_.create_subscription<
        px4_msgs::msg::ActuatorServos>(
            actuator_servos_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onActuatorServos,
                this,
                std::placeholders::_1));
    actuator_motors_sub_ =
        node_.create_subscription<
        px4_msgs::msg::ActuatorMotors>(
            actuator_motors_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onActuatorMotors,
                this,
                std::placeholders::_1));
    vehicle_status_sub_ =
        node_.create_subscription<
        px4_msgs::msg::VehicleStatus>(
            vehicle_status_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onVehicleStatus,
                this,
                std::placeholders::_1));
    vehicle_command_ack_sub_ =
        node_.create_subscription<
        px4_msgs::msg::VehicleCommandAck>(
            vehicle_command_ack_topic,
            px4_qos,
            std::bind(
                &StepTestMode::onVehicleCommandAck,
                this,
                std::placeholders::_1));

    // Mostrar los topics PX4 realmente utilizados
    RCLCPP_INFO(
        node_.get_logger(),
        "PX4 topics resueltos:");
    RCLCPP_INFO(
        node_.get_logger(),
        "  RC               -> %s",
        rc_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Airspeed         -> %s",
        airspeed_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Acceleration     -> %s",
        acceleration_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Local position   -> %s",
        local_position_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Angular velocity -> %s",
        angular_velocity_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Attitude         -> %s",
        attitude_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Actuator servos  -> %s",
        actuator_servos_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Actuator motors  -> %s",
        actuator_motors_topic.c_str());
    RCLCPP_INFO(
        node_.get_logger(),
        "  Vehicle command  -> %s",
        vehicle_command_topic.c_str());

    // Servicios
    trigger_srv_ =
        node_.create_service<std_srvs::srv::Trigger>(
            "~/trigger",
            [this](
                const std_srvs::srv::Trigger::Request::SharedPtr,
                std_srvs::srv::Trigger::Response::SharedPtr res)
            {
                service_trigger_ = true;
                res->success = true;
                res->message =
                    "Primer escalon/doublet solicitado.";
            });

    abort_srv_ =
        node_.create_service<std_srvs::srv::Trigger>(
            "~/abort",
            [this](
                const std_srvs::srv::Trigger::Request::SharedPtr,
                std_srvs::srv::Trigger::Response::SharedPtr res)
            {
                abort_requested_ = true;
                res->success = true;
                res->message =
                    "Abort requested.";
            });

    // Publishers ROS 2 de telemetria del StepTest
    commanded_pub_ =
        node_.create_publisher<std_msgs::msg::Float32>(
            "~/commanded_value",
            10);
    state_pub_ =
        node_.create_publisher<std_msgs::msg::String>(
            "~/state",
            10);
    airspeed_pub_ =
        node_.create_publisher<std_msgs::msg::Float32>(
            "~/airspeed_feedback",
            20);
    acceleration_pub_ =
        node_.create_publisher<std_msgs::msg::Float32>(
            "~/acceleration_forward",
            20);
    altitude_pub_ =
        node_.create_publisher<std_msgs::msg::Float32>(
            "~/altitude",
            20);
    position_ned_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/position_ned",
            20);
    heading_pub_ =
        node_.create_publisher<std_msgs::msg::Float32>(
            "~/heading",
            20);
    angular_velocity_frd_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/angular_velocity_frd",
            20);
    angular_acceleration_frd_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/angular_acceleration_frd",
            20);
    velocity_ned_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/velocity_ned",
            20);
    acceleration_frd_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/acceleration_frd",
            20);
    attitude_euler_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/attitude_euler",
            20);
    airspeed_vector_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/airspeed",
            20);

    // Telemetria del doublet
    // x = aileron
    // y = elevator
    // z = rudder
    // Valores normalizados [-1, 1].
    surface_doublet_command_pub_ =
        node_.create_publisher<
        geometry_msgs::msg::Vector3Stamped>(
            "~/surface_doublet_command",
            20);
    surface_doublet_delta_pub_ =
        node_.create_publisher<std_msgs::msg::Float32>(
            "~/surface_doublet_delta",
            20);

    // ROS 2 -> PX4
    vehicle_command_pub_ =
        node_.create_publisher<px4_msgs::msg::VehicleCommand>(
            vehicle_command_topic, px4_qos);
}

void StepTestMode::declareParameters()
{
    node_.declare_parameter<std::string>("trigger_source", p_.trigger_source);
    node_.declare_parameter<std::string>("step_variable", "airspeed");

    node_.declare_parameter<double>("settle_duration_s", p_.settle_duration_s);
    node_.declare_parameter<double>("step_duration_s", p_.step_duration_s);
    node_.declare_parameter<double>("cruise_between_steps_s", p_.cruise_between_steps_s);

    // Parámetros temporales
    node_.declare_parameter<double>("trim_airspeed_tolerance_mps", p_.trim_airspeed_tolerance_mps);
    node_.declare_parameter<double>("trim_pitch_rate_tolerance_rad_s", p_.trim_pitch_rate_tolerance_rad_s);
    node_.declare_parameter<double>("trim_roll_rate_tolerance_rad_s", p_.trim_roll_rate_tolerance_rad_s);
    node_.declare_parameter<double>("trim_yaw_rate_tolerance_rad_s", p_.trim_yaw_rate_tolerance_rad_s);
    node_.declare_parameter<double>("trim_roll_tolerance_deg", p_.trim_roll_tolerance_deg);
    node_.declare_parameter<double>("trim_hold_duration_s", p_.trim_hold_duration_s);
    node_.declare_parameter<double>("trim_wait_timeout_s", p_.trim_wait_timeout_s);
    node_.declare_parameter<double>("trim_filter_tau_s", p_.trim_filter_tau_s);
    node_.declare_parameter<double>("trim_rate_spike_factor", p_.trim_rate_spike_factor);
    node_.declare_parameter<bool>("airspeed_baseline_from_current", p_.airspeed_baseline_from_current);

    // Watchdogs
    node_.declare_parameter<double>("position_message_timeout_s", p_.position_message_timeout_s);
    node_.declare_parameter<double>("position_valid_timeout_s", p_.position_valid_timeout_s);
    node_.declare_parameter<double>("airspeed_timeout_s", p_.airspeed_timeout_s);
    node_.declare_parameter<double>("angular_velocity_timeout_s", p_.angular_velocity_timeout_s);
    node_.declare_parameter<double>("attitude_timeout_s", p_.attitude_timeout_s);
    node_.declare_parameter<double>("heading_timeout_s", p_.heading_timeout_s);
    node_.declare_parameter<double>("vehicle_status_timeout_s", p_.vehicle_status_timeout_s);

    // Envolvente de vuelo
    node_.declare_parameter<double>("envelope_min_airspeed_mps", p_.envelope_min_airspeed_mps);
    node_.declare_parameter<double>("envelope_max_roll_deg", p_.envelope_max_roll_deg);
    node_.declare_parameter<double>("envelope_max_pitch_deg", p_.envelope_max_pitch_deg);
    node_.declare_parameter<double>("envelope_violation_time_s", p_.envelope_violation_time_s);

    node_.declare_parameter<double>("hold_retry_period_s", p_.hold_retry_period_s);
    node_.declare_parameter<double>("hold_transition_timeout_s", p_.hold_transition_timeout_s);

    node_.declare_parameter<double>("airspeed_baseline_mps", p_.airspeed_baseline_mps);
    node_.declare_parameter<double>("airspeed_step_amplitude_mps", p_.airspeed_step_amplitude_mps);
    node_.declare_parameter<double>("height_rate_step_mps", p_.height_rate_step_mps);
    node_.declare_parameter<double>("throttle_baseline", p_.throttle_baseline);
    node_.declare_parameter<double>("throttle_step_amplitude", p_.throttle_step_amplitude);
    node_.declare_parameter<double>("airspeed_min_mps", p_.airspeed_min_mps);
    node_.declare_parameter<double>("airspeed_max_mps", p_.airspeed_max_mps);

    node_.declare_parameter<int>("rc_aux_channel", p_.rc_aux_channel);
    node_.declare_parameter<double>("rc_trigger_level", p_.rc_trigger_level);

    node_.declare_parameter<double>("oval_straight_length_m", p_.oval_straight_length_m);
    node_.declare_parameter<double>("oval_turn_radius_m", p_.oval_turn_radius_m);
    node_.declare_parameter<bool>("auto_size_oval_straight", p_.auto_size_oval_straight);
    node_.declare_parameter<double>("oval_length_margin_m", p_.oval_length_margin_m);
    node_.declare_parameter<double>("path_lookahead_m", p_.path_lookahead_m);
    node_.declare_parameter<double>("path_correction_gain", p_.path_correction_gain);
    node_.declare_parameter<double>("turn_completion_tolerance_m", p_.turn_completion_tolerance_m);
    node_.declare_parameter<double>("turn_timeout_s", p_.turn_timeout_s);
    node_.declare_parameter<bool>("use_turn_lateral_accel_ff", p_.use_turn_lateral_accel_ff);
    node_.declare_parameter<double>("max_turn_lateral_accel_mps2", p_.max_turn_lateral_accel_mps2);

    node_.declare_parameter<bool>(
        "enable_surface_doublet", p_.enable_surface_doublet);
    node_.declare_parameter<std::string>(
        "surface_doublet_surface", p_.surface_doublet_surface);
    node_.declare_parameter<double>(
        "surface_doublet_amplitude", p_.surface_doublet_amplitude);
    node_.declare_parameter<double>(
        "surface_doublet_half_duration_s", p_.surface_doublet_half_duration_s);
    node_.declare_parameter<double>(
        "surface_doublet_recovery_s", p_.surface_doublet_recovery_s);
    node_.declare_parameter<double>(
        "actuator_baseline_timeout_s", p_.actuator_baseline_timeout_s);
    node_.declare_parameter<int>("aileron_servo_index", p_.aileron_servo_index);
    node_.declare_parameter<int>("elevator_servo_index", p_.elevator_servo_index);
    node_.declare_parameter<int>("rudder_servo_index", p_.rudder_servo_index);

    node_.declare_parameter<bool>("trigger_step", false);
}

void StepTestMode::loadParameters()
{
    p_.trigger_source = node_.get_parameter("trigger_source").as_string();
    p_.step_variable = parseStepVariable(node_.get_parameter("step_variable").as_string());

    p_.settle_duration_s = node_.get_parameter("settle_duration_s").as_double();
    p_.step_duration_s = node_.get_parameter("step_duration_s").as_double();
    p_.cruise_between_steps_s = node_.get_parameter("cruise_between_steps_s").as_double();

    p_.trim_airspeed_tolerance_mps = node_.get_parameter("trim_airspeed_tolerance_mps").as_double();
    p_.trim_pitch_rate_tolerance_rad_s = node_.get_parameter("trim_pitch_rate_tolerance_rad_s").as_double();
    p_.trim_roll_rate_tolerance_rad_s = node_.get_parameter("trim_roll_rate_tolerance_rad_s").as_double();
    p_.trim_yaw_rate_tolerance_rad_s = node_.get_parameter("trim_yaw_rate_tolerance_rad_s").as_double();
    p_.trim_roll_tolerance_deg = node_.get_parameter("trim_roll_tolerance_deg").as_double();
    p_.trim_hold_duration_s = node_.get_parameter("trim_hold_duration_s").as_double();
    p_.trim_wait_timeout_s = node_.get_parameter("trim_wait_timeout_s").as_double();
    p_.trim_filter_tau_s = node_.get_parameter("trim_filter_tau_s").as_double();
    p_.trim_rate_spike_factor = node_.get_parameter("trim_rate_spike_factor").as_double();
    p_.airspeed_baseline_from_current = node_.get_parameter("airspeed_baseline_from_current").as_bool();

    // Cargamos los parametros de los watchdogs
    p_.position_message_timeout_s = node_.get_parameter("position_message_timeout_s").as_double();
    p_.position_valid_timeout_s = node_.get_parameter("position_valid_timeout_s").as_double();
    p_.airspeed_timeout_s = node_.get_parameter("airspeed_timeout_s").as_double();
    p_.angular_velocity_timeout_s = node_.get_parameter("angular_velocity_timeout_s").as_double();
    p_.attitude_timeout_s = node_.get_parameter("attitude_timeout_s").as_double();
    p_.heading_timeout_s = node_.get_parameter("heading_timeout_s").as_double();
    p_.vehicle_status_timeout_s = node_.get_parameter("vehicle_status_timeout_s").as_double();

    p_.envelope_min_airspeed_mps = node_.get_parameter("envelope_min_airspeed_mps").as_double();
    p_.envelope_max_roll_deg = node_.get_parameter("envelope_max_roll_deg").as_double();
    p_.envelope_max_pitch_deg = node_.get_parameter("envelope_max_pitch_deg").as_double();
    p_.envelope_violation_time_s = node_.get_parameter("envelope_violation_time_s").as_double();

    // Parametros de verificación de cambio de modo
    p_.hold_retry_period_s = node_.get_parameter("hold_retry_period_s").as_double();
    p_.hold_transition_timeout_s = node_.get_parameter("hold_transition_timeout_s").as_double();

    p_.airspeed_baseline_mps = node_.get_parameter("airspeed_baseline_mps").as_double();
    p_.airspeed_step_amplitude_mps =
        node_.get_parameter("airspeed_step_amplitude_mps").as_double();
    p_.height_rate_step_mps = node_.get_parameter("height_rate_step_mps").as_double();
    p_.throttle_baseline = node_.get_parameter("throttle_baseline").as_double();
    p_.throttle_step_amplitude =
        node_.get_parameter("throttle_step_amplitude").as_double();
    p_.airspeed_min_mps = node_.get_parameter("airspeed_min_mps").as_double();
    p_.airspeed_max_mps = node_.get_parameter("airspeed_max_mps").as_double();

    p_.rc_aux_channel = static_cast<int>(node_.get_parameter("rc_aux_channel").as_int());
    p_.rc_trigger_level = node_.get_parameter("rc_trigger_level").as_double();

    p_.oval_straight_length_m =
        node_.get_parameter("oval_straight_length_m").as_double();
    p_.oval_turn_radius_m = node_.get_parameter("oval_turn_radius_m").as_double();
    p_.auto_size_oval_straight =
        node_.get_parameter("auto_size_oval_straight").as_bool();
    p_.oval_length_margin_m =
        node_.get_parameter("oval_length_margin_m").as_double();
    p_.path_lookahead_m = node_.get_parameter("path_lookahead_m").as_double();
    p_.path_correction_gain =
        node_.get_parameter("path_correction_gain").as_double();
    p_.turn_completion_tolerance_m =
        node_.get_parameter("turn_completion_tolerance_m").as_double();
    p_.turn_timeout_s = node_.get_parameter("turn_timeout_s").as_double();
    p_.use_turn_lateral_accel_ff =
        node_.get_parameter("use_turn_lateral_accel_ff").as_bool();
    p_.max_turn_lateral_accel_mps2 =
        node_.get_parameter("max_turn_lateral_accel_mps2").as_double();

    p_.enable_surface_doublet =
        node_.get_parameter("enable_surface_doublet").as_bool();
    p_.surface_doublet_surface =
        node_.get_parameter("surface_doublet_surface").as_string();
    p_.surface_doublet_amplitude =
        node_.get_parameter("surface_doublet_amplitude").as_double();
    p_.surface_doublet_half_duration_s =
        node_.get_parameter("surface_doublet_half_duration_s").as_double();
    p_.surface_doublet_recovery_s =
        node_.get_parameter("surface_doublet_recovery_s").as_double();
    p_.actuator_baseline_timeout_s =
        node_.get_parameter("actuator_baseline_timeout_s").as_double();
    p_.aileron_servo_index =
        static_cast<int>(node_.get_parameter("aileron_servo_index").as_int());
    p_.elevator_servo_index =
        static_cast<int>(node_.get_parameter("elevator_servo_index").as_int());
    p_.rudder_servo_index =
        static_cast<int>(node_.get_parameter("rudder_servo_index").as_int());

    doublet_surface_ = parseDoubletSurface(p_.surface_doublet_surface);
}

void StepTestMode::onParametersUpdated(const std::vector<rclcpp::Parameter>& params)
{
    (void)params;

    // La configuracion se congela durante cada ensayo.
    // Los cambios realizados mientras StepTest esta activo se aplican
    // en la siguiente activacion mediante loadParameters().
    if (state_ != StepState::INACTIVE &&
        state_ != StepState::COMPLETE) {
        RCLCPP_WARN(
            node_.get_logger(),
            "Parametros modificados durante StepTest: se aplicaran en la siguiente activacion.");
        return;
    }

    loadParameters();
}

DoubletSurface StepTestMode::parseDoubletSurface(const std::string& s) const
{
    if (s == "aileron") { return DoubletSurface::AILERON; }
    if (s == "rudder") { return DoubletSurface::RUDDER; }
    return DoubletSurface::ELEVATOR;
}

const char* StepTestMode::doubletSurfaceName() const
{
    switch (doublet_surface_) {
    case DoubletSurface::AILERON: return "aileron";
    case DoubletSurface::ELEVATOR: return "elevator";
    case DoubletSurface::RUDDER: return "rudder";
    }
    return "elevator";
}

int StepTestMode::doubletServoIndex() const
{
    switch (doublet_surface_) {
    case DoubletSurface::AILERON: return p_.aileron_servo_index;
    case DoubletSurface::ELEVATOR: return p_.elevator_servo_index;
    case DoubletSurface::RUDDER: return p_.rudder_servo_index;
    }
    return p_.elevator_servo_index;
}

// px4_ros2: la configuración de control (vehicle_control_mode, p. ej.
// flag_control_allocation_enabled) SOLO se envía a PX4 cuando se llama update()
// sobre un tipo de setpoint que está INACTIVO (SetpointBase::onUpdate ->
// ModeBase::activateSetpointType). Marcar un tipo como activo con setActive(true)
// antes de su update() suprime ese envío: PX4 conserva la configuración anterior.
// Con DirectActuators eso dejaba el asignador de control publicando
// actuator_servos a 250 Hz en paralelo con el doublet (intercalado en el ULog).
// Por eso, al cambiar de tipo se marcan ambos inactivos y el siguiente update()
// del tipo elegido publica su configuración.
void StepTestMode::setSetpointType(bool direct_actuators)
{
    const int wanted = direct_actuators ? 1 : 0;
    if (wanted == selected_setpoint_type_) {
        return;
    }
    disableSetpointTypes();
    selected_setpoint_type_ = wanted;
}
// Marca ambos tipos como inactivos: el próximo update() reenvía la configuración.
void StepTestMode::disableSetpointTypes()
{
    if (fw_setpoint_) {
        fw_setpoint_->setActive(false);
    }

    if (direct_actuator_setpoint_) {
        direct_actuator_setpoint_->setActive(false);
    }
    selected_setpoint_type_ = -1;
}

void StepTestMode::onManualControl(
    const px4_msgs::msg::ManualControlSetpoint::SharedPtr msg)
{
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

void StepTestMode::onAirspeedValidated(
    const px4_msgs::msg::AirspeedValidated::SharedPtr msg)
{   // Callback guarda las mediciones de la velocidad 
    const bool ts_ok = acceptPx4Timestamp(msg->timestamp, "airspeed_validated");

    bool valid = false;
    if (std::isfinite(msg->calibrated_airspeed_m_s)) {
        last_airspeed_mps_ = msg->calibrated_airspeed_m_s;
        valid = true;
    }
    if (std::isfinite(msg->indicated_airspeed_m_s)) {
        last_ias_m_s_ = msg->indicated_airspeed_m_s;
    }
    if (std::isfinite(msg->true_airspeed_m_s)) {
        last_tas_m_s_ = msg->true_airspeed_m_s;
    }
    // Solo consideramos fresca la muestra si la velocidad usada para control es válida.
    if (valid) {
        last_airspeed_rx_time_ = node_.now();
        if (ts_ok) {
            last_airspeed_px4_us_ = px4_time_us_;
            // Media exponencial (tau = 2 s) para fijar V0 al activar sin tomar una ráfaga aislada.
            const double dt = airspeed_bg_last_px4_us_ > 0 && px4_time_us_ > airspeed_bg_last_px4_us_ ?
                static_cast<double>(px4_time_us_ - airspeed_bg_last_px4_us_) * 1e-6 : 0.0;
            if (airspeed_bg_last_px4_us_ == 0 || dt > 2.0) {
                airspeed_bg_f_ = last_airspeed_mps_;
            } else if (dt > 0.0) {
                airspeed_bg_f_ += (1.0 - std::exp(-dt / 2.0)) * (last_airspeed_mps_ - airspeed_bg_f_);
            }
            airspeed_bg_last_px4_us_ = px4_time_us_;
        }
    }

    if (airspeed_vector_pub_) {
        geometry_msgs::msg::Vector3Stamped out;
        out.header.stamp = node_.now();
        out.header.frame_id = "airspeed";
        out.vector.x = msg->indicated_airspeed_m_s;
        out.vector.y = msg->calibrated_airspeed_m_s;
        out.vector.z = msg->true_airspeed_m_s;
        airspeed_vector_pub_->publish(out);
    }
}

void StepTestMode::onVehicleAcceleration(
    const px4_msgs::msg::VehicleAcceleration::SharedPtr msg)
{
    // Sin watchdog propio: sólo valida el timestamp y avanza el reloj del ensayo.
    (void)acceptPx4Timestamp(msg->timestamp, "vehicle_acceleration");

    if (std::isfinite(msg->xyz[0])) { last_acceleration_fwd_mps2_ = msg->xyz[0]; }
    if (acceleration_frd_pub_) {
        geometry_msgs::msg::Vector3Stamped out;
        out.header.stamp = node_.now();
        out.header.frame_id = "FRD";
        out.vector.x = msg->xyz[0];
        out.vector.y = msg->xyz[1];
        out.vector.z = msg->xyz[2];
        acceleration_frd_pub_->publish(out);
    }
}

// Funcion para recibir y amacenar el estado de navegacion
void StepTestMode::onVehicleLocalPosition(
    const px4_msgs::msg::VehicleLocalPosition::SharedPtr msg) //callback al tópico, se ejecuta cada ves que ros2 recibe una nueva muestra publicada por PX4
{
    //Tiempo de recepcion ROS
    const auto now = node_.now();

    // -- Recepcion del Topic --
// Cualquier mensaje recibido demuestra que DDS sigue activo
    last_position_message_rx_time_ = now;

    // Reloj monotónico de PX4 en us.
    const bool ts_ok = acceptPx4Timestamp(msg->timestamp, "vehicle_local_position");

    // Validación de posicion horizontal: Posicion horizontal necesaria para el racetrack.
    const bool xy_ok = msg->xy_valid && std::isfinite(msg->x) && std::isfinite(msg->y);

    if (xy_ok) {
        // Guardamos la posición NED proporcionada por PX4
        last_x_m_ = msg->x;
        last_y_m_ = msg->y;
        local_position_valid_ = true; //validación de posición
        // Ultima muestra horizontal util.
        last_position_rx_time_ = now;
    }
    else {
        // Evitamos colocar local_position_valid = false
        // El watchdog decide si la pérdida es sotenida
        RCLCPP_WARN_THROTTLE( //Limitamos la cantidad de mensajes
            node_.get_logger(), *node_.get_clock(), 1000,
            "VehicleLocalPosition XY no valido | xy_valid=%d | x=%.2f y=%.2f",
            static_cast<int>(msg->xy_valid), msg->x, msg->y);
    }

    // Altitud Independiente
    if (msg->z_valid && std::isfinite(msg->z)) {
        last_altitude_m_ = -msg->z;
    }

    // Velocidades NED independientes
    if (std::isfinite(msg->vx)) {
        last_vx_m_s_ = msg->vx;
    }

    if (std::isfinite(msg->vy)) {
        last_vy_m_s_ = msg->vy;
    }

    if (std::isfinite(msg->vz)) {
        last_vz_m_s_ = msg->vz;
    }

    // Heading independiente.
    // Solo se usa para control cuando PX4 indica que el heading es confiable.
    if (msg->heading_good_for_control && std::isfinite(msg->heading)) {
        last_heading_rad_ = msg->heading; // valor en radianes
        heading_valid_ = true;
        if (ts_ok) {
            last_heading_px4_us_ = px4_time_us_;
        }
    }

    //Publicacion velocidad NED
    if (velocity_ned_pub_ && msg->v_xy_valid && msg->v_z_valid && std::isfinite(msg->vx) && std::isfinite(msg->vy) && std::isfinite(msg->vz)) {
        geometry_msgs::msg::Vector3Stamped out; // Creacion mensaje ROS de tres componentes
        out.header.stamp = now;
        out.header.frame_id = "NED";

        out.vector.x = msg->vx; // Copiamos V_N
        out.vector.y = msg->vy; // V_E
        out.vector.z = msg->vz; // V_D
        velocity_ned_pub_->publish(out);
    }


    // Publicacion Posicion NED
    if (position_ned_pub_ && xy_ok && msg->z_valid && std::isfinite(msg->z)) {
        geometry_msgs::msg::Vector3Stamped out;
        out.header.stamp = now;
        out.header.frame_id = "NED";
        // Publicacion posicion NED completa
        out.vector.x = msg->x;
        out.vector.y = msg->y;
        out.vector.z = msg->z;
        position_ned_pub_->publish(out);
    }

    //Publicacion Heading
    if (heading_pub_ && msg->heading_good_for_control && std::isfinite(msg->heading)) {
        // Publicacion para visualizacion y almacenamiento desde ROS 2
        std_msgs::msg::Float32 out;
        out.data = msg->heading;
        heading_pub_->publish(out);
    }
}

void StepTestMode::onVehicleAngularVelocity(
    const px4_msgs::msg::VehicleAngularVelocity::SharedPtr msg)
{
    const bool ts_ok = acceptPx4Timestamp(msg->timestamp, "vehicle_angular_velocity");

    const bool rates_valid =
        std::isfinite(msg->xyz[0]) &&
        std::isfinite(msg->xyz[1]) &&
        std::isfinite(msg->xyz[2]);
    if (rates_valid) {
        last_roll_rate_rad_s_ = msg->xyz[0];
        last_pitch_rate_rad_s_ = msg->xyz[1];
        last_yaw_rate_rad_s_ = msg->xyz[2];
        last_angular_velocity_rx_time_ = node_.now();
        if (ts_ok) {
            last_rates_px4_us_ = px4_time_us_;
        }
    }

    if (std::isfinite(msg->xyz_derivative[0])) { last_roll_accel_rad_s2_ = msg->xyz_derivative[0]; }
    if (std::isfinite(msg->xyz_derivative[1])) { last_pitch_accel_rad_s2_ = msg->xyz_derivative[1]; }
    if (std::isfinite(msg->xyz_derivative[2])) { last_yaw_accel_rad_s2_ = msg->xyz_derivative[2]; }

    if (angular_velocity_frd_pub_) {
        geometry_msgs::msg::Vector3Stamped out;
        out.header.stamp = node_.now();
        out.header.frame_id = "FRD";
        out.vector.x = msg->xyz[0];
        out.vector.y = msg->xyz[1];
        out.vector.z = msg->xyz[2];
        angular_velocity_frd_pub_->publish(out);
    }

    if (angular_acceleration_frd_pub_) {
        geometry_msgs::msg::Vector3Stamped out;
        out.header.stamp = node_.now();
        out.header.frame_id = "FRD";
        out.vector.x = msg->xyz_derivative[0];
        out.vector.y = msg->xyz_derivative[1];
        out.vector.z = msg->xyz_derivative[2];
        angular_acceleration_frd_pub_->publish(out);
    }
}

void StepTestMode::onVehicleAttitude(
    const px4_msgs::msg::VehicleAttitude::SharedPtr msg)
{
    const bool ts_ok = acceptPx4Timestamp(msg->timestamp, "vehicle_attitude");

    const bool quaternion_valid =
        std::isfinite(msg->q[0]) &&
        std::isfinite(msg->q[1]) &&
        std::isfinite(msg->q[2]) &&
        std::isfinite(msg->q[3]);

    if (!quaternion_valid) {
        RCLCPP_WARN_THROTTLE(node_.get_logger(), *node_.get_clock(), 1000,
            "VehicleAttitude recibido con cuaternion invalido.");
        return;
    }
    // Mantiene vivo el watchdog.
    last_attitude_rx_time_ = node_.now();
    if (ts_ok) {
        last_attitude_px4_us_ = px4_time_us_;
    }

    const double w = msg->q[0];
    const double x = msg->q[1];
    const double y = msg->q[2];
    const double z = msg->q[3];

    const double sinr_cosp = 2.0 * (w * x + y * z);
    const double cosr_cosp = 1.0 - 2.0 * (x * x + y * y);
    const double roll = std::atan2(sinr_cosp, cosr_cosp);

    const double sinp = 2.0 * (w * y - z * x);
    const double pitch = std::asin(std::clamp(sinp, -1.0, 1.0));

    const double siny_cosp = 2.0 * (w * z + x * y);
    const double cosy_cosp = 1.0 - 2.0 * (y * y + z * z);
    const double yaw = std::atan2(siny_cosp, cosy_cosp);

    last_roll_rad_ = static_cast<float>(roll);
    last_pitch_rad_ = static_cast<float>(pitch);
    last_yaw_rad_ = static_cast<float>(yaw);

    if (attitude_euler_pub_) {
        geometry_msgs::msg::Vector3Stamped out;
        out.header.stamp = node_.now();
        out.header.frame_id = "NED_FRD_euler";
        out.vector.x = roll;
        out.vector.y = pitch;
        out.vector.z = yaw;
        attitude_euler_pub_->publish(out);
    }
}

void StepTestMode::onActuatorServos(
    const px4_msgs::msg::ActuatorServos::SharedPtr msg)
{
    const bool ts_ok = acceptPx4Timestamp(msg->timestamp, "actuator_servos");

    const size_t n = std::min(
        last_servo_commands_.size(), static_cast<size_t>(px4_msgs::msg::ActuatorServos::NUM_CONTROLS));

    bool any_valid = false;
    for (size_t i = 0; i < n; ++i) {
        last_servo_commands_[i] = msg->control[i];
        any_valid = any_valid || std::isfinite(msg->control[i]);
    }
    actuator_servos_valid_ = any_valid;
    if (any_valid) {
        last_actuator_rx_time_ = node_.now();
        if (ts_ok) {
            last_actuator_servos_px4_us_ = px4_time_us_;
        }
    }
}

void StepTestMode::onActuatorMotors(
    const px4_msgs::msg::ActuatorMotors::SharedPtr msg)
{
    const bool ts_ok = acceptPx4Timestamp(msg->timestamp, "actuator_motors");

    const size_t n = std::min(
        last_motor_commands_.size(), static_cast<size_t>(px4_msgs::msg::ActuatorMotors::NUM_CONTROLS));

    bool any_valid = false;
    for (size_t i = 0; i < n; ++i) {
        last_motor_commands_[i] = msg->control[i];
        any_valid = any_valid || std::isfinite(msg->control[i]);
    }
    actuator_motors_valid_ = any_valid;
    if (any_valid) {
        last_motor_rx_time_ = node_.now();
        if (ts_ok) {
            last_actuator_motors_px4_us_ = px4_time_us_;
        }
    }
}

void StepTestMode::onVehicleStatus(
    const px4_msgs::msg::VehicleStatus::SharedPtr msg)
{
    if (acceptPx4Timestamp(msg->timestamp, "vehicle_status")) {
        // Última muestra válida de VehicleStatus.
        last_vehicle_status_px4_us_ = px4_time_us_;
    }
    current_nav_state_.store(msg->nav_state);
    // Estado de armado.
    current_arming_state_.store(msg->arming_state);
    // Tipo actual de vehículo.
    current_vehicle_type_.store(msg->vehicle_type);
    // Estado de failsafe.
    current_failsafe_.store(msg->failsafe);
    // Motivo de salida del modo: el primer VehicleStatus tras la desactivación dice a qué modo
    // pasó PX4 y si fue por failsafe.
    if (exit_report_pending_.exchange(false)) {
        const char* motivo =
            (exit_state_ == StepState::HANDOFF_HOLD || exit_state_ == StepState::COMPLETE) ?
                "fin del ensayo / handoff del nodo" :
            msg->failsafe ? "retirado por PX4 (failsafe)" :
                "cambio de modo desde RC o QGC";
        if (msg->failsafe) {
            RCLCPP_WARN(node_.get_logger(),
                "Motivo de salida de StepTest: %s | PX4 nav_state=%u (%s), failsafe=1, estado del ensayo: %s",
                motivo, msg->nav_state, navStateName(msg->nav_state), stateName(exit_state_));
        } else {
            RCLCPP_INFO(node_.get_logger(),
                "Motivo de salida de StepTest: %s | PX4 nav_state=%u (%s), failsafe=0, estado del ensayo: %s",
                motivo, msg->nav_state, navStateName(msg->nav_state), stateName(exit_state_));
        }
    }
    // Confirmacion de que el mensaje fue recibido
    vehicle_status_received_.store(true);
}
// Validación de la aceptación de PX4 ante la petición al cambio de modo a HOLD
void StepTestMode::onVehicleCommandAck(
    const px4_msgs::msg::VehicleCommandAck::SharedPtr msg)
{
     if (!hold_request_pending_.load()) {
        return;
    }
    // Solo nos interesa el ACK correspondiente a nuestra solicitud de cambio de nav_state.
    if (msg->command != px4_msgs::msg::VehicleCommand::VEHICLE_CMD_SET_NAV_STATE)
    {
        return;
    }

    hold_ack_result_.store(msg->result);
    hold_ack_received_.store(true);

    switch (msg->result) {
    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_ACCEPTED:
        RCLCPP_INFO(
            node_.get_logger(),
            "PX4 acepto solicitud HOLD; esperando confirmacion mediante VehicleStatus.");
        break;

    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_IN_PROGRESS:
        RCLCPP_INFO(
            node_.get_logger(),
            "Cambio hacia HOLD en progreso.");
        break;

    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_TEMPORARILY_REJECTED:
        RCLCPP_WARN(
            node_.get_logger(),
            "PX4 rechazo temporalmente HOLD; se reintentara.");
        break;

    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_DENIED:
    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_UNSUPPORTED:
    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_FAILED:
    case px4_msgs::msg::VehicleCommandAck::
        VEHICLE_CMD_RESULT_CANCELLED:
        RCLCPP_ERROR(
            node_.get_logger(),
            "PX4 rechazo HOLD de forma no recuperable. result=%u",
            static_cast<unsigned>(msg->result));
        hold_command_hard_rejected_ = true;
        break;

    default:
        RCLCPP_WARN(
            node_.get_logger(),
            "ACK desconocido para HOLD: result=%u",
            static_cast<unsigned>(msg->result));
        break;
    }
}

void StepTestMode::abortTest(
    const std::string& reason)
{
    if (state_ == StepState::COMPLETE || state_ == StepState::INACTIVE || state_ == StepState::HANDOFF_HOLD)
    {
        return;
    }

    RCLCPP_ERROR(
        node_.get_logger(),
        "STEPTEST ABORTADO: %s",
        reason.c_str());

    // Nunca conservar un baseline de actuadores después de abandonar una excitacion.
    doublet_baseline_captured_ = false;

        // PX4 YA ESTA EN FAILSAFE
    // En este caso StepTest NO intenta imponer HOLD. Se retira inmediatamente DirectActuators y se devuelve toda la autoridad al sistema de seguridad de PX4.
    if (current_failsafe_.load()) {

        RCLCPP_ERROR(
            node_.get_logger(),
            "PX4 reporta FAILSAFE: StepTest cede completamente el control y NO solicita HOLD.");
        hold_request_pending_.store(false);
        disableSetpointTypes();
        changeState(StepState::COMPLETE);
        return;
    }

        // ABORTO NORMAL
    // Fuera de un failsafe, dejamos DirectActuators inmediatamente y mantenemos control FW mientras transferimos el avion hacia HOLD.
    setSetpointType(false);
    hold_ack_received_.store(false);
    hold_ack_result_.store(255);
    hold_request_pending_.store(true);
    hold_command_hard_rejected_ = false;
    handoff_start_px4_us_ = px4_time_us_;
    changeState(StepState::HANDOFF_HOLD);
    requestHoldMode();
    last_hold_request_px4_us_ = px4_time_us_;
}

bool StepTestMode::envelopeViolated(std::string& reason)
{
    constexpr double kRadToDeg = 57.29577951308232;
    const double roll_deg = std::abs(static_cast<double>(last_roll_rad_)) * kRadToDeg;
    const double pitch_deg = std::abs(static_cast<double>(last_pitch_rad_)) * kRadToDeg;
    char buf[128];
    std::string why;
    if (p_.envelope_min_airspeed_mps > 0.0 && last_airspeed_mps_ < p_.envelope_min_airspeed_mps) {
        std::snprintf(buf, sizeof(buf), "CAS %.1f m/s < %.1f m/s",
            static_cast<double>(last_airspeed_mps_), p_.envelope_min_airspeed_mps);
        why = buf;
    } else if (p_.envelope_max_roll_deg > 0.0 && roll_deg > p_.envelope_max_roll_deg) {
        std::snprintf(buf, sizeof(buf), "|alabeo| %.0f deg > %.0f deg", roll_deg, p_.envelope_max_roll_deg);
        why = buf;
    } else if (p_.envelope_max_pitch_deg > 0.0 && pitch_deg > p_.envelope_max_pitch_deg) {
        std::snprintf(buf, sizeof(buf), "|cabeceo| %.0f deg > %.0f deg", pitch_deg, p_.envelope_max_pitch_deg);
        why = buf;
    }

    if (why.empty()) {
        envelope_violation_start_ = rclcpp::Time(0, 0, node_.get_clock()->get_clock_type());
        return false;
    }
    // Reloj del nodo: los escalones del timesync de PX4 no deben acortar la persistencia.
    const auto now = node_.now();
    if (envelope_violation_start_.nanoseconds() == 0) {
        envelope_violation_start_ = now;
    }
    const double held_s = (now - envelope_violation_start_).seconds();
    if (held_s < p_.envelope_violation_time_s) {
        return false;
    }
    std::snprintf(buf, sizeof(buf), " durante %.1f s", held_s);
    reason = why + buf;
    envelope_violation_start_ = rclcpp::Time(0, 0, node_.get_clock()->get_clock_type());
    return true;
}

bool StepTestMode::triggerFired()
{
    if (p_.trigger_source == "time") {
        return phaseElapsedPx4() >= p_.settle_duration_s;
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

    RCLCPP_WARN_ONCE(
        node_.get_logger(),
        "trigger_source '%s' desconocido; se usa 'time'.",
        p_.trigger_source.c_str());
    return phaseElapsedPx4() >= p_.settle_duration_s;
}
//VehicleCommandAck
void StepTestMode::resetTrigger()
{
    service_trigger_ = false;

    if (node_.get_parameter("trigger_step").as_bool()) {
        node_.set_parameter(rclcpp::Parameter("trigger_step", false));
    }
}

void StepTestMode::initializeTrajectory()
{
    if (!local_position_valid_) {
        trajectory_initialized_ = false;
        RCLCPP_ERROR(
            node_.get_logger(),
            "StepTest requiere VehicleLocalPosition valida al activar.");
        return;
    }

    // El heading inicial define la rotacion del marco local del ensayo.
    // Debe ser valido para control y reciente segun el reloj monotónico de PX4.
    if (!heading_valid_ ||
        px4AgeSeconds(last_heading_px4_us_) > p_.heading_timeout_s) {
        trajectory_initialized_ = false;
        RCLCPP_ERROR(
            node_.get_logger(),
            "StepTest requiere heading valido, confiable y reciente al activar.");
        return;
    }

    trajectory_origin_x_m_ = last_x_m_;
    trajectory_origin_y_m_ = last_y_m_;
    trajectory_heading_rad_ = last_heading_rad_;

    turn_radius_eff_m_ = p_.oval_turn_radius_m;
    if (turn_radius_eff_m_ <= 0.0) {
        RCLCPP_ERROR(node_.get_logger(), "oval_turn_radius_m debe ser > 0.");
        trajectory_initialized_ = false;
        return;
    }

    // Para la prueba de superficie, la distancia de la recta se dimensiona
    // con la velocidad base y con una holgura explícita. El doublet no depende
    // de la velocidad de la aeronave para definir su duración.
    if (p_.auto_size_oval_straight || p_.oval_straight_length_m <= 0.0) {
        const double v0 = std::max(5.0, p_.airspeed_baseline_mps);
        const double v1 = std::max(v0, p_.airspeed_baseline_mps +
            std::abs(p_.airspeed_step_amplitude_mps));
        const double first_duration =
            p_.step_variable == StepVariable::SURFACE_DOUBLET ?
            activeExcitationDuration() : p_.step_duration_s;
        const double d1 = v1 * (std::max(0.0, p_.settle_duration_s) + first_duration);
        const double d2 = v1 * (std::max(0.0, p_.cruise_between_steps_s) +
            (p_.step_variable == StepVariable::SURFACE_DOUBLET ?
                activeExcitationDuration() : p_.step_duration_s));

        straight_length_eff_m_ = std::max(d1, d2) + std::max(0.0, p_.oval_length_margin_m);
    }
    else {
        straight_length_eff_m_ = p_.oval_straight_length_m;
    }

    if (straight_length_eff_m_ < 20.0) {
        RCLCPP_ERROR(node_.get_logger(), "Recta efectiva demasiado corta: %.1f m", straight_length_eff_m_);
        trajectory_initialized_ = false;
        return;
    }

    trajectory_initialized_ = true;
    RCLCPP_INFO(
        node_.get_logger(),
        "Trayectoria congelada | origen=(%.1f,%.1f) heading=%.1f deg recta=%.1f m radio=%.1f m",
        trajectory_origin_x_m_, trajectory_origin_y_m_,
        trajectory_heading_rad_ * 180.0 / kPi, straight_length_eff_m_, turn_radius_eff_m_);
}

double StepTestMode::wrapPi(double angle)
{
    while (angle > kPi) { angle -= 2.0 * kPi; }
    while (angle < -kPi) { angle += 2.0 * kPi; }
    return angle;
}

double StepTestMode::localCourseToNed(double tx_local, double ty_local) const
{
    const double c = std::cos(trajectory_heading_rad_);
    const double s = std::sin(trajectory_heading_rad_);
    const double tx_ned = c * tx_local - s * ty_local;
    const double ty_ned = s * tx_local + c * ty_local;
    return wrapPi(std::atan2(ty_ned, tx_ned));
}

StepTestMode::PathPoint StepTestMode::computePathGuidance(
    double x_local, double y_local) const
{
    const double L = straight_length_eff_m_;
    const double R = turn_radius_eff_m_;

    PathPoint best;
    double best_d2 = std::numeric_limits<double>::infinity();

    auto consider = [&](const PathPoint& candidate) {
        const double dx = candidate.x - x_local;
        const double dy = candidate.y - y_local;
        const double d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best = candidate;
        }
        };

    // 1) recta inferior
    {
        PathPoint q;
        q.x = std::clamp(x_local, 0.0, L);
        q.y = 0.0;
        q.tangent_x = 1.0;
        q.tangent_y = 0.0;
        q.segment = 1;
        consider(q);
    }

    // 2) semicirculo derecho
    {
        const double cx = L;
        const double cy = R;
        const double angle = std::atan2(y_local - cy, x_local - cx);
        const double theta = std::clamp(angle, -kHalfPi, kHalfPi);
        PathPoint q;
        q.x = cx + R * std::cos(theta);
        q.y = cy + R * std::sin(theta);
        q.tangent_x = -std::sin(theta);
        q.tangent_y = std::cos(theta);
        q.in_turn = true;
        q.segment = 2;
        consider(q);
    }

    // 3) recta superior
    {
        PathPoint q;
        q.x = std::clamp(x_local, 0.0, L);
        q.y = 2.0 * R;
        q.tangent_x = -1.0;
        q.tangent_y = 0.0;
        q.segment = 3;
        consider(q);
    }

    // 4) semicirculo izquierdo. Parametrizacion: +pi/2 -> +3pi/2.
    {
        const double cx = 0.0;
        const double cy = R;
        double theta = std::atan2(y_local - cy, x_local - cx);
        if (theta < kHalfPi) { theta += 2.0 * kPi; }
        theta = std::clamp(theta, kHalfPi, 3.0 * kHalfPi);

        PathPoint q;
        q.x = cx + R * std::cos(theta);
        q.y = cy + R * std::sin(theta);
        q.tangent_x = -std::sin(theta);
        q.tangent_y = std::cos(theta);
        q.in_turn = true;
        q.segment = 4;
        consider(q);
    }

    double ex = best.x - x_local;
    double ey = best.y - y_local;
    const double correction_scale =
        p_.path_correction_gain / std::max(1.0, p_.path_lookahead_m);
    double tx = best.tangent_x + correction_scale * ex;
    double ty = best.tangent_y + correction_scale * ey;
    const double norm = std::hypot(tx, ty);
    if (norm > 1e-6) {
        tx /= norm;
        ty /= norm;
    }
    best.tangent_x = tx;
    best.tangent_y = ty;

    if (best.in_turn && p_.use_turn_lateral_accel_ff) {
        const double v = std::max(5.0, p_.airspeed_baseline_mps);
        const double ay = (v * v) / R;
        //const double sign = (best.segment == 2) ? 1.0 : -1.0;
        best.lateral_accel =
            /* sign */ std::min(ay, std::max(0.0, p_.max_turn_lateral_accel_mps2));
    }
    return best;
}

bool StepTestMode::firstTurnComplete(double x_local, double y_local) const
{
    const double tol = std::max(1.0, p_.turn_completion_tolerance_m);
    return x_local >= straight_length_eff_m_ - tol &&
        y_local >= 2.0 * turn_radius_eff_m_ - tol;
}

bool StepTestMode::secondTurnComplete(double x_local, double y_local) const
{
    return std::hypot(x_local, y_local) <=
        std::max(1.0, p_.turn_completion_tolerance_m);
}

bool StepTestMode::isReadyForStep(
    double x_local, double y_local, int expected_segment) const
{
    if (!trajectory_initialized_ || !local_position_valid_) { return false; }

    const PathPoint g = computePathGuidance(x_local, y_local);
    if (g.segment != expected_segment || g.in_turn) { return false; }

    const double lateral_error = std::abs(y_local - (expected_segment == 1 ? 0.0 : 2.0 * turn_radius_eff_m_));
    if (lateral_error > 10.0) { return false; }

    // Evita iniciar una excitacion demasiado cerca del siguiente giro.
    const double remaining = expected_segment == 1 ?
        straight_length_eff_m_ - x_local : x_local;
    const double required = std::max(10.0, static_cast<double>(last_airspeed_mps_)) * activeExcitationDuration();
    return remaining > required + 10.0;
}

void StepTestMode::resetTrimFilter()
{
    trim_filter_init_ = false;
    trim_filter_last_px4_us_ = 0;
    trim_eval_count_ = 0;
    trim_fail_counts_.fill(0);
    trim_log_last_px4_us_ = 0;
    trim_wait_start_px4_us_ = 0;
}

// Cada 5 s mientras se espera el trim: valores filtrados y criterios que fallan en este momento.
void StepTestMode::logTrimProgress(
    bool ok_v, bool ok_p, bool ok_q, bool ok_r, bool ok_roll, bool ok_spike)
{
    if (trim_wait_start_px4_us_ == 0) {
        trim_wait_start_px4_us_ = px4_time_us_;
        trim_log_last_px4_us_ = px4_time_us_;
        return;
    }
    if (px4_time_us_ < trim_log_last_px4_us_ + 5000000ULL) {
        return;
    }
    trim_log_last_px4_us_ = px4_time_us_;
    std::string fallan;
    if (!ok_v) { fallan += " V"; }
    if (!ok_p) { fallan += " p"; }
    if (!ok_q) { fallan += " q"; }
    if (!ok_r) { fallan += " r"; }
    if (!ok_roll) { fallan += " phi"; }
    if (!ok_spike) { fallan += " picos"; }
    RCLCPP_INFO(node_.get_logger(),
        "Esperando trim (%.0f s): V=%.1f m/s (V0 %.1f, tol %.1f) |p|=%.3f |q|=%.3f |r|=%.3f "
        "|phi|=%.1f deg | fallan:%s",
        static_cast<double>(px4_time_us_ - trim_wait_start_px4_us_) * 1e-6,
        trim_v_f_, p_.airspeed_baseline_mps, p_.trim_airspeed_tolerance_mps,
        std::abs(trim_p_f_), std::abs(trim_q_f_), std::abs(trim_r_f_),
        std::abs(trim_roll_f_) * 180.0 / kPi, fallan.empty() ? " ninguno" : fallan.c_str());
}

const char* StepTestMode::navStateName(uint8_t nav_state)
{
    switch (nav_state) {
    case 0: return "MANUAL";
    case 1: return "ALTCTL";
    case 2: return "POSCTL";
    case 3: return "AUTO_MISSION";
    case 4: return "AUTO_LOITER";
    case 5: return "AUTO_RTL";
    case 10: return "ACRO";
    case 12: return "DESCEND";
    case 13: return "TERMINATION";
    case 14: return "OFFBOARD";
    case 15: return "STAB";
    case 17: return "AUTO_TAKEOFF";
    case 18: return "AUTO_LAND";
    default: return nav_state >= 23 && nav_state <= 30 ? "EXTERNAL" : "OTRO";
    }
}

void StepTestMode::logTrimSummary(const char* context, bool failed) const
{
    const double n = std::max<uint32_t>(1, trim_eval_count_);
    const double pct[6] = {
        100.0 * trim_fail_counts_[0] / n, 100.0 * trim_fail_counts_[1] / n,
        100.0 * trim_fail_counts_[2] / n, 100.0 * trim_fail_counts_[3] / n,
        100.0 * trim_fail_counts_[4] / n, 100.0 * trim_fail_counts_[5] / n };
    const char* fmt =
        "%s | trim filtrado (tau=%.2f s): |V-Vref|=%.2f m/s (tol %.2f, falla %.0f%%), "
        "|p|=%.3f (tol %.3f, %.0f%%), |q|=%.3f (tol %.3f, %.0f%%), |r|=%.3f (tol %.3f, %.0f%%), "
        "|phi|=%.1f deg (tol %.1f, %.0f%%), picos %.0f%% | %u evaluaciones";
    const double v_err = std::abs(trim_v_f_ - p_.airspeed_baseline_mps);
    if (failed) {
        RCLCPP_ERROR(node_.get_logger(), fmt, context, p_.trim_filter_tau_s,
            v_err, p_.trim_airspeed_tolerance_mps, pct[0],
            std::abs(trim_p_f_), p_.trim_roll_rate_tolerance_rad_s, pct[1],
            std::abs(trim_q_f_), p_.trim_pitch_rate_tolerance_rad_s, pct[2],
            std::abs(trim_r_f_), p_.trim_yaw_rate_tolerance_rad_s, pct[3],
            std::abs(trim_roll_f_) * 180.0 / kPi, p_.trim_roll_tolerance_deg, pct[4],
            pct[5], trim_eval_count_);
    } else {
        RCLCPP_INFO(node_.get_logger(), fmt, context, p_.trim_filter_tau_s,
            v_err, p_.trim_airspeed_tolerance_mps, pct[0],
            std::abs(trim_p_f_), p_.trim_roll_rate_tolerance_rad_s, pct[1],
            std::abs(trim_q_f_), p_.trim_pitch_rate_tolerance_rad_s, pct[2],
            std::abs(trim_r_f_), p_.trim_yaw_rate_tolerance_rad_s, pct[3],
            std::abs(trim_roll_f_) * 180.0 / kPi, p_.trim_roll_tolerance_deg, pct[4],
            pct[5], trim_eval_count_);
    }
}

bool StepTestMode::trimReadyForStep(
    double x_local, double y_local, int expected_segment)
{
    // Primero debe estar geometricamente preparado.
    if (!isReadyForStep(x_local, y_local, expected_segment)) {
        trim_stable_start_px4_us_ = 0;
        trim_filter_init_ = false;
        return false;
    }

    // Muestras instantaneas mas recientes.
    const double v = static_cast<double>(last_airspeed_mps_);
    const double p = static_cast<double>(last_roll_rate_rad_s_);
    const double q = static_cast<double>(last_pitch_rate_rad_s_);
    const double r = static_cast<double>(last_yaw_rate_rad_s_);
    const double roll = static_cast<double>(last_roll_rad_);

    // Media exponencial: x_f += a (x - x_f), a = 1 - exp(-dt/tau), dt en reloj PX4.
    // Tras una pausa larga (> 1 s sin evaluar) o al comenzar, se inicializa con la muestra.
    const double dt = (trim_filter_init_ && px4_time_us_ > trim_filter_last_px4_us_) ?
        static_cast<double>(px4_time_us_ - trim_filter_last_px4_us_) * 1e-6 : 0.0;
    if (!trim_filter_init_ || dt > 1.0) {
        trim_v_f_ = v;
        trim_p_f_ = p;
        trim_q_f_ = q;
        trim_r_f_ = r;
        trim_roll_f_ = roll;
        trim_filter_init_ = true;
    }
    else if (dt > 0.0) {
        const double a = p_.trim_filter_tau_s > 0.0 ?
            1.0 - std::exp(-dt / p_.trim_filter_tau_s) : 1.0;
        trim_v_f_ += a * (v - trim_v_f_);
        trim_p_f_ += a * (p - trim_p_f_);
        trim_q_f_ += a * (q - trim_q_f_);
        trim_r_f_ += a * (r - trim_r_f_);
        trim_roll_f_ += a * (roll - trim_roll_f_);
    }
    trim_filter_last_px4_us_ = px4_time_us_;

    const double roll_limit_rad = p_.trim_roll_tolerance_deg * kPi / 180.0;
    const double k = p_.trim_rate_spike_factor;

    const bool ok_v = std::abs(trim_v_f_ - p_.airspeed_baseline_mps) <= p_.trim_airspeed_tolerance_mps;
    const bool ok_p = std::abs(trim_p_f_) <= p_.trim_roll_rate_tolerance_rad_s;
    const bool ok_q = std::abs(trim_q_f_) <= p_.trim_pitch_rate_tolerance_rad_s;
    const bool ok_r = std::abs(trim_r_f_) <= p_.trim_yaw_rate_tolerance_rad_s;
    const bool ok_roll = std::abs(trim_roll_f_) <= roll_limit_rad;
    // Guarda contra picos: una rafaga aislada grande sigue reiniciando el conteo.
    const bool ok_spike = k <= 0.0 || (
        std::abs(p) <= k * p_.trim_roll_rate_tolerance_rad_s &&
        std::abs(q) <= k * p_.trim_pitch_rate_tolerance_rad_s &&
        std::abs(r) <= k * p_.trim_yaw_rate_tolerance_rad_s);

    ++trim_eval_count_;
    if (!ok_v) { ++trim_fail_counts_[0]; }
    if (!ok_p) { ++trim_fail_counts_[1]; }
    if (!ok_q) { ++trim_fail_counts_[2]; }
    if (!ok_r) { ++trim_fail_counts_[3]; }
    if (!ok_roll) { ++trim_fail_counts_[4]; }
    if (!ok_spike) { ++trim_fail_counts_[5]; }

    const bool stable = ok_v && ok_p && ok_q && ok_r && ok_roll && ok_spike;
    logTrimProgress(ok_v, ok_p, ok_q, ok_r, ok_roll, ok_spike);

    // Si cualquier condicion deja de cumplirse,
    // empieza nuevamente el conteo de estabilidad.
    if (!stable) {
        trim_stable_start_px4_us_ = 0;
        return false;
    }

    // Primera muestra estable.
    if (trim_stable_start_px4_us_ == 0) {
        trim_stable_start_px4_us_ =
            px4_time_us_;

        return false;
    }

    if (px4_time_us_ < trim_stable_start_px4_us_) {
        trim_stable_start_px4_us_ = 0;
        return false;
    }

    const double stable_time_s =
        static_cast<double>(px4_time_us_ - trim_stable_start_px4_us_) * 1e-6;

    return stable_time_s >= p_.trim_hold_duration_s;
}

double StepTestMode::activeExcitationDuration() const
{
    if (p_.step_variable == StepVariable::SURFACE_DOUBLET) {
        return 2.0 * std::max(0.05, p_.surface_doublet_half_duration_s) +
            std::max(0.0, p_.surface_doublet_recovery_s);
    }
    return std::max(0.1, p_.step_duration_s);
}

double StepTestMode::phaseElapsedPx4() const
{
    if (px4_time_us_ == 0 ||
        phase_start_px4_us_ == 0 ||
        px4_time_us_ < phase_start_px4_us_) {
        return 0.0;
    }

    return static_cast<double>(
        px4_time_us_ - phase_start_px4_us_) * 1e-6;
}

double StepTestMode::testElapsedPx4() const
{
    if (px4_time_us_ == 0 ||
        test_start_px4_us_ == 0 ||
        px4_time_us_ < test_start_px4_us_) {
        return 0.0;
    }

    return static_cast<double>(
        px4_time_us_ - test_start_px4_us_) * 1e-6;
}

double StepTestMode::px4AgeSeconds(uint64_t sample_timestamp_us) const
{
    if (sample_timestamp_us == 0 || px4_time_us_ == 0) {
        return std::numeric_limits<double>::infinity();
    }

    // Ambas marcas son del reloj del nodo (ver acceptPx4Timestamp): la edad es el
    // tiempo desde la última muestra aceptada del tópico.
    if (sample_timestamp_us >= px4_time_us_) {
        return 0.0;
    }

    return static_cast<double>(
        px4_time_us_ - sample_timestamp_us) * 1e-6;
}

bool StepTestMode::acceptPx4Timestamp(uint64_t timestamp_us, const char* source)
{
    // Reloj del ensayo = reloj del nodo (tiempo simulado con use_sim_time en SITL,
    // tiempo del sistema en hardware), NO el timestamp de PX4.
    //
    // El timestamp que llega por uXRCE-DDS es tiempo PX4 traducido por el timesync,
    // cuyo offset se corrige a escalones: en SITL se midieron saltos simultáneos de
    // +1.25 s en todos los tópicos sin ningún hueco en la recepción. Con el reloj PX4
    // como referencia, el escalón envejecía de golpe al tópico más lento (airspeed,
    // timeout 1 s) y abortaba el ensayo, y además adelantaba los cronómetros de fase
    // (podía recortar un pulso del doublet).
    //
    // El timestamp PX4 sólo se usa para descartar muestras de otra base de tiempo:
    // se sigue el offset (reloj del nodo - timestamp) y se rechaza la muestra si se
    // desvía más de kMaxTimestampJumpS.
    if (timestamp_us == 0) {
        return false;
    }

    const uint64_t now_us = static_cast<uint64_t>(node_.now().nanoseconds() / 1000);
    if (now_us == 0) {
        return false;  // use_sim_time sin /clock todavía
    }
    const double offset_s =
        (static_cast<double>(now_us) - static_cast<double>(timestamp_us)) * 1e-6;

    // Primera muestra: define el offset.
    if (!px4_ts_offset_init_) {
        px4_ts_offset_s_ = offset_s;
        px4_ts_offset_init_ = true;
        px4_time_rejects_ = 0;
        px4_time_us_ = std::max(px4_time_us_, now_us);
        return true;
    }

    const double jump_s = px4_ts_offset_s_ - offset_s;  // > 0: timestamp adelantado

    if (std::abs(jump_s) <= kMaxTimestampJumpS) {
        px4_ts_offset_s_ += kTimestampOffsetGain * (offset_s - px4_ts_offset_s_);
        px4_time_us_ = std::max(px4_time_us_, now_us);
        px4_time_rejects_ = 0;
        return true;
    }

    // Escalón del timesync: la muestra es válida (edades y cronómetros usan el reloj del nodo).
    if (std::abs(jump_s) < kMaxTimesyncStepS) {
        RCLCPP_INFO_THROTTLE(
            node_.get_logger(), *node_.get_clock(), 5000,
            "Escalon del timesync de %.2f s en %s: offset resincronizado.", jump_s, source);
        px4_ts_offset_s_ = offset_s;
        px4_time_us_ = std::max(px4_time_us_, now_us);
        px4_time_rejects_ = 0;
        return true;
    }

    // Timestamp en otra base de tiempo: la muestra no cuenta para los watchdogs.
    ++px4_time_rejects_;
    RCLCPP_WARN_THROTTLE(
        node_.get_logger(), *node_.get_clock(), 1000,
        "Timestamp PX4 incoherente en %s (salto de %.3f s): muestra descartada para watchdogs.",
        source, jump_s);

    if (px4_time_rejects_ < kTimestampRebaseSamples) {
        return false;
    }

    // Cambio sostenido de base de tiempo (reinicio de PX4, timesync re-convergido):
    // se adopta el nuevo offset. Las edades de los watchdogs usan el reloj del nodo,
    // así que no hace falta invalidarlas.
    RCLCPP_WARN(
        node_.get_logger(),
        "Base de tiempo PX4 cambio de forma sostenida (%s): se adopta el nuevo offset.",
        source);
    px4_ts_offset_s_ = offset_s;
    px4_time_rejects_ = 0;
    px4_time_us_ = std::max(px4_time_us_, now_us);
    return true;
}

void StepTestMode::changeState(
    StepState new_state)
{
    if (state_ == new_state) {
        return;
    }

    const StepState old_state = state_;

    state_ = new_state;

    // Fuera de la excitación el Δ del doublet es 0 (si no, la telemetría se queda en -A).
    publishDoubletDeltaZero();

    // El inicio de la nueva fase queda definido
    // exclusivamente por el reloj de PX4.
    phase_start_px4_us_ = px4_time_us_;
    trim_stable_start_px4_us_ = 0;
    resetTrimFilter();

    RCLCPP_INFO(
        node_.get_logger(),
        "CAMBIO DE ESTADO: %s -> %s | t_px4 = %.3f s",
        stateName(old_state),
        stateName(new_state),
        testElapsedPx4());
}

void StepTestMode::onActivate()
{
    loadParameters();
    abort_requested_.store(false);
    resetTrigger();
    envelope_violation_start_ = rclcpp::Time(0, 0, node_.get_clock()->get_clock_type());
    RCLCPP_INFO(node_.get_logger(),
        "Envolvente: CAS >= %.1f m/s, |alabeo| <= %.0f deg, |cabeceo| <= %.0f deg (persistencia %.1f s; 0 = desactivado).",
        p_.envelope_min_airspeed_mps, p_.envelope_max_roll_deg, p_.envelope_max_pitch_deg,
        p_.envelope_violation_time_s);

    // Validar nombres de parametros para evitar fallbacks silenciosos.
    const std::string step_variable_name =
        node_.get_parameter("step_variable").as_string();
    const std::string trigger_source_name =
        node_.get_parameter("trigger_source").as_string();

    const bool step_variable_ok =
        step_variable_name == "airspeed" ||
        step_variable_name == "height_rate" ||
        step_variable_name == "throttle" ||
        step_variable_name == "surface_doublet";

    const bool trigger_source_ok =
        trigger_source_name == "time" ||
        trigger_source_name == "param" ||
        trigger_source_name == "service" ||
        trigger_source_name == "rc";

    if (!step_variable_ok || !trigger_source_ok) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: step_variable o trigger_source invalido.");
        state_ = StepState::COMPLETE;
        return;
    }

    // Validacion basica de parametros antes de tomar control del avion.
    const bool watchdogs_ok =
        p_.vehicle_status_timeout_s > 0.0 &&
        p_.position_message_timeout_s > 0.0 &&
        p_.position_valid_timeout_s > 0.0 &&
        p_.airspeed_timeout_s > 0.0 &&
        p_.angular_velocity_timeout_s > 0.0 &&
        p_.attitude_timeout_s > 0.0 &&
        p_.heading_timeout_s > 0.0 &&
        p_.hold_retry_period_s > 0.0 &&
        p_.hold_transition_timeout_s > 0.0 &&
        p_.actuator_baseline_timeout_s > 0.0 &&
        p_.trim_filter_tau_s >= 0.0 &&
        p_.trim_rate_spike_factor >= 0.0;

    if (!watchdogs_ok) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: los timeouts de seguridad deben ser > 0.");
        state_ = StepState::COMPLETE;
        return;
    }

    // V0 automática: velocidad aerodinámica filtrada (tau 2 s) en el momento de activar.
    if (p_.airspeed_baseline_from_current) {
        const bool fresh = airspeed_bg_last_px4_us_ > 0 &&
            px4AgeSeconds(last_airspeed_px4_us_) <= p_.airspeed_timeout_s;
        if (!fresh) {
            RCLCPP_ERROR(node_.get_logger(),
                "No se puede iniciar StepTest: airspeed_baseline_from_current=true pero no hay "
                "airspeed reciente para fijar V0.");
            state_ = StepState::COMPLETE;
            return;
        }
        const double v0 = std::round(airspeed_bg_f_ * 10.0) / 10.0;
        const double v0_clamped = std::clamp(v0, p_.airspeed_min_mps, p_.airspeed_max_mps);
        if (v0_clamped != v0) {
            RCLCPP_WARN(node_.get_logger(),
                "V0 actual %.1f m/s fuera de [%.1f, %.1f]: se usa %.1f m/s.",
                v0, p_.airspeed_min_mps, p_.airspeed_max_mps, v0_clamped);
        }
        p_.airspeed_baseline_mps = v0_clamped;
        RCLCPP_INFO(node_.get_logger(),
            "V0 tomada de la velocidad actual: %.1f m/s (airspeed filtrada, tau 2 s).",
            p_.airspeed_baseline_mps);
    }

    if (p_.airspeed_min_mps <= 0.0 ||
        p_.airspeed_max_mps <= p_.airspeed_min_mps ||
        p_.airspeed_baseline_mps < p_.airspeed_min_mps ||
        p_.airspeed_baseline_mps > p_.airspeed_max_mps) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: limites/baseline de airspeed invalidos.");
        state_ = StepState::COMPLETE;
        return;
    }

    // Se requiere haber recibido previamente al menos un timestamp válido desde PX4.
    if (px4_time_us_ == 0) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: timestamp PX4 aun no disponible.");
        state_ = StepState::COMPLETE;
        return;
    }

    // Debemos haber recibido VehicleStatus
    if (!vehicle_status_received_.load()) {
        RCLCPP_ERROR(
            node_.get_logger(), "No se puede iniciar StepTest: VehicleStatus no recibido.");
        state_ = StepState::COMPLETE;
        return;
    }

    // VehicleStatus debe ser reciente.
    if (px4AgeSeconds(last_vehicle_status_px4_us_) >
        p_.vehicle_status_timeout_s)
    {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: VehicleStatus obsoleto.");
        state_ = StepState::COMPLETE;
        return;
    }

    // La aeronave debe estar ARMADA.
    if (current_arming_state_.load() !=
        px4_msgs::msg::VehicleStatus::ARMING_STATE_ARMED)
    {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: aeronave no ARMADA.");
        state_ = StepState::COMPLETE;
        return;
    }

    // La aeronave debe encontrarse en configuración Fixed Wing
    if (current_vehicle_type_.load() !=
        px4_msgs::msg::VehicleStatus::VEHICLE_TYPE_FIXED_WING)
    {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: vehicle_type no es FIXED_WING.");
        state_ = StepState::COMPLETE;
        return;
    }

    // Nunca iniciar una excitacion mientras PX4 reporta failsafe.
    if (current_failsafe_.load())
    {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se puede iniciar StepTest: PX4 reporta FAILSAFE activo.");
        state_ = StepState::COMPLETE;
        return;
    }

    // Antes de congelar la trayectoria se exige telemetria dinamica reciente, evitamos iniciar utilizando valores inicializados en cero o muestras antiguas.
    if (px4AgeSeconds(last_airspeed_px4_us_) > p_.airspeed_timeout_s) {
        RCLCPP_ERROR(node_.get_logger(),
            "No se puede iniciar StepTest: AirspeedValidated no esta disponible o esta obsoleto.");
        state_ = StepState::COMPLETE;
        return;
    }

    if (px4AgeSeconds(last_rates_px4_us_) > p_.angular_velocity_timeout_s) {
        RCLCPP_ERROR(node_.get_logger(),
            "No se puede iniciar StepTest: VehicleAngularVelocity no esta disponible o esta obsoleto.");
        state_ = StepState::COMPLETE;
        return;
    }

    if (px4AgeSeconds(last_attitude_px4_us_) > p_.attitude_timeout_s) {
        RCLCPP_ERROR(node_.get_logger(),
            "No se puede iniciar StepTest: VehicleAttitude no esta disponible o esta obsoleto.");
        state_ = StepState::COMPLETE;
        return;
    }

    if (!heading_valid_ ||
        px4AgeSeconds(last_heading_px4_us_) > p_.heading_timeout_s) {
        RCLCPP_ERROR(node_.get_logger(),
            "No se puede iniciar StepTest: heading no disponible, no confiable o obsoleto.");
        state_ = StepState::COMPLETE;
        return;
    }

    // La posicion debe haber sido valida recientemente antes de activar.
    const auto now = node_.now();
    if (last_position_rx_time_.nanoseconds() == 0 ||
        (now - last_position_rx_time_).seconds() > p_.position_valid_timeout_s) {
        RCLCPP_ERROR(node_.get_logger(),
            "No se puede iniciar StepTest: VehicleLocalPosition XY no esta disponible o esta obsoleta.");
        state_ = StepState::COMPLETE;
        return;
    }

    test_start_px4_us_ = px4_time_us_;
    phase_start_px4_us_ = px4_time_us_;

    doublet_surface_ = parseDoubletSurface(p_.surface_doublet_surface);
    doublet_baseline_captured_ = false;

    if (p_.oval_turn_radius_m <= 0.0) {
        RCLCPP_ERROR(node_.get_logger(), "Geometria invalida: radio <= 0.");
        state_ = StepState::COMPLETE;
        return;
    }

    // IMPORTANTE: primero se congela la geometria. El valor 0 de
    // oval_straight_length_m es valido cuando auto_size_oval_straight=true.
    initializeTrajectory();
    if (!trajectory_initialized_) {
        state_ = StepState::COMPLETE;
        return;
    }

    if (p_.step_variable == StepVariable::SURFACE_DOUBLET) {
        const std::string surface_name =
            node_.get_parameter("surface_doublet_surface").as_string();

        if (surface_name != "aileron" &&
            surface_name != "elevator" &&
            surface_name != "rudder") {
            RCLCPP_ERROR(
                node_.get_logger(),
                "surface_doublet_surface invalida: use aileron, elevator o rudder.");
            state_ = StepState::COMPLETE;
            return;
        }

        // El control directo se mantiene bloqueado por defecto para impedir
        // una activacion accidental antes de validar el mapeo real del avion.
        if (!p_.enable_surface_doublet) {
            RCLCPP_ERROR(
                node_.get_logger(),
                "SURFACE_DOUBLET bloqueado: enable_surface_doublet=false.");
            state_ = StepState::COMPLETE;
            return;
        }

        const int idx = doubletServoIndex();
        if (idx < 0 || idx >= static_cast<int>(direct_actuator_setpoint_->kMaxNumServos)) {
            RCLCPP_ERROR(
                node_.get_logger(),
                "Indice de servo invalido para %s: %d. NUM_CONTROLS=%d",
                doubletSurfaceName(), idx, direct_actuator_setpoint_->kMaxNumServos);
            state_ = StepState::COMPLETE;
            return;
        }

        if (!std::isfinite(p_.surface_doublet_amplitude) ||
            std::abs(p_.surface_doublet_amplitude) <= 0.0 ||
            std::abs(p_.surface_doublet_amplitude) > 0.5) {
            RCLCPP_ERROR(
                node_.get_logger(),
                "surface_doublet_amplitude debe cumplir 0 < |amplitude| <= 0.5.");
            state_ = StepState::COMPLETE;
            return;
        }

        if (p_.surface_doublet_half_duration_s < 0.05 ||
            p_.surface_doublet_recovery_s < 0.0) {
            RCLCPP_ERROR(
                node_.get_logger(),
                "Duraciones invalidas para SURFACE_DOUBLET.");
            state_ = StepState::COMPLETE;
            return;
        }

        RCLCPP_WARN(
            node_.get_logger(),
            "SURFACE_DOUBLET: durante la excitacion se usa control directo de servos y motores; "
            "se bypassan los controladores de actitud de PX4. amplitude=%.3f, superficie=%s, servo=%d",
            p_.surface_doublet_amplitude, doubletSurfaceName(), idx);
    }

    setSetpointType(false);
    changeState(StepState::SETTLING);

    RCLCPP_INFO(
        node_.get_logger(),
        "StepTest ACTIVADO | variable=%s | STEP1 -> giro -> CRUISE %.1fs -> STEP2 -> HOLD",
        p_.step_variable == StepVariable::SURFACE_DOUBLET ? "surface_doublet" :
        (p_.step_variable == StepVariable::AIRSPEED ? "airspeed" :
            (p_.step_variable == StepVariable::HEIGHT_RATE ? "height_rate" : "throttle")),
        p_.cruise_between_steps_s);
}

void StepTestMode::onDeactivate()
{
    exit_state_ = state_;
    // El modo ya no tiene autoridad. Ningun tipo de setpoint StepTest queda activo.
    disableSetpointTypes();
    state_ = StepState::INACTIVE;
    trajectory_initialized_ = false;
    doublet_baseline_captured_ = false;
    hold_request_pending_.store(false);
    handoff_start_px4_us_ = 0;
    hold_command_hard_rejected_ = false;
    // El motivo exacto se completa con el siguiente VehicleStatus (onVehicleStatus).
    exit_px4_us_ = px4_time_us_;
    exit_report_pending_.store(true);
    RCLCPP_INFO(node_.get_logger(), "StepTest DESACTIVADO (estado del ensayo: %s).", stateName(exit_state_));
}

//Ejecución concurrente de la máquina de estados
void StepTestMode::updateSetpoint(float dt_s)
{
    // Período entre actualizaciones (no se utiliza).
    (void)dt_s;
    if (state_ == StepState::INACTIVE) { return; }

    // Verificamos la culminación del ensayo para no ejecutar nuevamente watchdogs ni solicitar HOLD repetidamente.
    if (state_ == StepState::COMPLETE) {
        disableSetpointTypes();
        return;
    }

    // El aborto manual tiene prioridad sobre cualquier watchdog o fase del ensayo.
    if (abort_requested_.exchange(false)) {
        abortTest("Abort solicitado por ROS 2.");
        return;
    }

    // Tiempo recepcion ROS 2+
    const auto now = node_.now();
    // Tiempo de la fase actual usando reloj PX4.
    const double elapsed = phaseElapsedPx4();

        //Watchdog vehicle local position
    // Verificación de los tópicos
    const bool never_received_position = last_position_message_rx_time_.nanoseconds() == 0;
    const double message_age_s = never_received_position ? 999.0 :
        (now - last_position_message_rx_time_).seconds(); // Calculo del tiempo transcurrido
    // Verificación de la posición
    const bool never_received_valid_xy = last_position_rx_time_.nanoseconds() == 0;
    const double valid_xy_age_s = never_received_valid_xy ? 999.0 :
        (now - last_position_rx_time_).seconds();

        // Watchdogs
    // No están llegando mensajes VehicleLocalPosition.
    if (message_age_s > p_.position_message_timeout_s) {
        abortTest("Sin mensajes VehicleLocalPosition dentro del timeout configurado.");
        return;
    }

    // Los mensajes llegan, pero PX4 no considera XY válido.
    if (valid_xy_age_s > p_.position_valid_timeout_s) {
        abortTest("VehicleLocalPosition recibido, pero sin XY valido dentro del timeout configurado.");
        return;
    }

    // WATCHDOG AIRSPEED
    const double airspeed_age_s =
        px4AgeSeconds(last_airspeed_px4_us_);

    if (airspeed_age_s > p_.airspeed_timeout_s) {
        abortTest("AirspeedValidated perdido, invalido u obsoleto.");
        return;
    }

    // WATCHDOG ANGULAR VELOCITY
    const double rates_age_s =
        px4AgeSeconds(last_rates_px4_us_);

    if (rates_age_s > p_.angular_velocity_timeout_s) {
        abortTest("VehicleAngularVelocity perdido, invalido u obsoleto.");
        return;
    }

    // WATCHDOG ATTITUDE
    const double attitude_age_s =
        px4AgeSeconds(last_attitude_px4_us_);

    if (attitude_age_s > p_.attitude_timeout_s) {
        abortTest("VehicleAttitude perdido, invalido u obsoleto.");
        return;
    }

    // WATCHDOG HEADING
    const double heading_age_s =
        px4AgeSeconds(last_heading_px4_us_);

    if (!heading_valid_ || heading_age_s > p_.heading_timeout_s) {
        abortTest("Heading perdido, no confiable u obsoleto.");
        return;
    }

        // WATCHDOG VEHICLE STATUS
    //No se realiza estas comprobaciones durante HANDOFF_HOLD
    if (state_ != StepState::HANDOFF_HOLD) {

        const double vehicle_status_age_s =
            px4AgeSeconds(last_vehicle_status_px4_us_);

        // VehicleStatus perdido.
        if (!vehicle_status_received_.load() || vehicle_status_age_s > p_.vehicle_status_timeout_s)
        {
            abortTest(
                "VehicleStatus perdido u obsoleto.");
            return;
        }

        // Desarmado inesperado.
        if (current_arming_state_.load() != px4_msgs::msg::VehicleStatus::ARMING_STATE_ARMED)
        {
            abortTest(
                "VehicleStatus indica aeronave DESARMADA.");
            return;
        }

        // Ya no está en configuración Fixed Wing.
        if (current_vehicle_type_.load() != px4_msgs::msg::VehicleStatus::VEHICLE_TYPE_FIXED_WING)
        {
            abortTest(
                "VehicleStatus indica vehicle_type distinto de FIXED_WING.");
            return;
        }

        // Failsafe activado por PX4.
        if (current_failsafe_.load())
        {
            abortTest(
                "PX4 activo FAILSAFE durante StepTest.");
            return;
        }

        // ENVOLVENTE DE VUELO: velocidad baja o actitud excesiva sostenidas (pérdida en ciernes).
        std::string envelope_reason;
        if (envelopeViolated(envelope_reason)) {
            abortTest("Fuera de la envolvente de vuelo: " + envelope_reason + ".");
            return;
        }
    }


    // Coordenadas locales del circuito
    double x_local = 0.0;
    double y_local = 0.0;
    if (trajectory_initialized_ && local_position_valid_) {
        // Eliminación del origen
        const double dx = static_cast<double>(last_x_m_) - trajectory_origin_x_m_;
        const double dy = static_cast<double>(last_y_m_) - trajectory_origin_y_m_;
        //  Calculo de la rotación definidad por el heading inicial
        const double c = std::cos(trajectory_heading_rad_);
        const double s = std::sin(trajectory_heading_rad_);
        // Transformacion de coordenadas   ↓ y_local → x_local
        x_local = c * dx + s * dy;
        y_local = -s * dx + c * dy;
    }

    // Estado de vuelo de la aeronave
    switch (state_) {
        //Estabilización
    case StepState::SETTLING:
        if (triggerFired()) {
            if (trimReadyForStep(x_local, y_local, 1)) {
                logTrimSummary("Trim alcanzado antes de STEP 1", false);
                changeState(StepState::STEP_1_ACTIVE);
                doublet_baseline_captured_ = false;
                resetTrigger();
                RCLCPP_INFO(
                    node_.get_logger(),
                    "STEP 1 iniciado en recta inferior; duracion de excitacion %.2f s.",
                    activeExcitationDuration());
            }
            else if (elapsed >= p_.settle_duration_s + p_.trim_wait_timeout_s) {
                logTrimSummary("Trim NO alcanzado antes de STEP 1", true);
                abortTest("No se alcanzo condicion de trim antes de STEP 1.");
                return;
            }
        }
        break;

        //STEP1
    case StepState::STEP_1_ACTIVE:
        if (elapsed >= activeExcitationDuration()) {
            setSetpointType(false);
            changeState(StepState::TURN_1);
            doublet_baseline_captured_ = false;
            RCLCPP_INFO(node_.get_logger(), "STEP 1 finalizado; inicia giro 1.");
        }
        break;

        // TURN1
    case StepState::TURN_1:
        if (firstTurnComplete(x_local, y_local)) {
            changeState(StepState::CRUISE_2);
            RCLCPP_INFO(
                node_.get_logger(), "Giro 1 completado; crucero estabilizado %.2f s.",
                p_.cruise_between_steps_s);
        }
        else if (elapsed >= p_.turn_timeout_s) {
            abortTest("Timeout del giro 1: se aborta el ensayo.");
            return;
        }
        break;

        //Cruise2
    case StepState::CRUISE_2:
        if (elapsed >= p_.cruise_between_steps_s) {
            if (trimReadyForStep(x_local, y_local, 3)) {
                logTrimSummary("Trim alcanzado antes de STEP 2", false);
                changeState(StepState::STEP_2_ACTIVE);
                doublet_baseline_captured_ = false;
                RCLCPP_INFO(
                    node_.get_logger(),
                    "STEP 2 iniciado: trim estable durante %.2f s | duracion excitacion %.2f s.",
                    p_.trim_hold_duration_s, activeExcitationDuration());
            }
            else if (elapsed >= p_.cruise_between_steps_s + p_.trim_wait_timeout_s) {
                logTrimSummary("Trim NO alcanzado antes de STEP 2", true);
                abortTest("No se alcanzo condicion de trim antes de STEP 2.");
                return;
            }
        }
        break;

        // STEP2
    case StepState::STEP_2_ACTIVE:
        if (elapsed >= activeExcitationDuration()) {
            setSetpointType(false); // Volviendo al controlador normal antes de abandonar StepTest
            doublet_baseline_captured_ = false;
            changeState(StepState::TURN_2);
            RCLCPP_INFO(
                node_.get_logger(),
                "STEP 2 finalizado; inicia giro 2.");
        }
        break;

        // TURN2
    case StepState::TURN_2:
        if (secondTurnComplete(x_local, y_local))
        {
            RCLCPP_INFO(
                node_.get_logger(),
                "Giro 2 completado; iniciando transferencia a HOLD.");
            // Abandonamos cualquier control directo.
            setSetpointType(false);
            hold_ack_received_.store(false);
            hold_ack_result_.store(255);
            hold_request_pending_.store(true);
            hold_command_hard_rejected_ = false;
            // Momento absoluto en que empieza el handoff.
            handoff_start_px4_us_ =px4_time_us_;
            changeState(StepState::HANDOFF_HOLD);
            requestHoldMode();
            last_hold_request_px4_us_ = px4_time_us_;
            return;
        }
        else if (elapsed >= p_.turn_timeout_s) {
            abortTest(
                "Timeout del giro 2: se aborta el ensayo.");
            return;
        }
        break;
    case StepState::HANDOFF_HOLD: //No deja de publicar setpoints mientras se mantiene el step stest activo
    {
        // Nunca permitir DirectActuators durante el handoff.
        setSetpointType(false);

        // Mientras PX4 todavía no haya cambiado de modo, mantener un setpoint FW seguro.
        px4_ros2::FwLateralLongitudinalSetpoint safe_sp;
        safe_sp.withEquivalentAirspeed(static_cast<float>(p_.airspeed_baseline_mps));
        safe_sp.withHeightRate(0.0F);
        safe_sp.withCourse(last_heading_rad_);
        safe_sp.withLateralAcceleration(0.0F);
        fw_setpoint_->update(safe_sp);

        // VehicleStatus es la confirmación definitiva.
        if (vehicle_status_received_.load() && current_nav_state_.load() == px4_msgs::msg::VehicleStatus::NAVIGATION_STATE_AUTO_LOITER)
        {
            hold_request_pending_.store(false);
            // PX4 ya tomo autoridad mediante HOLD.
            disableSetpointTypes();
            changeState(StepState::COMPLETE);
            RCLCPP_INFO(
                node_.get_logger(),
                "Handoff confirmado: PX4 esta en AUTO_LOITER/HOLD.");
            return;
        }
        double handoff_elapsed_s = 0.0;
        if (handoff_start_px4_us_ > 0 && px4_time_us_ >= handoff_start_px4_us_)
        {
            handoff_elapsed_s =static_cast<double>(
                    px4_time_us_ -handoff_start_px4_us_) *1e-6;
        }

            // Timeout de transferencia.    
        // IMPORTANTE: No declaramos COMPLETE si VehicleStatus nunca confirmo AUTO_LOITER.
        // En hardware es mas seguro seguir proporcionando un setpoint FW estable y exigir una intervención
        // mediante QGC/RC que abandonar el control sin saber que PX4 acepto otro modo.

        if (handoff_elapsed_s >= p_.hold_transition_timeout_s)
        {
            hold_request_pending_.store(false);

            RCLCPP_ERROR_THROTTLE(node_.get_logger(), *node_.get_clock(), 2000,
                "HANDOFF TIMEOUT: AUTO_LOITER no confirmado despues de %.2f s. "
                "StepTest mantiene setpoint FW seguro; se requiere cambio de modo desde QGC/RC.",
                handoff_elapsed_s);

            break;
        }


        // Rechazo permanente.
        if (hold_command_hard_rejected_) {
            hold_request_pending_.store(false);
            RCLCPP_ERROR_THROTTLE(
                node_.get_logger(), *node_.get_clock(), 2000,
                "Solicitud HOLD rechazada permanentemente. Se mantiene control FW seguro hasta que el operador cambie el modo.");
            break;
        }


        // Reintentar HOLD.
        if (hold_request_pending_.load() && last_hold_request_px4_us_ > 0 && px4_time_us_ >= last_hold_request_px4_us_)
        {
            const double since_request_s = static_cast<double>(
                    px4_time_us_ - last_hold_request_px4_us_) * 1e-6;
            if (since_request_s >= p_.hold_retry_period_s)
            {
                requestHoldMode();
                last_hold_request_px4_us_ = px4_time_us_;
            }
        }
        break;
    }
    
    case StepState::COMPLETE:
        disableSetpointTypes();
        break;

    case StepState::INACTIVE:
        return;
    }

    // Generación del Setpoint
    const bool stepping =
        state_ == StepState::STEP_1_ACTIVE || state_ == StepState::STEP_2_ACTIVE;

    //Double directo sobre superficie
    if (p_.step_variable == StepVariable::SURFACE_DOUBLET && stepping) {
        const double t = phaseElapsedPx4();

        // Duración de los dos pulsos: amp durante half | -amp durante half
        const double pulse_duration =
            2.0 * std::max(0.05, p_.surface_doublet_half_duration_s);

        // FASE 1: excitación directa
        if (t < pulse_duration) {

            // El baseline se captura ANTES de activar DirectActuators.
            // De esta forma los valores provienen del controlador normal de PX4.
            if (!doublet_baseline_captured_) {
                if (!captureDirectActuatorBaseline()) {
                    abortTest("No se pudo capturar baseline de actuadores antes del doublet.");
                    return;
                }
            }

            // DirectActuators activo solamente durante los dos pulsos.
            setSetpointType(true);

            // applySurfaceDoublet() conserva motores/servos en el baseline
            // y modifica unicamente la superficie seleccionada.
            applySurfaceDoublet(t);

            if (state_ == StepState::COMPLETE) {
                return;
            }
        }

        // FASE 2: recuperación
        else {
            // Devolver inmediatamente el control a PX4
            if (doublet_baseline_captured_) {
                publishDoubletDeltaZero();  // fin de los pulsos
            }
            setSetpointType(false);
            doublet_baseline_captured_ = false;

            // SURFACE_DOUBLET dentro de applyFwSetpoint(), mantiene la velocidad baseline.
            applyFwSetpoint(0.0F);
        }

        publishTelemetry(0.0F);
        return;
    }

    // Control Longitudinal Normal PX4
    setSetpointType(false);
    float commanded = 0.0F;

    switch (p_.step_variable) {
        // Inyeccion de Airspeed
    case StepVariable::AIRSPEED:
        commanded = static_cast<float>(p_.airspeed_baseline_mps +
            (stepping ? p_.airspeed_step_amplitude_mps : 0.0));
        commanded = std::clamp(
            commanded, static_cast<float>(p_.airspeed_min_mps),
            static_cast<float>(p_.airspeed_max_mps));
        break;
        // Inyeccion de tasa de altura
    case StepVariable::HEIGHT_RATE:
        commanded = stepping ? static_cast<float>(p_.height_rate_step_mps) : 0.0F;
        break;
        // Inyeccion de Empuje
    case StepVariable::THROTTLE:
        commanded = static_cast<float>(p_.throttle_baseline +
            (stepping ? p_.throttle_step_amplitude : 0.0));
        commanded = std::clamp(commanded, 0.0F, 1.0F);
        break;
        // Inyeccion double en superficies de control
    case StepVariable::SURFACE_DOUBLET:
        commanded = 0.0F;
        break;
    }

    applyFwSetpoint(commanded);
    publishTelemetry(commanded);
}
// Al terminar el circuito o si el nodo falla, se activa el vuelo cíclico en HOLD
void StepTestMode::requestHoldMode()
{
    px4_msgs::msg::VehicleCommand cmd{};

    // VehicleCommand usa tiempo PX4 cuando esta disponible para mantener la misma referencia monotónica utilizada por la maquina de estados.
    cmd.timestamp =
        px4_time_us_ > 0 ? px4_time_us_ : static_cast<uint64_t>(node_.now().nanoseconds() / 1000);

    cmd.command =
        px4_msgs::msg::VehicleCommand::
        VEHICLE_CMD_SET_NAV_STATE;

    cmd.param1 =
        static_cast<float>(
            px4_msgs::msg::VehicleStatus::
            NAVIGATION_STATE_AUTO_LOITER);
    //VEHICLE_CMD_SET_NAV_STATE

    cmd.target_system = 1;
    cmd.target_component = 1;

    cmd.source_system = 1;
    cmd.source_component = 1;

    cmd.confirmation = 0;
    cmd.from_external = true;

    vehicle_command_pub_->publish(cmd);

    RCLCPP_INFO(
        node_.get_logger(), "STEP finalizado: solicitud HOLD/AUTO_LOITER enviado a PX4.");
}
//complete

void StepTestMode::applyFwSetpoint(float commanded)
{
    px4_ros2::FwLateralLongitudinalSetpoint sp;
    sp.withHeightRate(0.0F);

    double x_local = 0.0;
    double y_local = 0.0;
    if (trajectory_initialized_ && local_position_valid_) {
        const double dx = static_cast<double>(last_x_m_) - trajectory_origin_x_m_;
        const double dy = static_cast<double>(last_y_m_) - trajectory_origin_y_m_;
        const double c = std::cos(trajectory_heading_rad_);
        const double s = std::sin(trajectory_heading_rad_);
        x_local = c * dx + s * dy;
        y_local = -s * dx + c * dy;
    }

    if (state_ == StepState::COMPLETE) {
        const double course = local_position_valid_ ?
            static_cast<double>(last_heading_rad_) : trajectory_heading_rad_;
        sp.withCourse(static_cast<float>(course));
        sp.withLateralAcceleration(0.0F);
    }
    else {
        const PathPoint guidance = computePathGuidance(x_local, y_local);
        sp.withCourse(static_cast<float>(localCourseToNed(
            guidance.tangent_x, guidance.tangent_y)));
        sp.withLateralAcceleration(
            guidance.in_turn && p_.use_turn_lateral_accel_ff ?
            static_cast<float>(guidance.lateral_accel) : 0.0F);
    }

    switch (p_.step_variable) {
    case StepVariable::AIRSPEED:
        sp.withEquivalentAirspeed(commanded); //Aplicando el escalon al controlador longitudinal
        break;
    case StepVariable::HEIGHT_RATE:
        sp.withEquivalentAirspeed(static_cast<float>(p_.airspeed_baseline_mps));
        sp.withHeightRate(commanded);
        break;
    case StepVariable::THROTTLE:
        sp.withEquivalentAirspeed(static_cast<float>(p_.airspeed_baseline_mps));
        sp.withThrottleDirect(commanded);
        break;
    case StepVariable::SURFACE_DOUBLET:
        // Fuera de la fase de doublet se mantiene vuelo normal a velocidad base.
        sp.withEquivalentAirspeed(static_cast<float>(p_.airspeed_baseline_mps));
        break;
    }

    fw_setpoint_->update(sp);
}

bool StepTestMode::captureDirectActuatorBaseline()
{
    const int n =
        px4_ros2::DirectActuatorsSetpointType::kMaxNumServos;
    const int n_motors =
        px4_ros2::DirectActuatorsSetpointType::kMaxNumMotors;

    // Indice de la superficie seleccionada.
    const int idx = doubletServoIndex();

    if (idx < 0 || idx >= n) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "Indice de servo invalido para capturar baseline: %d.",
            idx);
        return false;
    }

    // Capturar baseline para cada actuador.
    // Verificacion de los baseline usando el mismo reloj PX4 del ensayo.
    const bool servo_baseline_fresh =
        actuator_servos_valid_ &&
        px4AgeSeconds(last_actuator_servos_px4_us_) <= p_.actuator_baseline_timeout_s;

    const bool motor_baseline_fresh =
        actuator_motors_valid_ &&
        px4AgeSeconds(last_actuator_motors_px4_us_) <= p_.actuator_baseline_timeout_s;

    if (!servo_baseline_fresh) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se inicia el doublet: actuator_servos no tiene muestra valida y reciente.");
        return false;
    }

    if (!motor_baseline_fresh) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se inicia el doublet: actuator_motors no tiene muestra valida y reciente.");
        return false;
    }

    // Copiar TODOS los canales exactamente como vienen de PX4.
    // Los NaN en canales no utilizados son validos.
    for (int i = 0; i < n; ++i) {
        doublet_baseline_servos_[static_cast<size_t>(i)] =
            last_servo_commands_[static_cast<size_t>(i)];
    }

    for (int i = 0; i < n_motors; ++i) {
        doublet_baseline_motors_[static_cast<size_t>(i)] =
            last_motor_commands_[static_cast<size_t>(i)];
    }

    // Solo el servo que vamos a excitar debe tener un valor valido.
    const float selected_servo =
        doublet_baseline_servos_[static_cast<size_t>(idx)];

    if (!std::isfinite(selected_servo)) {
        RCLCPP_ERROR(
            node_.get_logger(),
            "No se inicia el doublet: el servo seleccionado (%d) contiene NaN/Inf.",
            idx);
        return false;
    }

    doublet_baseline_captured_ = true;

    RCLCPP_INFO(
        node_.get_logger(),
        "Baseline de actuadores congelado para doublet de %s. Servo=%d, baseline=%.4f",
        doubletSurfaceName(),
        idx,
        selected_servo);

    return true;
}

void StepTestMode::applySurfaceDoublet(double elapsed_s)
{
    const int n =
        px4_ros2::DirectActuatorsSetpointType::kMaxNumServos;
    const int n_motors =
        px4_ros2::DirectActuatorsSetpointType::kMaxNumMotors;

    // Indice de la superficie seleccionada.
    const int idx = doubletServoIndex();

    // Validar primero el indice seleccionado.
    if (idx < 0 || idx >= n) {
        abortTest("Indice de servo invalido durante el doublet.");
        return;
    }

    // El baseline debe haberse capturado ANTES de activar DirectActuators.
    if (!doublet_baseline_captured_) {
        abortTest("Doublet solicitado sin baseline de actuadores congelado.");
        return;
    }

    // Parametros temporales del doublet.
    const double half =
        std::max(0.05, p_.surface_doublet_half_duration_s);

    const double amp =
        std::clamp(
            p_.surface_doublet_amplitude,
            -0.5,
            0.5);

    double delta = 0.0;

    if (elapsed_s < half) {
        delta = +amp;
    }
    else if (elapsed_s < 2.0 * half) {
        delta = -amp;
    }
    else {
        // Esta funcion no debe controlar actuadores durante recovery.
        // La recuperacion se realiza nuevamente con los controladores FW de PX4.
        delta = 0.0;
    }

    // Matriz de comandos de servos.
    Eigen::Matrix<float, px4_ros2::DirectActuatorsSetpointType::kMaxNumServos, 1>
        servo_cmds;

    //Matriz de comandos de motores
    Eigen::Matrix<float, px4_ros2::DirectActuatorsSetpointType::kMaxNumMotors, 1>
        motor_cmds;

    // Restaurar todos los servos al baseline.
    // Los canales no utilizados conservan NaN.
    for (int i = 0; i < n; ++i) {
        servo_cmds.coeffRef(i) =
            doublet_baseline_servos_[static_cast<size_t>(i)];
    }

    // Mantener todos los motores exactamente en el baseline congelado.
    // Los canales no utilizados conservan NaN.
    for (int i = 0; i < n_motors; ++i) {
        motor_cmds.coeffRef(i) =
            doublet_baseline_motors_[static_cast<size_t>(i)];
    }

    // Baseline únicamente de la superficie seleccionada.
    const double baseline =
        static_cast<double>(servo_cmds.coeff(idx));

    // Protección adicional.
    if (!std::isfinite(baseline)) {
        abortTest("Baseline invalido en servo seleccionado durante el doublet.");
        return;
    }

    // Aplicar doublet.
    const double commanded =
        std::clamp(
            baseline + delta,
            -1.0,
            1.0);

    servo_cmds.coeffRef(idx) =
        static_cast<float>(commanded);

    // Enviar comandos directos.
    // El motor conserva el valor congelado antes del doublet y solo cambia
    // la superficie seleccionada.
    direct_actuator_setpoint_->updateMotors(motor_cmds);
    direct_actuator_setpoint_->updateServos(servo_cmds);

    // Publicar comandos de superficies.
    if (surface_doublet_command_pub_) {

        geometry_msgs::msg::Vector3Stamped out;

        out.header.stamp = node_.now();
        out.header.frame_id = "normalized_servo";

        out.vector.x =
            p_.aileron_servo_index >= 0 &&
            p_.aileron_servo_index < n &&
            std::isfinite(servo_cmds.coeff(p_.aileron_servo_index))
            ? servo_cmds.coeff(p_.aileron_servo_index)
            : 0.0F;

        out.vector.y =
            p_.elevator_servo_index >= 0 &&
            p_.elevator_servo_index < n &&
            std::isfinite(servo_cmds.coeff(p_.elevator_servo_index))
            ? servo_cmds.coeff(p_.elevator_servo_index)
            : 0.0F;

        out.vector.z =
            p_.rudder_servo_index >= 0 &&
            p_.rudder_servo_index < n &&
            std::isfinite(servo_cmds.coeff(p_.rudder_servo_index))
            ? servo_cmds.coeff(p_.rudder_servo_index)
            : 0.0F;

        surface_doublet_command_pub_->publish(out);
    }

    // Publicar amplitud del doublet.
    if (surface_doublet_delta_pub_) {

        std_msgs::msg::Float32 out;
        out.data = static_cast<float>(delta);

        surface_doublet_delta_pub_->publish(out);
    }
}

void StepTestMode::publishDoubletDeltaZero()
{
    if (surface_doublet_delta_pub_) {
        std_msgs::msg::Float32 out;
        out.data = 0.0F;
        surface_doublet_delta_pub_->publish(out);
    }
}

void StepTestMode::publishTelemetry(float commanded)
{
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
}//  