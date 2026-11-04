#include "mi_modo_fw.hpp"

#include <cmath>

using namespace std::chrono_literals;

MiModoFw::MiModoFw(rclcpp::Node & node)
// Nombre visible en QGroundControl (< 25 caracteres)
: ModeBase(node, Settings("MiModoFW")),
  node_(node)
{
  fw_setpoint_ = std::make_shared<px4_ros2::FwLateralLongitudinalSetpointType>(*this);
  airspeed_ = std::make_shared<px4_ros2::OdometryAirspeed>(*this);
  local_position_ = std::make_shared<px4_ros2::OdometryLocalPosition>(*this);
  angular_velocity_ = std::make_shared<px4_ros2::OdometryAngularVelocity>(*this);
  attitude_ = std::make_shared<px4_ros2::OdometryAttitude>(*this);

  // El modo no necesita sticks: no exigir RC para activarlo (el RC sigue pudiendo sacarlo)
  modeRequirements().manual_control = false;

  state_pub_ = node_.create_publisher<std_msgs::msg::String>("~/state", 10);
  command_pub_ = node_.create_publisher<std_msgs::msg::Float32>("~/commanded_value", 10);
  abort_srv_ = node_.create_service<std_srvs::srv::Trigger>(
    "~/abort",
    [this](const std_srvs::srv::Trigger::Request::SharedPtr,
    std_srvs::srv::Trigger::Response::SharedPtr res) {
      abort_requested_ = true;
      res->success = true;
      res->message = "Aborto solicitado: fin del pulso y recuperación.";
    });

  declareParameters();
  loadParameters();
}

void MiModoFw::declareParameters()
{
  node_.declare_parameter<double>("settle_duration_s", p_.settle_duration_s);
  node_.declare_parameter<double>("pulse_duration_s", p_.pulse_duration_s);
  node_.declare_parameter<double>("recovery_duration_s", p_.recovery_duration_s);
  node_.declare_parameter<double>("airspeed_mps", p_.airspeed_mps);
  node_.declare_parameter<double>("height_rate_pulse_mps", p_.height_rate_pulse_mps);
  node_.declare_parameter<double>("min_airspeed_mps", p_.min_airspeed_mps);
  node_.declare_parameter<double>("trim_airspeed_tolerance_mps", p_.trim_airspeed_tolerance_mps);
  node_.declare_parameter<double>("trim_pitch_rate_tolerance_rad_s", p_.trim_pitch_rate_tolerance_rad_s);
  node_.declare_parameter<double>("trim_roll_rate_tolerance_rad_s", p_.trim_roll_rate_tolerance_rad_s);
  node_.declare_parameter<double>("trim_yaw_rate_tolerance_rad_s", p_.trim_yaw_rate_tolerance_rad_s);
  node_.declare_parameter<double>("trim_roll_tolerance_deg", p_.trim_roll_tolerance_deg);
  node_.declare_parameter<double>("trim_hold_duration_s", p_.trim_hold_duration_s);
  node_.declare_parameter<double>("trim_wait_timeout_s", p_.trim_wait_timeout_s);
}

void MiModoFw::loadParameters()
{
  p_.settle_duration_s = node_.get_parameter("settle_duration_s").as_double();
  p_.pulse_duration_s = node_.get_parameter("pulse_duration_s").as_double();
  p_.recovery_duration_s = node_.get_parameter("recovery_duration_s").as_double();
  p_.airspeed_mps = node_.get_parameter("airspeed_mps").as_double();
  p_.height_rate_pulse_mps = node_.get_parameter("height_rate_pulse_mps").as_double();
  p_.min_airspeed_mps = node_.get_parameter("min_airspeed_mps").as_double();
  p_.trim_airspeed_tolerance_mps = node_.get_parameter("trim_airspeed_tolerance_mps").as_double();
  p_.trim_pitch_rate_tolerance_rad_s = node_.get_parameter("trim_pitch_rate_tolerance_rad_s").as_double();
  p_.trim_roll_rate_tolerance_rad_s = node_.get_parameter("trim_roll_rate_tolerance_rad_s").as_double();
  p_.trim_yaw_rate_tolerance_rad_s = node_.get_parameter("trim_yaw_rate_tolerance_rad_s").as_double();
  p_.trim_roll_tolerance_deg = node_.get_parameter("trim_roll_tolerance_deg").as_double();
  p_.trim_hold_duration_s = node_.get_parameter("trim_hold_duration_s").as_double();
  p_.trim_wait_timeout_s = node_.get_parameter("trim_wait_timeout_s").as_double();
}

const char * MiModoFw::nombreFase(Fase f)
{
  switch (f) {
    case Fase::SETTLING: return "SETTLING";
    case Fase::PULSO: return "PULSO";
    case Fase::RECUPERACION: return "RECUPERACION";
    case Fase::COMPLETO: return "COMPLETO";
  }
  return "?";
}

