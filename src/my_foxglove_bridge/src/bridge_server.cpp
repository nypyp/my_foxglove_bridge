#include "my_foxglove_bridge/bridge_server.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstring>
#include <exception>
#include <foxglove/channel.hpp>
#include <foxglove/schema.hpp>
#include <rclcpp/create_timer.hpp>
#include <rclcpp/generic_publisher.hpp>
#include <rclcpp/generic_subscription.hpp>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <unordered_set>
#include <utility>

namespace {

// NOLINTNEXTLINE
void log_startup_message(const rclcpp::Logger& logger, const std::string& message) {
  RCLCPP_INFO(logger, "%s", message.c_str());
}

}  // namespace

namespace my_foxglove_bridge {

namespace {

struct SubscriptionKey {
  std::uint64_t channel_id;
  std::uint32_t client_id;

  auto operator==(const SubscriptionKey& other) const noexcept -> bool {
    return channel_id == other.channel_id && client_id == other.client_id;
  }
};

struct SubscriptionKeyHash {
  auto operator()(const SubscriptionKey& key) const noexcept -> std::size_t {
    return std::hash<std::uint64_t>{}(key.channel_id) ^
           (std::hash<std::uint32_t>{}(key.client_id) << 1U);
  }
};

auto is_hidden_topic(const std::string& topic_name) -> bool {
  return !topic_name.empty() &&
         (topic_name.front() == '_' || topic_name.find("/_") != std::string::npos);
}

}  // namespace

struct BridgeServer::ChannelRecord {
  AdvertisedChannel advertised_channel;
  foxglove::RawChannel channel;
  std::unordered_map<SubscriptionKey, rclcpp::GenericSubscription::SharedPtr, SubscriptionKeyHash>
      subscriptions;

  ChannelRecord(AdvertisedChannel channel_snapshot, foxglove::RawChannel raw_channel)
      : advertised_channel(std::move(channel_snapshot)), channel(std::move(raw_channel)) {}
};

BridgeServer::BridgeServer(BridgeConfig config, const rclcpp::NodeOptions& options)
    : rclcpp::Node("bridge_server", options), config_(std::move(config)), codec_(schema_cache_),
      server_context_(foxglove::Context::create()),
      discovery_callback_group_(this->create_callback_group(rclcpp::CallbackGroupType::Reentrant)),
      client_callback_group_(
          this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive)) {
  create_websocket_server();
}

BridgeServer::~BridgeServer() {
  stop();
}

void BridgeServer::start() {
  if (started_) {
    return;
  }

  create_discovery_timer();
  refresh_advertised_topics();
  started_ = true;
  log_startup_banner();
}

void BridgeServer::stop() {
  if (discovery_timer_) {
    discovery_timer_->cancel();
  }

  std::lock_guard<std::mutex> lock(state_mutex_);
  for (auto& [channel_id, record] : channels_) {
    static_cast<void>(channel_id);
    record->channel.close();
  }
  channels_.clear();
  channel_ids_by_topic_.clear();
  topic_outbound_counts_.clear();
  client_ids_by_sink_.clear();
  active_subscriptions_.clear();
  client_publishers_.clear();
  client_publish_topic_names_.clear();
  client_publish_topic_types_.clear();
  client_publish_encodings_.clear();
  topic_inbound_counts_.clear();
  client_publish_stats_.clear();

  if (server_) {
    static_cast<void>(server_->stop());
    server_.reset();
  }
  started_ = false;
}

void BridgeServer::refresh_advertised_topics() {
  const auto topic_names_and_types = get_topic_names_and_types();
  std::unordered_set<std::string> latest_topic_keys;

  for (const auto& [topic_name, topic_types] : topic_names_and_types) {
    if (is_hidden_topic(topic_name)) {
      continue;
    }

    for (const auto& topic_type : topic_types) {
      const auto topic_key = make_topic_key(topic_name, topic_type);
      latest_topic_keys.insert(topic_key);
      if (!find_channel_id(topic_name, topic_type).has_value()) {
        advertise_topic(topic_name, topic_type);
      }
    }
  }

  std::vector<std::uint64_t> channel_ids_to_remove;
  {
    std::lock_guard<std::mutex> lock(state_mutex_);
    for (const auto& [channel_id, record] : channels_) {
      const auto topic_key = make_topic_key(record->advertised_channel.topic_name,
                                            record->advertised_channel.topic_type);
      if (latest_topic_keys.find(topic_key) == latest_topic_keys.end()) {
        channel_ids_to_remove.push_back(channel_id);
      }
    }
  }

  for (const auto channel_id : channel_ids_to_remove) {
    remove_channel(channel_id);
  }
}

