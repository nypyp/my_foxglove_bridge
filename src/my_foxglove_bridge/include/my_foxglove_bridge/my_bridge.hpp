#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <unordered_map>

#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>
#include <std_msgs/msg/u_int32.hpp>

#include <foxglove/foxglove.hpp>
#include <foxglove/server.hpp>

namespace my_foxglove_bridge {

using ChannelId = uint64_t;
using ClientId = uint32_t;
using SinkId = uint64_t;

class MyBridge : public rclcpp::Node {
public:
  MyBridge(const rclcpp::NodeOptions &options = rclcpp::NodeOptions());
  ~MyBridge();

private:
  /// WebSocket Server
  foxglove::Context _context;
  std::unique_ptr<foxglove::WebSocketServer> _server;

  /// Ask loop
  std::unique_ptr<std::thread> _rosgraphPollThread;
  std::atomic<bool> _shuttingDown{false};

  bool _useSimTime = false;
  rclcpp::Subscription<rosgraph_msgs::msg::Clock>::SharedPtr _clockSubscription;
};

} // namespace my_foxglove_bridge
