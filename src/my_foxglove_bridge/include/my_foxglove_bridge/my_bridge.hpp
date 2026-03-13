#pragma once

#include <atomic>
#include <chrono>
#include <foxglove/channel.hpp>
#include <memory>
#include <rclcpp/generic_subscription.hpp>
#include <thread>
#include <unordered_map>

#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>
#include <rosx_introspection/ros_parser.hpp>
#include <std_msgs/msg/u_int32.hpp>

#include <foxglove/foxglove.hpp>
#include <foxglove/server.hpp>

namespace my_foxglove_bridge {

using ChannelId = uint64_t;
using ClientId = uint32_t;
using SinkId = uint64_t;

using ChannelAndClientId = std::pair<ChannelId, ClientId>;

struct PairHash {
  template <class T1, class T2>
  std::size_t operator()(const std::pair<T1, T2> &p) const {
    return std::hash<T1>()(p.first) ^ std::hash<T2>()(p.second);
  }
};

struct ClientAdvertisement {
  rclcpp::GenericPublisher::SharedPtr publisher;
  std::string topicName;
  std::string topicType;
  std::string encoding;
};

class MyBridge : public rclcpp::Node {
public:
  MyBridge(const rclcpp::NodeOptions &options = rclcpp::NodeOptions());
  ~MyBridge();

  foxglove::Context &getContext() { return _context; }

private:
  /// WebSocket Server
  foxglove::Context _context;
  std::unique_ptr<foxglove::WebSocketServer> _server;

  /// Channel
  std::unordered_map<ChannelId, foxglove::RawChannel> _channels;
  std::unordered_map<ChannelAndClientId, rclcpp::GenericSubscription::SharedPtr,
                     PairHash>
      _subscriptions;
  std::mutex _subscriptionsMutex;

  std::unordered_map<ChannelAndClientId, ClientAdvertisement, PairHash>
      _clientAdvertisedTopics;
  std::mutex _clientAdvertisementsMutex;

  std::unordered_map<std::string, std::shared_ptr<RosMsgParser::Parser>>
      _jsonParsers;

  /// callback group
  rclcpp::CallbackGroup::SharedPtr _subscriptionCallbackGroup;
  rclcpp::CallbackGroup::SharedPtr _clientPublishCallbackGroup;

  /// Ask loop
  std::unique_ptr<std::thread> _rosgraphPollThread;
  std::atomic<bool> _shuttingDown{false};

  /// Sim time
  bool _useSimTime = false;
  rclcpp::Subscription<rosgraph_msgs::msg::Clock>::SharedPtr _clockSubscription;

  /// Method
  void subscribe(ChannelId channelId, const foxglove::ClientMetadata &client);
  void unsubscribe(ChannelId channelId, const foxglove::ClientMetadata &client);
  void rosMessageHandler(ChannelId channelId, SinkId sinkId,
                         std::shared_ptr<const rclcpp::SerializedMessage> msg);

  void clientAdvertise(ClientId clientId,
                       const foxglove::ClientChannel &channel);
  void clientUnadvertise(ClientId clientId, ChannelId clientChannelId);
  void clientMessage(ClientId clientId, ChannelId clientChannelId,
                     const std::byte *data, size_t dataLen);
};

} // namespace my_foxglove_bridge