auto BridgeServer::started() const noexcept -> bool {
  return started_;
}

auto BridgeServer::config() const noexcept -> const BridgeConfig& {
  return config_;
}

auto BridgeServer::discovery_callback_group_type() const noexcept -> rclcpp::CallbackGroupType {
  return discovery_callback_group_->type();
}

auto BridgeServer::client_callback_group_type() const noexcept -> rclcpp::CallbackGroupType {
  return client_callback_group_->type();
}

auto BridgeServer::recommended_executor_threads() noexcept -> std::size_t {
  const auto hardware_threads = std::thread::hardware_concurrency();
  const std::size_t available_threads = hardware_threads == 0 ? 2U : hardware_threads;
  return std::clamp<std::size_t>(available_threads, 2U, 4U);
}

auto BridgeServer::status_summary() const -> std::string {
  std::ostringstream stream;
  stream << config_.host << ':' << config_.port << " (" << to_string(config_.ros_to_ws_encoding)
         << ")";
  return stream.str();
}

auto BridgeServer::server_port() const noexcept -> std::uint16_t {
  return config_.port;
}

auto BridgeServer::advertised_channels() const -> std::vector<AdvertisedChannel> {
  std::vector<AdvertisedChannel> snapshot;
  std::lock_guard<std::mutex> lock(state_mutex_);
  snapshot.reserve(channels_.size());
  for (const auto& [channel_id, record] : channels_) {
    static_cast<void>(channel_id);
    snapshot.push_back(record->advertised_channel);
  }
  return snapshot;
}

auto BridgeServer::find_channel_id(const std::string& topic_name, const std::string& topic_type)
    const -> std::optional<std::uint64_t> {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto topic_key = make_topic_key(topic_name, topic_type);
  const auto iterator = channel_ids_by_topic_.find(topic_key);
  if (iterator == channel_ids_by_topic_.end()) {
    return std::nullopt;
  }
  return iterator->second;
}

auto BridgeServer::active_subscription_count() const -> std::size_t {
  std::lock_guard<std::mutex> lock(state_mutex_);
  std::size_t total = 0;
  for (const auto& [channel_id, record] : channels_) {
    static_cast<void>(channel_id);
    total += record->subscriptions.size();
  }
  return total;
}

auto BridgeServer::connected_client_count() const -> std::size_t {
  std::lock_guard<std::mutex> lock(state_mutex_);
  return connected_clients_;
}

auto BridgeServer::topic_outbound_count(const std::string& topic_name) const -> std::uint64_t {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto iterator = topic_outbound_counts_.find(topic_name);
  return iterator == topic_outbound_counts_.end() ? 0U : iterator->second;
}

auto BridgeServer::client_frame_stats(const std::uint32_t client_id) const -> ClientFrameStats {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto iterator = client_frame_stats_.find(client_id);
  return iterator == client_frame_stats_.end() ? ClientFrameStats{} : iterator->second;
}

auto BridgeServer::topic_inbound_count(const std::string& topic_name) const -> std::uint64_t {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto iterator = topic_inbound_counts_.find(topic_name);
  return iterator == topic_inbound_counts_.end() ? 0U : iterator->second;
}

auto BridgeServer::client_publish_stats(const std::uint32_t client_id) const -> ClientPublishStats {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto iterator = client_publish_stats_.find(client_id);
  return iterator == client_publish_stats_.end() ? ClientPublishStats{} : iterator->second;
}

auto BridgeServer::handle_subscribe_for_test(const std::uint64_t channel_id,
                                             const std::uint32_t client_id,
                                             const std::uint64_t sink_id) -> bool {
  return subscribe_client(channel_id, client_id, sink_id);
}

auto BridgeServer::handle_unsubscribe_for_test(const std::uint64_t channel_id,
                                               const std::uint32_t client_id) -> bool {
  return unsubscribe_client(channel_id, client_id);
}

