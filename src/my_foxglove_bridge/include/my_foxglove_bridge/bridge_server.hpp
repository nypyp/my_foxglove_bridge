#pragma once

#include "my_foxglove_bridge/bridge_config.hpp"
#include "my_foxglove_bridge/ros_message_codec.hpp"
#include "my_foxglove_bridge/ros_type_support_cache.hpp"
#include "my_foxglove_bridge/visibility_control.hpp"

#include <foxglove/context.hpp>
#include <foxglove/server.hpp>
#include <rclcpp/rclcpp.hpp>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace my_foxglove_bridge {

struct AdvertisedChannel {
  std::uint64_t id{0};
  std::string topic_name;
  std::string topic_type;
  std::string encoding;
};

struct ClientFrameStats {
  std::uint64_t sent_frames{0};
  std::uint64_t failed_frames{0};
};

struct ClientPublishStats {
  std::uint64_t accepted_messages{0};
  std::uint64_t rejected_messages{0};
};

class MY_FOXGLOVE_BRIDGE_PUBLIC BridgeServer : public rclcpp::Node {
public:
  explicit BridgeServer(BridgeConfig config,
                        const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
  ~BridgeServer() override;

  void start();
  void stop();
  void refresh_advertised_topics();

  auto started() const noexcept -> bool;
  auto config() const noexcept -> const BridgeConfig&;
  auto discovery_callback_group_type() const noexcept -> rclcpp::CallbackGroupType;
  auto client_callback_group_type() const noexcept -> rclcpp::CallbackGroupType;
  static auto recommended_executor_threads() noexcept -> std::size_t;
  auto status_summary() const -> std::string;
  auto server_port() const noexcept -> std::uint16_t;
  auto advertised_channels() const -> std::vector<AdvertisedChannel>;
  auto find_channel_id(const std::string& topic_name,
                       const std::string& topic_type) const -> std::optional<std::uint64_t>;
  auto active_subscription_count() const -> std::size_t;
  auto connected_client_count() const -> std::size_t;
  auto topic_outbound_count(const std::string& topic_name) const -> std::uint64_t;
  auto client_frame_stats(std::uint32_t client_id) const -> ClientFrameStats;
  auto handle_subscribe_for_test(std::uint64_t channel_id, std::uint32_t client_id,
                                 std::uint64_t sink_id) -> bool;
  auto handle_unsubscribe_for_test(std::uint64_t channel_id, std::uint32_t client_id) -> bool;
  auto handle_client_advertise_for_test(std::uint32_t client_id, std::uint32_t channel_id,
                                        const std::string& topic_name,
                                        const std::string& topic_type,
                                        const std::string& encoding) -> bool;
  auto handle_client_unadvertise_for_test(std::uint32_t client_id,
                                          std::uint32_t channel_id) -> bool;
  auto handle_client_message_for_test(std::uint32_t client_id, std::uint32_t channel_id,
                                      const std::vector<std::uint8_t>& payload) -> bool;
  auto topic_inbound_count(const std::string& topic_name) const -> std::uint64_t;
  auto client_publish_stats(std::uint32_t client_id) const -> ClientPublishStats;

private:
  struct ChannelRecord;

  void create_discovery_timer();
  void create_websocket_server();
  void log_startup_banner() const;
  void on_discovery_tick();
  void subscribe(std::uint64_t channel_id, const foxglove::ClientMetadata& client);
  void unsubscribe(std::uint64_t channel_id, const foxglove::ClientMetadata& client);
  void on_client_connect();
  void on_client_disconnect();
  void client_advertise(std::uint32_t client_id, const foxglove::ClientChannel& channel);
  void client_unadvertise(std::uint32_t client_id, std::uint32_t channel_id);
  void client_message(std::uint32_t client_id, std::uint32_t channel_id, const std::byte* data,
                      std::size_t data_len);
  auto subscribe_client(std::uint64_t channel_id, std::uint32_t client_id,
                        std::optional<std::uint64_t> sink_id) -> bool;
  auto unsubscribe_client(std::uint64_t channel_id, std::uint32_t client_id) -> bool;
  void advertise_topic(const std::string& topic_name, const std::string& topic_type);
  void remove_channel(std::uint64_t channel_id);
  void handle_ros_message(std::uint64_t channel_id, std::uint32_t client_id, std::uint64_t sink_id,
                          std::shared_ptr<const rclcpp::SerializedMessage> message);
  auto determine_qos(const std::string& topic_name) const -> rclcpp::QoS;
  static auto make_topic_key(const std::string& topic_name,
                             const std::string& topic_type) -> std::string;

  BridgeConfig config_;
  bool started_{false};
  RosTypeSupportCache schema_cache_;
  RosMessageCodec codec_;
  foxglove::Context server_context_;
  std::unique_ptr<foxglove::WebSocketServer> server_;
  rclcpp::CallbackGroup::SharedPtr discovery_callback_group_;
  rclcpp::CallbackGroup::SharedPtr client_callback_group_;
  rclcpp::TimerBase::SharedPtr discovery_timer_;
  mutable std::mutex state_mutex_;
  std::unordered_map<std::uint64_t, std::unique_ptr<ChannelRecord>> channels_;
  std::unordered_map<std::string, std::uint64_t> channel_ids_by_topic_;
  std::unordered_map<std::string, std::uint64_t> topic_outbound_counts_;
  std::unordered_map<std::uint32_t, ClientFrameStats> client_frame_stats_;
  std::unordered_map<std::uint64_t, std::uint32_t> client_ids_by_sink_;
  std::unordered_map<std::uint64_t, std::uint32_t> active_subscriptions_;
  std::unordered_map<std::uint64_t, rclcpp::GenericPublisher::SharedPtr> client_publishers_;
  std::unordered_map<std::uint64_t, std::string> client_publish_topic_names_;
  std::unordered_map<std::uint64_t, std::string> client_publish_topic_types_;
  std::unordered_map<std::uint64_t, std::string> client_publish_encodings_;
  std::unordered_map<std::string, std::uint64_t> topic_inbound_counts_;
  std::unordered_map<std::uint32_t, ClientPublishStats> client_publish_stats_;
  std::size_t connected_clients_{0};
};

}  // namespace my_foxglove_bridge
