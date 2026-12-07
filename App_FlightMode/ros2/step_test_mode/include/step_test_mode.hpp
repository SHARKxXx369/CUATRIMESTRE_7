#pragma once

#include <rclcpp/rclcpp.hpp>

#include <px4_ros2/components/mode.hpp>
#include <px4_ros2/control/setpoint_types/fixedwing/lateral_longitudinal.hpp>
#include <px4_ros2/control/setpoint_types/direct_actuators.hpp>

#include <px4_msgs/msg/manual_control_setpoint.hpp>
#include <px4_msgs/msg/airspeed_validated.hpp>
#include <px4_msgs/msg/vehicle_acceleration.hpp>
#include <px4_msgs/msg/vehicle_local_position.hpp>
#include <px4_msgs/msg/vehicle_angular_velocity.hpp>
#include <px4_msgs/msg/vehicle_attitude.hpp>
#include <px4_msgs/msg/actuator_servos.hpp>
#include <px4_msgs/msg/actuator_motors.hpp>
#include <px4_msgs/msg/vehicle_command.hpp>
#include <px4_msgs/msg/vehicle_status.hpp>
#include <px4_msgs/msg/vehicle_command_ack.hpp>

#include <geometry_msgs/msg/vector3_stamped.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_srvs/srv/trigger.hpp>

#include <array>
#include <atomic>
#include <string>
#include <vector>

#include <cstdint>
// Secuencia del ensayo: una vuelta al racetrack/ovalo.
enum class StepState
{
    INACTIVE,
    SETTLING,
    STEP_1_ACTIVE,
    TURN_1,
    CRUISE_2,
    STEP_2_ACTIVE,
    TURN_2,

    HANDOFF_HOLD,

    COMPLETE
};

enum class StepVariable
{
    AIRSPEED,
    HEIGHT_RATE,
    THROTTLE,
    SURFACE_DOUBLET
};

enum class DoubletSurface
{
    AILERON,
    ELEVATOR,
    RUDDER
};

class StepTestMode : public px4_ros2::ModeBase
{
public:
    explicit StepTestMode(rclcpp::Node& node);

    void onActivate() override;
    void onDeactivate() override;
    void updateSetpoint(float dt_s) override;

private:
    struct Params
    {
        // Disparo del primer escalon.
        std::string trigger_source{ "time" };
        StepVariable step_variable{ StepVariable::AIRSPEED };

        // Secuencia longitudinal convencional.
        double settle_duration_s{ 5.0 };
        double step_duration_s{ 6.0 };
        double cruise_between_steps_s{ 10.0 };

        // Condicion de trim antes de cada excitacion.
        double trim_airspeed_tolerance_mps{ 0.5 };
        double trim_pitch_rate_tolerance_rad_s{ 0.015 };
        double trim_roll_rate_tolerance_rad_s{ 0.020 };
        double trim_yaw_rate_tolerance_rad_s{ 0.020 };
        double trim_roll_tolerance_deg{ 5.0 };
        double trim_hold_duration_s{ 2.0 };
        double trim_wait_timeout_s{ 15.0 };
        // Las tolerancias se evaluan sobre una media exponencial (constante de tiempo
        // trim_filter_tau_s, reloj PX4) y no muestra a muestra: el ruido del giroscopio
        // y la turbulencia no reinician el conteo. 0 = sin filtro (criterio anterior).
        double trim_filter_tau_s{ 0.5 };
        // Guarda contra picos: |p|,|q|,|r| instantaneos <= factor * tolerancia.
        // 0 = desactivada.
        double trim_rate_spike_factor{ 4.0 };
        // true: al activar, V0 = velocidad aerodinámica filtrada actual (en lugar de airspeed_baseline_mps).
        bool airspeed_baseline_from_current{ false };