auto BridgeServer::handle_client_advertise_for_test(const std::uint32_t client_id,
                                                    const std::uint32_t channel_id,
                                                    const std::string& topic_name,
                                                    const std::string& topic_type,
                                                    const std::string& encoding) -> bool {
  foxglove::ClientChannel channel;
  channel.id = channel_id;
  channel.topic = topic_name;
  channel.schema_name = topic_type;
  channel.encoding = encoding;
  try {
    client_advertise(client_id, channel);
  } catch (const std::exception&) {
    return false;
  }
  return true;
}

auto BridgeServer::handle_client_unadvertise_for_test(const std::uint32_t client_id,
                                                      const std::uint32_t channel_id) -> bool {
  try {
    client_unadvertise(client_id, channel_id);
  } catch (const std::exception&) {
    return false;
  }
  return true;
}

auto BridgeServer::handle_client_message_for_test(
    const std::uint32_t client_id, const std::uint32_t channel_id,
    const std::vector<std::uint8_t>& payload) -> bool {
  try {
    client_message(client_id, channel_id, reinterpret_cast<const std::byte*>(payload.data()),
                   payload.size());
  } catch (const std::exception&) {
    return false;
  }
  return true;
}

void BridgeServer::create_discovery_timer() {
  discovery_timer_ = rclcpp::create_wall_timer(
      std::chrono::milliseconds(config_.topic_discovery_interval_ms),
      [this]() { on_discovery_tick(); }, discovery_callback_group_,
      this->get_node_base_interface().get(), this->get_node_timers_interface().get());
}

void BridgeServer::create_websocket_server() {
  foxglove::WebSocketServerOptions options;
  options.context = server_context_;
  options.name = "my_foxglove_bridge";
  options.host = config_.host;
  options.port = config_.port;
  options.supported_encodings = {"cdr", "json"};
  options.capabilities = foxglove::WebSocketServerCapabilities::ClientPublish;
  options.callbacks.onSubscribe = [this](const std::uint64_t channel_id,
                                         const foxglove::ClientMetadata& client) {
    subscribe(channel_id, client);
  };
  options.callbacks.onUnsubscribe = [this](const std::uint64_t channel_id,
                                           const foxglove::ClientMetadata& client) {
    unsubscribe(channel_id, client);
  };
  options.callbacks.onClientConnect = [this]() { on_client_connect(); };
  options.callbacks.onClientDisconnect = [this]() { on_client_disconnect(); };
  options.callbacks.onClientAdvertise = [this](const std::uint32_t client_id,
                                               const foxglove::ClientChannel& channel) {
    client_advertise(client_id, channel);
  };
  options.callbacks.onClientUnadvertise = [this](const std::uint32_t client_id,
                                                 const std::uint32_t channel_id) {
    client_unadvertise(client_id, channel_id);
  };
  options.callbacks.onMessageData =
      [this](const std::uint32_t client_id, const std::uint32_t channel_id, const std::byte* data,
             const std::size_t data_len) { client_message(client_id, channel_id, data, data_len); };

  auto server_result = foxglove::WebSocketServer::create(std::move(options));
  if (!server_result.has_value()) {
    throw std::runtime_error(std::string("failed to create websocket server: ") +
                             foxglove::strerror(server_result.error()));
  }

  server_ = std::make_unique<foxglove::WebSocketServer>(std::move(server_result.value()));
  config_.port = server_->port();
}

void BridgeServer::log_startup_banner() const {
  std::ostringstream startup_message;
  startup_message << "Bridge server listening on " << config_.host << ':' << config_.port
                  << " with outbound encoding " << to_string(config_.ros_to_ws_encoding)
                  << " and max_clients=" << config_.max_clients;
  log_startup_message(get_logger(), startup_message.str());
}

void BridgeServer::on_discovery_tick() {
  refresh_advertised_topics();
}

void BridgeServer::subscribe(const std::uint64_t channel_id,
                             const foxglove::ClientMetadata& client) {
  subscribe_client(channel_id, client.id, client.sink_id);
}

void BridgeServer::unsubscribe(const std::uint64_t channel_id,
                               const foxglove::ClientMetadata& client) {
  unsubscribe_client(channel_id, client.id);
}

