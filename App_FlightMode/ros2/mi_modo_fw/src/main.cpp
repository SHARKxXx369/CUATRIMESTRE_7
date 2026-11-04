#include <rclcpp/rclcpp.hpp>

#include "mi_modo_fw.hpp"

int main(int argc, char * argv[])
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("mi_modo_fw_node");
  auto mode = std::make_shared<MiModoFw>(*node);

  // Registro en PX4: espera al FMU, verifica compatibilidad de mensajes y crea el modo
  if (!mode->doRegister()) {
    RCLCPP_ERROR(node->get_logger(),
      "Fallo al registrar MiModoFW. Revisa MicroXRCEAgent y que px4_msgs coincida con el firmware.");
    rclcpp::shutdown();
    return 1;
  }
  RCLCPP_INFO(node->get_logger(), "Modo MiModoFW registrado. Seleccionalo desde QGC o RC.");

  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}
