#include "my_foxglove_bridge/bridge_config.hpp"
#include "my_foxglove_bridge/bridge_server.hpp"

#include <rclcpp/rclcpp.hpp>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {

void print_usage() {
  std::cout << "Usage: bridge_server [--config PATH] [--help]\n";
}

void print_publish_capabilities(const my_foxglove_bridge::BridgeConfig& config) {
  std::cout
      << "Publish capabilities enabled: advertise/publish/unadvertise (json,cdr), max_clients="
      << config.max_clients
      << ", outbound=" << my_foxglove_bridge::to_string(config.ros_to_ws_encoding) << '\n';
}

auto parse_config_path(const std::vector<std::string>& arguments) -> std::string {
  std::string config_path{"config/bridge_config.yaml"};

  for (std::size_t index = 1; index < arguments.size(); ++index) {
    if (arguments[index] == "--help") {
      print_usage();
      std::exit(0);
    }
    if (arguments[index] == "--config") {
      if (index + 1 >= arguments.size()) {
        throw std::runtime_error("missing value after --config");
      }
      config_path = arguments[index + 1];
      ++index;
      continue;
    }
    throw std::runtime_error("unknown argument: " + arguments[index]);
  }

  return config_path;
}

}  // namespace

auto main(int argc, char* argv[]) -> int {
  try {
    std::vector<std::string> arguments(argv, argv + argc);
    const auto config_path = parse_config_path(arguments);
    const auto config = my_foxglove_bridge::load_bridge_config(config_path);
    print_publish_capabilities(config);

    rclcpp::init(argc, argv);
    auto server = std::make_shared<my_foxglove_bridge::BridgeServer>(config);
    server->start();
    rclcpp::spin(server);
    rclcpp::shutdown();
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "bridge_server startup failed: " << error.what() << '\n';
  }

  if (rclcpp::ok()) {
    rclcpp::shutdown();
  }
  return 1;
}