void BridgeServer::on_client_connect() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  ++connected_clients_;
  if (connected_clients_ > config_.max_clients) {
    RCLCPP_WARN(get_logger(), "Connected clients (%zu) exceeded configured max_clients (%u)",
                connected_clients_, config_.max_clients);
  }
}

void BridgeServer::on_client_disconnect() {
  std::lock_guard<std::mutex> lock(state_mutex_);
  if (connected_clients_ > 0U) {
    --connected_clients_;
  }
}

void BridgeServer::client_advertise(const std::uint32_t client_id,
                                    const foxglove::ClientChannel& channel) {
  const std::uint64_t key = (static_cast<std::uint64_t>(client_id) << 32U) | channel.id;

  {
    std::lock_guard<std::mutex> lock(state_mutex_);
    if (client_publishers_.find(key) != client_publishers_.end()) {
      throw std::runtime_error("duplicate client advertise for channel");
    }
  }

  const std::string topic_name(channel.topic);
  const std::string topic_type(channel.schema_name);
  const std::string encoding(channel.encoding);
  if (topic_name.empty() || topic_type.empty()) {
    throw std::runtime_error("client advertise requires non-empty topic and schema");
  }
  if (encoding != "json" && encoding != "cdr") {
    throw std::runtime_error("client advertise encoding must be cdr or json");
  }

  const auto publisher_infos = get_publishers_info_by_topic(topic_name);
  auto matching_publisher =
      std::find_if(publisher_infos.begin(), publisher_infos.end(),
                   [this](const rclcpp::TopicEndpointInfo& endpoint) {
                     return endpoint.node_name() != this->get_name() ||
                            endpoint.node_namespace() != this->get_namespace();
                   });
  auto qos = matching_publisher == publisher_infos.end() ? rclcpp::SystemDefaultsQoS()
                                                         : matching_publisher->qos_profile();
  if (qos.history() == rclcpp::HistoryPolicy::Unknown) {
    qos.history(rclcpp::HistoryPolicy::SystemDefault);
  }

  rclcpp::PublisherOptions publisher_options{};
  publisher_options.callback_group = client_callback_group_;
  auto publisher = create_generic_publisher(topic_name, topic_type, qos, publisher_options);

  std::lock_guard<std::mutex> lock(state_mutex_);
  client_publishers_[key] = std::move(publisher);
  client_publish_topic_names_[key] = topic_name;
  client_publish_topic_types_[key] = topic_type;
  client_publish_encodings_[key] = encoding;
}

void BridgeServer::client_unadvertise(const std::uint32_t client_id,
                                      const std::uint32_t channel_id) {
  const std::uint64_t key = (static_cast<std::uint64_t>(client_id) << 32U) | channel_id;
  std::lock_guard<std::mutex> lock(state_mutex_);
  client_publishers_.erase(key);
  client_publish_topic_names_.erase(key);
  client_publish_topic_types_.erase(key);
  client_publish_encodings_.erase(key);
}

void BridgeServer::client_message(const std::uint32_t client_id, const std::uint32_t channel_id,
                                  const std::byte* data, const std::size_t data_len) {
  const std::uint64_t key = (static_cast<std::uint64_t>(client_id) << 32U) | channel_id;
  rclcpp::GenericPublisher::SharedPtr publisher;
  std::string topic_name;
  std::string topic_type;
  std::string encoding;
  {
    std::lock_guard<std::mutex> lock(state_mutex_);
    const auto publisher_it = client_publishers_.find(key);
    if (publisher_it == client_publishers_.end()) {
      ++client_publish_stats_[client_id].rejected_messages;
      throw std::runtime_error("client message for unknown channel");
    }
    publisher = publisher_it->second;
    topic_name = client_publish_topic_names_[key];
    topic_type = client_publish_topic_types_[key];
    encoding = client_publish_encodings_[key];
  }

  std::vector<std::uint8_t> payload;
  if (encoding == "cdr") {
    payload.assign(reinterpret_cast<const std::uint8_t*>(data),
                   reinterpret_cast<const std::uint8_t*>(data) + data_len);
  } else if (encoding == "json") {
    const std::string json_payload(reinterpret_cast<const char*>(data), data_len);
    payload = codec_.decode_json(topic_type, json_payload);
  } else {
    std::lock_guard<std::mutex> lock(state_mutex_);
    ++client_publish_stats_[client_id].rejected_messages;
    throw std::runtime_error("client message used unsupported encoding");
  }

  rclcpp::SerializedMessage serialized_message(payload.size());
  auto& raw_serialized = serialized_message.get_rcl_serialized_message();
  std::memcpy(raw_serialized.buffer, payload.data(), payload.size());
  raw_serialized.buffer_length = payload.size();

  try {
    publisher->publish(serialized_message);
  } catch (const std::exception&) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    ++client_publish_stats_[client_id].rejected_messages;
    throw;
  }

  std::lock_guard<std::mutex> lock(state_mutex_);
  ++client_publish_stats_[client_id].accepted_messages;
  ++topic_inbound_counts_[topic_name];
}