void MiModoFw::cambiarFase(Fase nueva)
{
  RCLCPP_INFO(node_.get_logger(), "%s -> %s (t_fase = %.2f s)", nombreFase(fase_), nombreFase(nueva), t_fase_s_);
  fase_ = nueva;
  t_fase_s_ = 0.0;
  t_trim_s_ = 0.0;
}

bool MiModoFw::trimEstable() const
{
  // Mismos criterios que StepTestMode::trimReadyForStep:
  // |V - V_ref|, |p|, |q|, |r| y |phi| dentro de tolerancia.
  const Eigen::Vector3f w = angular_velocity_->angularVelocityFrd();  // p, q, r [rad/s] en FRD
  const double airspeed_error = std::abs(airspeed_->trueAirspeed() - p_.airspeed_mps);
  const double roll_limit_rad = p_.trim_roll_tolerance_deg * M_PI / 180.0;
  return airspeed_error <= p_.trim_airspeed_tolerance_mps &&
         std::abs(w.x()) <= p_.trim_roll_rate_tolerance_rad_s &&
         std::abs(w.y()) <= p_.trim_pitch_rate_tolerance_rad_s &&
         std::abs(w.z()) <= p_.trim_yaw_rate_tolerance_rad_s &&
         std::abs(attitude_->roll()) <= roll_limit_rad;
}

void MiModoFw::onActivate()
{
  // Parámetros congelados durante el ensayo: se leen una vez al activar
  loadParameters();
  fase_ = Fase::SETTLING;
  t_fase_s_ = 0.0;
  t_trim_s_ = 0.0;
  completed_sent_ = false;
  abort_requested_ = false;
  // Mantener el rumbo actual (heading como aproximación del course sin viento)
  course_sp_ = local_position_->heading();
  RCLCPP_INFO(node_.get_logger(), "MiModoFW ACTIVADO, rumbo %.1f deg", course_sp_ * 180.0 / M_PI);
}

void MiModoFw::onDeactivate()
{
  RCLCPP_INFO(node_.get_logger(), "MiModoFW DESACTIVADO en %s", nombreFase(fase_));
}

void MiModoFw::updateSetpoint(float dt_s)
{
  t_fase_s_ += dt_s;

  // Seguridad: datos frescos y velocidad suficiente; si no, terminar la excitación
  const bool datos_ok = airspeed_->lastValid(500ms) && local_position_->lastValid(500ms) &&
    angular_velocity_->lastValid(500ms) && attitude_->lastValid(500ms);
  const bool lento = datos_ok && airspeed_->trueAirspeed() < p_.min_airspeed_mps;
  if ((abort_requested_ || !datos_ok || lento) && fase_ == Fase::PULSO) {
    RCLCPP_WARN(node_.get_logger(), "Pulso interrumpido (%s)",
      abort_requested_ ? "abort" : (!datos_ok ? "datos no válidos" : "velocidad baja"));
    abort_requested_ = false;
    cambiarFase(Fase::RECUPERACION);
  }

  switch (fase_) {
    case Fase::SETTLING:
      if (abort_requested_) {
        RCLCPP_ERROR(node_.get_logger(), "MIMODO ABORTADO: abort antes de excitar");
        cambiarFase(Fase::COMPLETO);
        break;
      }
      if (t_fase_s_ < p_.settle_duration_s || !datos_ok) {break;}
      // Trim sostenido: cualquier muestra fuera de tolerancia reinicia el conteo
      t_trim_s_ = trimEstable() ? t_trim_s_ + dt_s : 0.0;
      if (t_trim_s_ >= p_.trim_hold_duration_s) {
        cambiarFase(Fase::PULSO);
      } else if (t_fase_s_ >= p_.settle_duration_s + p_.trim_wait_timeout_s) {
        RCLCPP_ERROR(node_.get_logger(), "MIMODO ABORTADO: no se alcanzo trim en %.1f s", p_.trim_wait_timeout_s);
        completed(px4_ros2::Result::Timeout);
        completed_sent_ = true;
        cambiarFase(Fase::COMPLETO);
      }
      break;
    case Fase::PULSO:
      if (t_fase_s_ >= p_.pulse_duration_s) {cambiarFase(Fase::RECUPERACION);}
      break;
    case Fase::RECUPERACION:
      if (t_fase_s_ >= p_.recovery_duration_s) {cambiarFase(Fase::COMPLETO);}
      break;
    case Fase::COMPLETO:
      if (!completed_sent_) {
        // Informa a PX4 (o a un ModeExecutor) que el modo terminó
        completed(px4_ros2::Result::Success);
        completed_sent_ = true;
      }
      break;
  }

  const float height_rate = (fase_ == Fase::PULSO) ? static_cast<float>(p_.height_rate_pulse_mps) : 0.0f;
  fw_setpoint_->updateWithHeightRate(height_rate, course_sp_, static_cast<float>(p_.airspeed_mps));

  std_msgs::msg::String s;
  s.data = nombreFase(fase_);
  state_pub_->publish(s);
  std_msgs::msg::Float32 c;
  c.data = height_rate;
  command_pub_->publish(c);
}