        // Watchdogs de telemetria. Los datos dinamicos se validan con tiempo PX4
        // y la perdida completa de VehicleLocalPosition con tiempo de recepcion ROS 2.
        double position_message_timeout_s{ 1.0 };
        double position_valid_timeout_s{ 2.0 };
        double airspeed_timeout_s{ 1.0 };
        double angular_velocity_timeout_s{ 0.5 };
        double attitude_timeout_s{ 0.5 };
        double heading_timeout_s{ 1.0 };

        // Tranferencia final del StepTest hacia HOLD/AUTO_LOITER (nos aseguramos que el controlador de nuelo PX4 asume la dirección de la aeronave)
        double hold_retry_period_s{ 0.5 };
        double hold_transition_timeout_s{ 5.0 };

        // Estado general del vehiculo publicado por PX4.
        double vehicle_status_timeout_s{ 1.0 };

        // Envolvente de vuelo: si la CAS cae bajo el minimo o el alabeo/cabeceo excede el
        // maximo de forma sostenida (envelope_violation_time_s), el ensayo se aborta y se
        // entrega el control a HOLD. 0 desactiva cada limite.
        double envelope_min_airspeed_mps{ 10.0 };
        double envelope_max_roll_deg{ 45.0 };
        double envelope_max_pitch_deg{ 30.0 };
        double envelope_violation_time_s{ 0.5 };
        // Condiciones longitudinales. surface_doublet_delta
        double airspeed_baseline_mps{ 15.0 };
        double airspeed_step_amplitude_mps{ 4.0 };
        double height_rate_step_mps{ 2.0 };
        double throttle_baseline{ 0.5 };
        double throttle_step_amplitude{ 0.15 };
        double airspeed_min_mps{ 12.0 };
        double airspeed_max_mps{ 22.0 };

        // RC.
        int rc_aux_channel{ 1 };
        double rc_trigger_level{ 0.5 };

        // Racetrack/ovalo.
        double oval_straight_length_m{ 0.0 };
        double oval_turn_radius_m{ 30.0 };
        bool auto_size_oval_straight{ true };
        double oval_length_margin_m{ 30.0 };
        double path_lookahead_m{ 25.0 };
        double path_correction_gain{ 1.5 };
        double turn_completion_tolerance_m{ 8.0 };
        double turn_timeout_s{ 25.0 };

        // Prealimentacion lateral en los virajes.
        bool use_turn_lateral_accel_ff{ true };
        double max_turn_lateral_accel_mps2{ 5.0 };

        // Doublet directo sobre superficies.
        // La amplitud es una variacion normalizada [-1, 1] sobre el mando servo.
        // Por seguridad queda bloqueado hasta habilitarlo explicitamente en el YAML.
        bool enable_surface_doublet{ false };
        std::string surface_doublet_surface{ "elevator" }; // aileron|elevator|rudder
        double surface_doublet_amplitude{ 0.08 };
        double surface_doublet_half_duration_s{ 1.0 };
        double surface_doublet_recovery_s{ 2.0 };
        double actuator_baseline_timeout_s{ 0.5 };

        // Indices LOGICOS de actuator_servos, 0-based. Son especificos del avion.
        // -1 obliga a configurar explicitamente el mapeo antes de usar SURFACE_DOUBLET.
        int aileron_servo_index{ -1 };
        int elevator_servo_index{ -1 };
        int rudder_servo_index{ -1 };
    };

    struct PathPoint
    {
        double x{ 0.0 };
        double y{ 0.0 };
        double tangent_x{ 1.0 };
        double tangent_y{ 0.0 };
        double lateral_accel{ 0.0 };
        bool in_turn{ false };
        int segment{ 0 };
    };

    void declareParameters();
    void loadParameters();
    void onParametersUpdated(const std::vector<rclcpp::Parameter>& params);

    bool triggerFired();
    void resetTrigger();

    void applyFwSetpoint(float commanded_value);
    void applySurfaceDoublet(double elapsed_s);
    bool captureDirectActuatorBaseline();
    void publishTelemetry(float commanded_value);
    void requestHoldMode();

