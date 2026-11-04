#include <rclcpp/rclcpp.hpp>
#include "step_test_mode.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);

  auto node = std::make_shared<rclcpp::Node>("step_test_node");
  auto mode = std::make_shared<StepTestMode>(*node);

  if (!mode->doRegister()) {
    RCLCPP_ERROR(
      node->get_logger(),
      "Fallo al registrar el modo StepTest en PX4. "
      "Verifica MicroXRCEAgent y que px4_msgs coincida con PX4 v1.17.");
    rclcpp::shutdown();
    return 1;
  }

  RCLCPP_INFO(
    node->get_logger(),
    "Modo StepTest registrado. "
    "Secuencia: STEP1 -> giro -> crucero 10s -> STEP2 -> giro -> COMPLETE.");

  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