auto BridgeServer::subscribe_client(const std::uint64_t channel_id, const std::uint32_t client_id,
                                    const std::optional<std::uint64_t> sink_id) -> bool {
  if (!sink_id.has_value()) {
    RCLCPP_ERROR(get_logger(), "Client %u attempted to subscribe without a sink id", client_id);
    return false;
  }

  AdvertisedChannel channel_snapshot;
  {
    std::lock_guard<std::mutex> lock(state_mutex_);
    const auto channel_iterator = channels_.find(channel_id);
    if (channel_iterator == channels_.end()) {
      RCLCPP_ERROR(get_logger(), "Subscribe requested for unknown channel %lu", channel_id);
      return false;
    }

    const SubscriptionKey subscription_key{channel_id, client_id};
    if (channel_iterator->second->subscriptions.find(subscription_key) !=
        channel_iterator->second->subscriptions.end()) {
      return true;
    }

    channel_snapshot = channel_iterator->second->advertised_channel;
  }

  rclcpp::SubscriptionOptions subscription_options;
  subscription_options.callback_group = client_callback_group_;
  auto subscription = create_generic_subscription(
      channel_snapshot.topic_name, channel_snapshot.topic_type,
      determine_qos(channel_snapshot.topic_name),
      [this, channel_id, client_id,
       sink_id = *sink_id](std::shared_ptr<const rclcpp::SerializedMessage> message) {
        handle_ros_message(channel_id, client_id, sink_id, std::move(message));
      },
      subscription_options);

  std::lock_guard<std::mutex> lock(state_mutex_);
  auto channel_iterator = channels_.find(channel_id);
  if (channel_iterator == channels_.end()) {
    return false;
  }

  const SubscriptionKey subscription_key{channel_id, client_id};
  channel_iterator->second->subscriptions.emplace(subscription_key, std::move(subscription));
  active_subscriptions_.emplace(*sink_id, client_id);
  client_ids_by_sink_[*sink_id] = client_id;
  return true;
}

auto BridgeServer::unsubscribe_client(const std::uint64_t channel_id,
                                      const std::uint32_t client_id) -> bool {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto channel_iterator = channels_.find(channel_id);
  if (channel_iterator == channels_.end()) {
    return false;
  }

  const SubscriptionKey subscription_key{channel_id, client_id};
  const auto subscription_iterator = channel_iterator->second->subscriptions.find(subscription_key);
  if (subscription_iterator == channel_iterator->second->subscriptions.end()) {
    return false;
  }

  std::uint64_t sink_id_to_remove = 0;
  bool found_sink = false;
  for (const auto& [sink_id, tracked_client_id] : client_ids_by_sink_) {
    if (tracked_client_id == client_id) {
      sink_id_to_remove = sink_id;
      found_sink = true;
      break;
    }
  }
  if (found_sink) {
    active_subscriptions_.erase(sink_id_to_remove);
    client_ids_by_sink_.erase(sink_id_to_remove);
  }

  channel_iterator->second->subscriptions.erase(subscription_iterator);
  return true;
}