    void onManualControl(const px4_msgs::msg::ManualControlSetpoint::SharedPtr msg);
    void onAirspeedValidated(const px4_msgs::msg::AirspeedValidated::SharedPtr msg);
    void onVehicleAcceleration(const px4_msgs::msg::VehicleAcceleration::SharedPtr msg);
    void onVehicleLocalPosition(const px4_msgs::msg::VehicleLocalPosition::SharedPtr msg);
    void onVehicleAngularVelocity(const px4_msgs::msg::VehicleAngularVelocity::SharedPtr msg);
    void onVehicleAttitude(const px4_msgs::msg::VehicleAttitude::SharedPtr msg);
    void onActuatorServos(const px4_msgs::msg::ActuatorServos::SharedPtr msg);
    void onActuatorMotors(const px4_msgs::msg::ActuatorMotors::SharedPtr msg);
    void onVehicleStatus(const px4_msgs::msg::VehicleStatus::SharedPtr msg);
    void onVehicleCommandAck(const px4_msgs::msg::VehicleCommandAck::SharedPtr msg);
    void abortTest(const std::string& reason);

    void initializeTrajectory();
    PathPoint computePathGuidance(double x_local, double y_local) const;
    double localCourseToNed(double tx_local, double ty_local) const;
    bool firstTurnComplete(double x_local, double y_local) const;
    bool secondTurnComplete(double x_local, double y_local) const;
    bool isReadyForStep(double x_local, double y_local, int expected_segment) const;
    bool trimReadyForStep(double x_local, double y_local, int expected_segment);
    void resetTrimFilter();
    void logTrimSummary(const char* context, bool failed) const;
    void logTrimProgress(bool ok_v, bool ok_p, bool ok_q, bool ok_r, bool ok_roll, bool ok_spike);
    static const char* navStateName(uint8_t nav_state);

    double activeExcitationDuration() const;
    static double wrapPi(double angle);

    DoubletSurface parseDoubletSurface(const std::string& s) const;
    int doubletServoIndex() const;
    const char* doubletSurfaceName() const;
    void setSetpointType(bool direct_actuators);
    void disableSetpointTypes();
    void publishDoubletDeltaZero();

    rclcpp::Node& node_;
    std::shared_ptr<px4_ros2::FwLateralLongitudinalSetpointType> fw_setpoint_;
    std::shared_ptr<px4_ros2::DirectActuatorsSetpointType> direct_actuator_setpoint_;
    // Tipo seleccionado por setSetpointType(): -1 ninguno, 0 FW, 1 DirectActuators.
    int selected_setpoint_type_{-1};

    rclcpp::Subscription<px4_msgs::msg::ManualControlSetpoint>::SharedPtr rc_sub_;
    rclcpp::Subscription<px4_msgs::msg::AirspeedValidated>::SharedPtr airspeed_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleAcceleration>::SharedPtr accel_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleLocalPosition>::SharedPtr local_pos_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleAngularVelocity>::SharedPtr angular_velocity_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleAttitude>::SharedPtr attitude_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleStatus>::SharedPtr vehicle_status_sub_;
    rclcpp::Subscription<px4_msgs::msg::VehicleCommandAck>::SharedPtr vehicle_command_ack_sub_;

    rclcpp::Subscription<px4_msgs::msg::ActuatorServos>::SharedPtr actuator_servos_sub_;
    rclcpp::Subscription<px4_msgs::msg::ActuatorMotors>::SharedPtr actuator_motors_sub_;

    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr trigger_srv_;
    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr abort_srv_;

    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr commanded_pub_;
    rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr airspeed_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr acceleration_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr altitude_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr position_ned_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr heading_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr angular_velocity_frd_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr angular_acceleration_frd_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr velocity_ned_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr acceleration_frd_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr attitude_euler_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr airspeed_vector_pub_;
    rclcpp::Publisher<geometry_msgs::msg::Vector3Stamped>::SharedPtr surface_doublet_command_pub_;
    rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr surface_doublet_delta_pub_;
    rclcpp::Publisher<px4_msgs::msg::VehicleCommand>::SharedPtr vehicle_command_pub_;

