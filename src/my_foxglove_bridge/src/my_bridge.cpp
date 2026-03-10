#include "my_foxglove_bridge/my_bridge.hpp"
#include <rclcpp/rclcpp.hpp>

namespace my_foxglove_bridge {

using namespace std::chrono_literals;

MyBridge::MyBridge(const rclcpp::NodeOptions &options)
    : Node("my_bridge", options) {
  RCLCPP_INFO(this->get_logger(), "Mybridge starting...");

  // Read parameters
  _useSimTime = this->get_parameter("use_sim_time").as_bool();

  // Create context
  _context = foxglove::Context::create();

  // Config websocket server
  foxglove::WebSocketServerOptions serverOptions;
  serverOptions.host = "0.0.0.0"; // 监听所有接口
  serverOptions.port = 8765;      // 默认端口
  serverOptions.context = _context;
  serverOptions.supported_encodings = {"cdr", "json"};

  // Config base capabilities
  serverOptions.capabilities = foxglove::WebSocketServerCapabilities::None;

  //  Sim time
  if (_useSimTime) {
    serverOptions.capabilities = serverOptions.capabilities |
                                 foxglove::WebSocketServerCapabilities::Time;
  }

  // Create server
  auto maybeServer =
      foxglove::WebSocketServer::create(std::move(serverOptions));
  if (!maybeServer.has_value()) {
    throw std::runtime_error(
        std::string("Failed to create WebSocket server: ") +
        foxglove::strerror(maybeServer.error()));
  }
  _server = std::make_unique<foxglove::WebSocketServer>(
      std::move(maybeServer.value()));

  RCLCPP_INFO(this->get_logger(), "Server listening on port %d",
              _server->port());

  if (_useSimTime) {
    _clockSubscription = this->create_subscription<rosgraph_msgs::msg::Clock>(
        "/clock", rclcpp::QoS(1).best_effort(),
        [this](std::shared_ptr<const rosgraph_msgs::msg::Clock> msg) {
          const auto timestamp = rclcpp::Time{msg->clock}.nanoseconds();
          if (timestamp >= 0) {
            _server->broadcastTime(static_cast<uint64_t>(timestamp));
          }
        });
  }

  RCLCPP_INFO(this->get_logger(), "MyBridge initialized");
}

MyBridge::~MyBridge() {
  _shuttingDown = true;
  RCLCPP_INFO(this->get_logger(), "Shutting down...");

  if (_rosgraphPollThread) {
    _rosgraphPollThread->join();
  }

  _server->stop();

  RCLCPP_INFO(this->get_logger(), "Shutdown complete");
}

} // namespace my_foxglove_bridge
