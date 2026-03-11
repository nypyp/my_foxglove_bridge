#include "my_foxglove_bridge/my_bridge.hpp"
#include <foxglove/channel.hpp>
#include <foxglove/server.hpp>
#include <rclcpp/rclcpp.hpp>

namespace my_foxglove_bridge {

using namespace std::chrono_literals;
using namespace std::placeholders;

ChannelId
createTestChannel(MyBridge *node, foxglove::WebSocketServer *server,
                  std::unordered_map<ChannelId, foxglove::RawChannel> &channels,
                  const std::string &topic, const std::string &datatype) {
  foxglove::Schema schema;
  schema.name = datatype;
  schema.encoding = "ros2msg";

  std::string msgDef = "string data\n";
  schema.data = reinterpret_cast<const std::byte *>(msgDef.data());
  schema.data_len = msgDef.size();

  auto channelResult = foxglove::RawChannel::create(
      topic, "cdr", std::make_optional(schema), node->getContext());

  if (!channelResult.has_value()) {
    RCLCPP_ERROR(node->get_logger(), "Failed to create channel: %s",
                 foxglove::strerror(channelResult.error()));
  }
  ChannelId channelId = channelResult.value().id();
  channels.emplace(channelId, std::move(channelResult.value()));

  RCLCPP_INFO(node->get_logger(), "Create channel: %lu for topic %s", channelId,
              topic.c_str());
  return channelId;
}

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

  /// Confit callback fuc
  serverOptions.callbacks.onSubscribe =
      std::bind(&MyBridge::subscribe, this, _1, _2);
  serverOptions.callbacks.onUnsubscribe =
      std::bind(&MyBridge::unsubscribe, this, _1, _2);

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

  // Create callback group
  _subscriptionCallbackGroup =
      this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);

  // Create schema (std_msgs/String)
  foxglove::Schema schema;
  schema.name = "std_msgs/msg/String";
  schema.encoding = "ros2msg";
  std::string msgDef = "string data\n";
  schema.data = reinterpret_cast<const std::byte *>(msgDef.data());
  schema.data_len = msgDef.size();

  auto channelResult = foxglove::RawChannel::create(
      "/chatter", "cdr", std::make_optional(schema), _context);

  if (channelResult.has_value()) {
    ChannelId channelId = channelResult.value().id();
    _channels.emplace(channelId, std::move(channelResult.value()));
    RCLCPP_INFO(this->get_logger(), "Test channel %lu created for /chatter",
                channelId);
  }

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

void MyBridge::subscribe(ChannelId channelId,
                         const foxglove::ClientMetadata &client) {
  if (!client.sink_id.has_value()) {
    RCLCPP_ERROR(this->get_logger(),
                 "Subscribe request from client %u without sink_id", client.id);
    return;
  }

  RCLCPP_INFO(this->get_logger(),
              "Subscribe request for channel %lu from client %u (sink %lu)",
              channelId, client.id, client.sink_id.value());

  std::lock_guard<std::mutex> lock(_subscriptionsMutex);

  auto channelIt = _channels.find(channelId);
  if (channelIt == _channels.end()) {
    RCLCPP_ERROR(this->get_logger(), "Unknown channel: %lu", channelId);
    return;
  }

  auto &channel = channelIt->second;
  const std::string topic = std::string{channel.topic()};
  const std::string datatype = std::string{channel.schema().value().name};

  auto qos = rclcpp::SystemDefaultsQoS();

  rclcpp::SubscriptionEventCallbacks eventCallbacks;
  eventCallbacks.incompatible_qos_callback =
      [this, topic, datatype](const rclcpp::QOSRequestedIncompatibleQoSInfo &) {
        RCLCPP_ERROR(this->get_logger(), "Incompatible QoS for topic %s (%s)",
                     topic.c_str(), datatype.c_str());
      };

  rclcpp::SubscriptionOptions subscriptionOptions;
  subscriptionOptions.event_callbacks = eventCallbacks;
  subscriptionOptions.callback_group = _subscriptionCallbackGroup;

  auto subscription = this->create_generic_subscription(
      topic, datatype, qos,
      [this, channelId,
       client](std::shared_ptr<const rclcpp::SerializedMessage> msg) {
        this->rosMessageHandler(channelId, client.sink_id.value(), msg);
      },
      subscriptionOptions);

  _subscriptions[{channelId, client.id}] = subscription;

  RCLCPP_INFO(this->get_logger(), "Created subscription for %s on channel %lu",
              topic.c_str(), channelId);
}

void MyBridge::unsubscribe(ChannelId channelId,
                           const foxglove::ClientMetadata &client) {
  std::lock_guard<std::mutex> lock(_subscriptionsMutex);

  RCLCPP_INFO(this->get_logger(), "Unsubscribe request for channel %lu",
              channelId);

  auto key = std::make_pair(channelId, client.id);
  auto it = _subscriptions.find(key);

  if (it == _subscriptions.end()) {
    RCLCPP_WARN(this->get_logger(),
                "No subscription found for channel %lu from client %u",
                channelId, client.id);
    return;
  }

  const std::string topic = it->second->get_topic_name();
  RCLCPP_INFO(this->get_logger(), "Removed subscription for %s on channel %lu",
              topic.c_str(), channelId);

  _subscriptions.erase(it);
}

void MyBridge::rosMessageHandler(
    ChannelId channelId, SinkId sinkId,
    std::shared_ptr<const rclcpp::SerializedMessage> msg) {
  const auto timestamp = this->now().nanoseconds();

  const auto &rclSerializedMsg = msg->get_rcl_serialized_message();

  std::lock_guard<std::mutex> lock(_subscriptionsMutex);

  auto channelIt = _channels.find(channelId);
  if (channelIt == _channels.end()) {
    return;
  }

  auto &channel = channelIt->second;

  channel.log(reinterpret_cast<const std::byte *>(rclSerializedMsg.buffer),
              rclSerializedMsg.buffer_length, timestamp, sinkId);
}

} // namespace my_foxglove_bridge