void BridgeServer::advertise_topic(const std::string& topic_name, const std::string& topic_type) {
  const auto& schema = schema_cache_.get_or_create(topic_type);

  std::optional<foxglove::Schema> channel_schema = foxglove::Schema{
      schema.schema_name, schema.schema_encoding,
      reinterpret_cast<const std::byte*>(schema.schema_text.data()), schema.schema_text.size()};
  if (schema.schema_text.empty()) {
    channel_schema = std::nullopt;
  }

  auto channel_result = foxglove::RawChannel::create(
      topic_name, to_string(config_.ros_to_ws_encoding), channel_schema, server_context_);
  if (!channel_result.has_value()) {
    RCLCPP_ERROR(get_logger(), "Failed to advertise topic %s (%s): %s", topic_name.c_str(),
                 topic_type.c_str(), foxglove::strerror(channel_result.error()));
    return;
  }

  const auto channel_id = channel_result.value().id();
  AdvertisedChannel channel_snapshot;
  channel_snapshot.id = channel_id;
  channel_snapshot.topic_name = topic_name;
  channel_snapshot.topic_type = topic_type;
  channel_snapshot.encoding = to_string(config_.ros_to_ws_encoding);

  std::lock_guard<std::mutex> lock(state_mutex_);
  channel_ids_by_topic_[make_topic_key(topic_name, topic_type)] = channel_id;
  channels_.emplace(channel_id, std::make_unique<ChannelRecord>(std::move(channel_snapshot),
                                                                std::move(channel_result.value())));
}

void BridgeServer::remove_channel(const std::uint64_t channel_id) {
  std::lock_guard<std::mutex> lock(state_mutex_);
  const auto iterator = channels_.find(channel_id);
  if (iterator == channels_.end()) {
    return;
  }

  channel_ids_by_topic_.erase(make_topic_key(iterator->second->advertised_channel.topic_name,
                                             iterator->second->advertised_channel.topic_type));
  iterator->second->channel.close();
  channels_.erase(iterator);
}

void BridgeServer::handle_ros_message(const std::uint64_t channel_id, const std::uint32_t client_id,
                                      const std::uint64_t sink_id,
                                      std::shared_ptr<const rclcpp::SerializedMessage> message) {
  std::vector<std::uint8_t> payload;
  foxglove::RawChannel* channel = nullptr;
  std::string topic_name;
  std::string topic_type;

  {
    std::lock_guard<std::mutex> lock(state_mutex_);
    const auto iterator = channels_.find(channel_id);
    if (iterator == channels_.end()) {
      return;
    }

    channel = &iterator->second->channel;
    topic_name = iterator->second->advertised_channel.topic_name;
    topic_type = iterator->second->advertised_channel.topic_type;
  }

  const auto& serialized_message = message->get_rcl_serialized_message();
  const auto* buffer_begin = serialized_message.buffer;
  payload.assign(buffer_begin, buffer_begin + serialized_message.buffer_length);

  if (config_.ros_to_ws_encoding == OutboundEncoding::kJson) {
    const auto json_payload = codec_.encode_json(topic_type, payload);
    payload.assign(json_payload.begin(), json_payload.end());
  } else {
    payload = RosMessageCodec::encode_cdr(payload);
  }

  const auto error =
      channel->log(reinterpret_cast<const std::byte*>(payload.data()), payload.size(),
                   static_cast<std::uint64_t>(now().nanoseconds()), sink_id);

  std::lock_guard<std::mutex> lock(state_mutex_);
  auto& frame_stats = client_frame_stats_[client_id];
  auto& outbound_count = topic_outbound_counts_[topic_name];
  if (error == foxglove::FoxgloveError::Ok) {
    ++frame_stats.sent_frames;
    ++outbound_count;
  } else {
    ++frame_stats.failed_frames;
    RCLCPP_WARN(get_logger(), "Failed to publish frame for %s to client %u: %s", topic_name.c_str(),
                client_id, foxglove::strerror(error));
  }
}

auto BridgeServer::determine_qos(const std::string& topic_name) const -> rclcpp::QoS {
  const auto publisher_infos = get_publishers_info_by_topic(topic_name);
  if (!publisher_infos.empty()) {
    auto qos = publisher_infos.front().qos_profile();
    if (qos.history() == rclcpp::HistoryPolicy::Unknown) {
      qos.history(rclcpp::HistoryPolicy::SystemDefault);
    }
    return qos;
  }
  return rclcpp::QoS(rclcpp::KeepLast(10));
}

auto BridgeServer::make_topic_key(const std::string& topic_name,
                                  const std::string& topic_type) -> std::string {
  return topic_name + '\n' + topic_type;
}

}  // namespace my_foxglove_bridge
