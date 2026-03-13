#include "my_foxglove_bridge/my_bridge.hpp"
#include <foxglove/channel.hpp>
#include <foxglove/server.hpp>
#include <rclcpp/callback_group.hpp>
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
  serverOptions.capabilities =
      foxglove::WebSocketServerCapabilities::ClientPublish;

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

  serverOptions.callbacks.onClientAdvertise =
      std::bind(&MyBridge::clientAdvertise, this, _1, _2);
  serverOptions.callbacks.onClientUnadvertise =
      std::bind(&MyBridge::clientUnadvertise, this, _1, _2);
  serverOptions.callbacks.onMessageData =
      std::bind(&MyBridge::clientMessage, this, _1, _2, _3, _4);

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
  _clientPublishCallbackGroup =
      this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);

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

  // Create /cmd_vel channel with geometry_msgs/msg/Twist schema
  foxglove::Schema twistSchema;
  twistSchema.name = "geometry_msgs/msg/Twist";
  twistSchema.encoding = "ros2msg";
  std::string twistMsgDef = "geometry_msgs/Vector3 linear\n"
                            "geometry_msgs/Vector3 angular\n"
                            "=================================================="
                            "==============================\n"
                            "MSG: geometry_msgs/msg/Vector3\n"
                            "float64 x\n"
                            "float64 y\n"
                            "float64 z\n";

  twistSchema.data = reinterpret_cast<const std::byte *>(twistMsgDef.data());
  twistSchema.data_len = twistMsgDef.size();
  // twistSchema.data = nullptr;
  // twistSchema.data_len = 0;

  auto cmdVelChannelResult = foxglove::RawChannel::create(
      "/cmd_vel", "cdr", std::make_optional(twistSchema), _context);

  if (cmdVelChannelResult.has_value()) {
    ChannelId cmdVelChannelId = cmdVelChannelResult.value().id();
    _channels.emplace(cmdVelChannelId, std::move(cmdVelChannelResult.value()));
    RCLCPP_INFO(this->get_logger(), "Channel %lu created for /cmd_vel",
                cmdVelChannelId);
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

void MyBridge::clientAdvertise(ClientId clientId,
                               const foxglove::ClientChannel &channel) {
  std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);

  ChannelAndClientId key = {channel.id, clientId};
  const std::string topicName = std::string(channel.topic);
  const std::string topicType = std::string(channel.schema_name);
  const std::string encoding = std::string(channel.encoding);

  if (_clientAdvertisedTopics.find(key) != _clientAdvertisedTopics.end()) {
    throw std::runtime_error("Client " + std::to_string(clientId) +
                             " already advertised channel " +
                             std::to_string(channel.id));
  }

  if (topicType.empty()) {
    throw std::runtime_error(
        "Client " + std::to_string(clientId) + " advertised channel " +
        std::to_string(channel.id) + " with empty schema name");
  }

  if (encoding == "json") {
    auto parserIt = _jsonParsers.find(topicType);
    if (parserIt == _jsonParsers.end()) {
      std::string schema = "";

      if (channel.schema_len > 0 && channel.schema != nullptr) {
        schema = std::string(reinterpret_cast<const char *>(channel.schema),
                             channel.schema_len);
      } else {
        RCLCPP_WARN(this->get_logger(),
                    "No schema provided for %s, using empty schema",
                    topicType.c_str());
      }

      auto parser = std::make_shared<RosMsgParser::Parser>(
          topicName, RosMsgParser::ROSType(topicType), schema);
      _jsonParsers.insert({topicType, parser});

      RCLCPP_INFO(this->get_logger(), "Registered JSON parser for %s",
                  topicType.c_str());
    }
  }

  try {
    const auto otherPublishers = get_publishers_info_by_topic(topicName);
    const auto otherPublisherIt = std::find_if(
        otherPublishers.begin(), otherPublishers.end(),
        [this](const rclcpp::TopicEndpointInfo &endpoint) {
          return endpoint.node_name() != this->get_name() ||
                 endpoint.node_namespace() != this->get_namespace();
        });

    rclcpp::QoS qos = (otherPublisherIt == otherPublishers.end())
                          ? rclcpp::SystemDefaultsQoS()
                          : otherPublisherIt->qos_profile();

    if (qos.history() == rclcpp::HistoryPolicy::Unknown) {
      qos.history(rclcpp::HistoryPolicy::SystemDefault);
    }

    rclcpp::PublisherOptions publisherOptions{};
    publisherOptions.callback_group = _clientPublishCallbackGroup;

    auto publisher = this->create_generic_publisher(topicName, topicType, qos,
                                                    publisherOptions);

    RCLCPP_INFO(
        this->get_logger(),
        "Client %d advertising \"%s\" (%s) on channel %d with encoding \"%s\"",
        clientId, topicName.c_str(), topicType.c_str(), channel.id,
        encoding.c_str());

    ClientAdvertisement ad{std::move(publisher), topicName, topicType,
                           encoding};
    _clientAdvertisedTopics.emplace(key, std::move(ad));

  } catch (const std::exception &ex) {
    throw std::runtime_error("Failed to create publisher for channel " +
                             std::to_string(channel.id) + ": " + ex.what());
  }
}

