// Plantilla de modo de vuelo externo PX4 (ala fija) con px4-ros2-interface-lib.
// Secuencia: SETTLING (+ trim sostenido) -> PULSO (escalón de razón de altura)
//            -> RECUPERACION -> COMPLETO.
// La verificación de trim proviene de StepTestMode::trimReadyForStep (Ruben/step_test_mode.cpp).
// Ver GUIA_PX4_ROS2_MODOS.md para la explicación de cada parte.
#pragma once

#include <px4_ros2/components/mode.hpp>
#include <px4_ros2/control/setpoint_types/fixedwing/lateral_longitudinal.hpp>
#include <px4_ros2/odometry/airspeed.hpp>
#include <px4_ros2/odometry/angular_velocity.hpp>
#include <px4_ros2/odometry/attitude.hpp>
#include <px4_ros2/odometry/local_position.hpp>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/float32.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_srvs/srv/trigger.hpp>

#include <atomic>
#include <memory>

class MiModoFw : public px4_ros2::ModeBase
{
public:
  explicit MiModoFw(rclcpp::Node & node);

  void onActivate() override;
  void onDeactivate() override;
  void updateSetpoint(float dt_s) override;

private:
  enum class Fase { SETTLING, PULSO, RECUPERACION, COMPLETO };

  struct Params
  {
    double settle_duration_s{6.0};       // ventana mínima antes de evaluar el trim
    double pulse_duration_s{2.0};        // duración del escalón
    double recovery_duration_s{15.0};    // observación de la respuesta libre
    double airspeed_mps{14.0};           // velocidad equivalente de referencia
    double height_rate_pulse_mps{1.0};   // amplitud del escalón de razón de altura
    double min_airspeed_mps{11.0};       // aborto si la velocidad cae por debajo

    // Condición de trim antes de excitar (todas deben cumplirse durante trim_hold_duration_s)
    double trim_airspeed_tolerance_mps{0.5};
    double trim_pitch_rate_tolerance_rad_s{0.015};
    double trim_roll_rate_tolerance_rad_s{0.02};
    double trim_yaw_rate_tolerance_rad_s{0.02};
    double trim_roll_tolerance_deg{5.0};
    double trim_hold_duration_s{2.0};
    double trim_wait_timeout_s{15.0};    // sin trim en este tiempo -> el modo termina sin excitar
  };

  void declareParameters();
  void loadParameters();
  void cambiarFase(Fase nueva);
  bool trimEstable() const;
  static const char * nombreFase(Fase f);

  rclcpp::Node & node_;

  // Tipo de setpoint: consignas de alto nivel a los controladores de ala fija de PX4
  std::shared_ptr<px4_ros2::FwLateralLongitudinalSetpointType> fw_setpoint_;

  // Telemetría con nombres de tópico versionados automáticamente (p. ej. ..._v1)
  std::shared_ptr<px4_ros2::OdometryAirspeed> airspeed_;
  std::shared_ptr<px4_ros2::OdometryLocalPosition> local_position_;
  std::shared_ptr<px4_ros2::OdometryAngularVelocity> angular_velocity_;
  std::shared_ptr<px4_ros2::OdometryAttitude> attitude_;

  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr state_pub_;
  rclcpp::Publisher<std_msgs::msg::Float32>::SharedPtr command_pub_;
  rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr abort_srv_;

  Params p_;
  Fase fase_{Fase::SETTLING};
  double t_fase_s_{0.0};      // tiempo en la fase, acumulando dt_s (un solo dominio de reloj)
  double t_trim_s_{0.0};      // tiempo continuo con el trim dentro de tolerancia
  float course_sp_{0.0f};     // rumbo sobre el terreno mantenido durante el ensayo [rad]
  bool completed_sent_{false};
  std::atomic<bool> abort_requested_{false};
};
