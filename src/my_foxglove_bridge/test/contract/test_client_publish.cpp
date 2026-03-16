#include "my_foxglove_bridge/bridge_server.hpp"

#include <gtest/gtest.h>
#include <rclcpp/serialization.hpp>
#include <std_msgs/msg/string.hpp>

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <vector>

namespace my_foxglove_bridge {
namespace {

std::atomic<std::uint16_t> g_next_contract_publish_port{9600};

auto next_test_port() -> std::uint16_t {
  return g_next_contract_publish_port.fetch_add(1U);
}

auto serialize_string_message(const std_msgs::msg::String& message) -> std::vector<std::uint8_t> {
  rclcpp::Serialization<std_msgs::msg::String> serializer;
  rclcpp::SerializedMessage serialized;
  serializer.serialize_message(&message, &serialized);
  const auto& raw = serialized.get_rcl_serialized_message();
  return {raw.buffer, raw.buffer + raw.buffer_length};
}

class BridgeServerClientPublishContractTest : public ::testing::Test {
protected:
  static void SetUpTestSuite() {
    if (!rclcpp::ok()) {
      int argc = 0;
      rclcpp::init(argc, nullptr);
    }
  }

  static void TearDownTestSuite() {
    if (rclcpp::ok()) {
      rclcpp::shutdown();
    }
  }

  void SetUp() override {
    BridgeConfig config;
    config.port = next_test_port();
    config.topic_discovery_interval_ms = 200;

    server_ = std::make_shared<BridgeServer>(config);
    executor_ =
        std::make_unique<rclcpp::executors::MultiThreadedExecutor>(rclcpp::ExecutorOptions(), 2U);
    executor_->add_node(server_);
    executor_thread_ = std::thread([this]() { executor_->spin(); });
    server_->start();
  }

  void TearDown() override {
    executor_->cancel();
    if (executor_thread_.joinable()) {
      executor_thread_.join();
    }
    executor_->remove_node(server_);
    server_->stop();
    server_.reset();
    executor_.reset();
  }

  std::shared_ptr<BridgeServer> server_;
  std::unique_ptr<rclcpp::executors::MultiThreadedExecutor> executor_;
  std::thread executor_thread_;
};

TEST_F(BridgeServerClientPublishContractTest, HandlesAdvertisePublishAndUnadvertiseLifecycle) {
  ASSERT_TRUE(server_->handle_client_advertise_for_test(9U, 81U, "/publish_contract",
                                                        "std_msgs/msg/String", "cdr"));

  std_msgs::msg::String message;
  message.data = "publish contract";
  const auto payload = serialize_string_message(message);

  ASSERT_TRUE(server_->handle_client_message_for_test(9U, 81U, payload));

  const auto publish_stats = server_->client_publish_stats(9U);
  EXPECT_EQ(publish_stats.accepted_messages, 1U);
  EXPECT_EQ(publish_stats.rejected_messages, 0U);
  EXPECT_EQ(server_->topic_inbound_count("/publish_contract"), 1U);

  EXPECT_TRUE(server_->handle_client_unadvertise_for_test(9U, 81U));
  EXPECT_FALSE(server_->handle_client_message_for_test(9U, 81U, payload));

  const auto after_unadvertise_stats = server_->client_publish_stats(9U);
  EXPECT_GE(after_unadvertise_stats.rejected_messages, 1U);
}

TEST_F(BridgeServerClientPublishContractTest, RejectsInvalidAdvertiseMetadata) {
  EXPECT_FALSE(
      server_->handle_client_advertise_for_test(10U, 90U, "", "std_msgs/msg/String", "cdr"));
  EXPECT_FALSE(server_->handle_client_advertise_for_test(10U, 91U, "/invalid_encoding",
                                                         "std_msgs/msg/String", "invalid"));
}

}  // namespace
}  // namespace my_foxglove_bridge