void MyBridge::clientUnadvertise(ClientId clientId, ChannelId clientChannelId) {
  std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);

  ChannelAndClientId key = {clientChannelId, clientId};

  auto it = _clientAdvertisedTopics.find(key);
  if (it == _clientAdvertisedTopics.end()) {
    throw std::runtime_error("Ignoring client unadvertisement from client " +
                             std::to_string(clientId) +
                             " for unknown channel " +
                             std::to_string(clientChannelId));
  }

  const auto &publisher = it->second.publisher;
  RCLCPP_INFO(
      this->get_logger(),
      "Client %d no longer advertising %s (%zu subscribers) on channel %lu",
      clientId, publisher->get_topic_name(),
      publisher->get_subscription_count(), clientChannelId);

  _clientAdvertisedTopics.erase(it);

  if (!_shuttingDown && rclcpp::ok()) {
    this->create_wall_timer(1s, []() {});
  }
}

void MyBridge::clientMessage(ClientId clientId, ChannelId clientChannelId,
                             const std::byte *data, size_t dataLen) {
  rclcpp::GenericPublisher::SharedPtr publisher;
  std::string encoding;
  std::string schemaName;

  {
    const ChannelAndClientId key = {clientChannelId, clientId};
    std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);

    auto it = _clientAdvertisedTopics.find(key);
    if (it == _clientAdvertisedTopics.end()) {
      throw std::runtime_error(
          "Dropping message from client " + std::to_string(clientId) +
          " for unknown channel " + std::to_string(clientChannelId));
    }

    publisher = it->second.publisher;
    encoding = it->second.encoding;
    schemaName = it->second.topicType;
  }

  auto publishMessage = [publisher, this](const void *data, size_t size) {
    rclcpp::SerializedMessage serializedMessage{size};
    auto &rclSerializedMsg = serializedMessage.get_rcl_serialized_message();
    std::memcpy(rclSerializedMsg.buffer, data, size);
    rclSerializedMsg.buffer_length = size;

    if (!publisher->can_loan_messages()) {
      publisher->publish(serializedMessage);
    } else {
      publisher->publish_as_loaned_msg(serializedMessage);
    }
  };

  if (encoding == "cdr") {
    publishMessage(data, dataLen);

  } else if (encoding == "json") {
    std::shared_ptr<RosMsgParser::Parser> parser;

    {
      std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);
      auto parserIt = _jsonParsers.find(schemaName);
      if (parserIt != _jsonParsers.end()) {
        parser = parserIt->second;
      }
    }

    if (!parser) {
      throw std::runtime_error("No parser found for schema " + schemaName);
    }

    thread_local RosMsgParser::ROS2_Serializer serializer;
    serializer.reset();

    const std::string jsonMessage(reinterpret_cast<const char *>(data),
                                  dataLen);

    try {
      parser->serializeFromJson(jsonMessage, &serializer);
      publishMessage(serializer.getBufferData(), serializer.getBufferSize());

    } catch (const std::exception &ex) {
      throw std::runtime_error("Failed to parse JSON message: " +
                               std::string(ex.what()));
    }

  } else {
    throw std::runtime_error("Unknown encoding: " + encoding);
  }
}

} // namespace my_foxglove_bridge