    rclcpp::node_interfaces::PostSetParametersCallbackHandle::SharedPtr param_cb_;

    Params p_;
    StepState state_{ StepState::INACTIVE };
    DoubletSurface doublet_surface_{ DoubletSurface::ELEVATOR };
    // Reloj del ensayo [us]: reloj del nodo en la última muestra PX4 aceptada
    // (tiempo simulado en SITL). Los *_px4_us_ conservan el nombre pero usan esta base.
    uint64_t px4_time_us_{ 0 };
    uint64_t phase_start_px4_us_{ 0 };
    uint64_t test_start_px4_us_{ 0 };
    uint64_t trim_stable_start_px4_us_{ 0 };
    // Reloj para watchdogs de airspeed, rates, attitude y heading
    uint64_t last_airspeed_px4_us_{ 0 };
    uint64_t last_rates_px4_us_{ 0 };
    uint64_t last_attitude_px4_us_{ 0 };
    uint64_t last_heading_px4_us_{ 0 };
    uint64_t last_vehicle_status_px4_us_{ 0 };

    uint64_t last_actuator_servos_px4_us_{ 0 };
    uint64_t last_actuator_motors_px4_us_{ 0 };
    // Muestras consecutivas con timestamp fuera de la base de tiempo actual.
    uint32_t px4_time_rejects_{ 0 };
    // Offset seguido (reloj del nodo - timestamp PX4) [s], para descartar muestras
    // de otra base de tiempo.
    double px4_ts_offset_s_{ 0.0 };
    bool px4_ts_offset_init_{ false };

    // Estado del filtro del criterio de trim (media exponencial en reloj PX4).
    bool trim_filter_init_{ false };
    uint64_t trim_filter_last_px4_us_{ 0 };
    double trim_v_f_{ 0.0 };
    double trim_p_f_{ 0.0 };
    double trim_q_f_{ 0.0 };
    double trim_r_f_{ 0.0 };
    double trim_roll_f_{ 0.0 };
    // Diagnostico: evaluaciones de la espera actual y fallas por criterio
    // [0]=V [1]=p [2]=q [3]=r [4]=phi [5]=pico instantaneo.
    uint32_t trim_eval_count_{ 0 };
    std::array<uint32_t, 6> trim_fail_counts_{};
    // Último informe periódico del trim (reloj del ensayo) y su tiempo de inicio.
    uint64_t trim_log_last_px4_us_{ 0 };
    uint64_t trim_wait_start_px4_us_{ 0 };
    // Velocidad aerodinámica filtrada en segundo plano (tau 2 s) para fijar V0 al activar.
    double airspeed_bg_f_{ 0.0 };
    uint64_t airspeed_bg_last_px4_us_{ 0 };
    // Informe del motivo de salida: estado del ensayo al desactivarse, a completar con el
    // siguiente VehicleStatus (PX4 puede publicarlo después de retirar el modo).
    std::atomic<bool> exit_report_pending_{ false };
    StepState exit_state_{ StepState::INACTIVE };
    uint64_t exit_px4_us_{ 0 };
    // Inicio de la violación de la envolvente en curso (reloj del nodo; 0 = sin violación).
    rclcpp::Time envelope_violation_start_{ 0, 0, RCL_ROS_TIME };
    // true si la envolvente debe abortar; devuelve el motivo en reason.
    bool envelopeViolated(std::string& reason);

    double phaseElapsedPx4() const;
    double testElapsedPx4() const;
    double px4AgeSeconds(uint64_t sample_timestamp_us) const;
    // Valida un timestamp PX4 recibido por DDS: descarta saltos incoherentes de la
    // base de tiempo (timesync uXRCE-DDS) para que no disparen watchdogs falsos.
    bool acceptPx4Timestamp(uint64_t timestamp_us, const char* source);

