#include "my_foxglove_bridge/my_bridge.hpp"
#include <rclcpp/rclcpp.hpp>

int main(int argc, char *argv[]) {
  rclcpp::init(argc, argv);

  rclcpp::NodeOptions options;

  auto node = std::make_shared<my_foxglove_bridge::MyBridge>(options);

  RCLCPP_INFO(rclcpp::get_logger("my_bridge"),
              "My Bridge Node running on ws://0.0.0.0:8765");

  rclcpp::spin(node);

  rclcpp::shutdown();
  return 0;
}