    void changeState(StepState new_state);

    std::atomic<bool> service_trigger_{ false };
    std::atomic<bool> rc_trigger_{ false };
    std::atomic<bool> abort_requested_{ false };
    //Estado general recibido desde PX4
    std::atomic<bool> vehicle_status_received_{ false };
    // Controlo de la transición
    std::atomic<uint8_t> current_nav_state_{ 255 };
    std::atomic<uint8_t> current_arming_state_{ 255 };
    std::atomic<uint8_t> current_vehicle_type_{ 255 };

    // Por seguridad se inicializa en true, hasta recibir VehicleStatus valido no se considera seguro.
    std::atomic<bool> current_failsafe_{ true };

    std::atomic<bool> hold_ack_received_{ false };
    std::atomic<uint8_t> hold_ack_result_{ 255 };
    std::atomic<bool> hold_request_pending_{ false };
    uint64_t last_hold_request_px4_us_{ 0 };
    // Tiempo en que comenzó la transferencia hacia HOLD.
    uint64_t handoff_start_px4_us_{ 0 };
    // Indica que PX4 rechazo permanentemente la solicitud HOLD.
    bool hold_command_hard_rejected_{ false };

    // Telemetria cacheada.
    float last_airspeed_mps_{ 0.0f };
    float last_acceleration_fwd_mps2_{ 0.0f };
    float last_altitude_m_{ 0.0f };
    float last_vx_m_s_{ 0.0f };
    float last_vy_m_s_{ 0.0f };
    float last_vz_m_s_{ 0.0f };
    float last_ias_m_s_{ 0.0f };
    float last_tas_m_s_{ 0.0f };
    float last_x_m_{ 0.0f };
    float last_y_m_{ 0.0f };
    float last_heading_rad_{ 0.0f };
    bool local_position_valid_{ false };
    bool heading_valid_{ false };
    rclcpp::Time last_position_rx_time_;
    rclcpp::Time last_position_message_rx_time_;
    rclcpp::Time last_actuator_rx_time_;
    rclcpp::Time last_motor_rx_time_;
    rclcpp::Time last_airspeed_rx_time_;
    rclcpp::Time last_angular_velocity_rx_time_;
    rclcpp::Time last_attitude_rx_time_;

    float last_roll_rate_rad_s_{ 0.0f };
    float last_pitch_rate_rad_s_{ 0.0f };
    float last_yaw_rate_rad_s_{ 0.0f };
    float last_roll_accel_rad_s2_{ 0.0f };
    float last_pitch_accel_rad_s2_{ 0.0f };
    float last_yaw_accel_rad_s2_{ 0.0f };
    float last_roll_rad_{ 0.0f };
    float last_pitch_rad_{ 0.0f };
    float last_yaw_rad_{ 0.0f };

    // Ultimo comando de servos generado por PX4 antes del doublet.
    std::array<float, px4_ros2::DirectActuatorsSetpointType::kMaxNumServos> last_servo_commands_{};
    bool actuator_servos_valid_{ false };

    // Ultimo comando de motores generado por PX4.
    std::array<float, px4_ros2::DirectActuatorsSetpointType::kMaxNumMotors> last_motor_commands_{};
    bool actuator_motors_valid_{ false };

    // Baseline congelado durante cada doublet.
    std::array<float, px4_ros2::DirectActuatorsSetpointType::kMaxNumServos> doublet_baseline_servos_{};

    std::array<float, px4_ros2::DirectActuatorsSetpointType::kMaxNumMotors> doublet_baseline_motors_{};
    bool doublet_baseline_captured_{ false };

    // Marco local del ensayo.
    double trajectory_origin_x_m_{ 0.0 };
    double trajectory_origin_y_m_{ 0.0 };
    double trajectory_heading_rad_{ 0.0 };
    double straight_length_eff_m_{ 0.0 };
    double turn_radius_eff_m_{ 0.0 };
    bool trajectory_initialized_{ false };
};
