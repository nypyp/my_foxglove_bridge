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

std::atomic<std::uint16_t> g_next_ws_to_ros_port{9700};

auto next_test_port() -> std::uint16_t {
  return g_next_ws_to_ros_port.fetch_add(1U);
}

auto serialize_string_message(const std_msgs::msg::String& message) -> std::vector<std::uint8_t> {
  rclcpp::Serialization<std_msgs::msg::String> serializer;
  rclcpp::SerializedMessage serialized;
  serializer.serialize_message(&message, &serialized);
  const auto& raw = serialized.get_rcl_serialized_message();
  return {raw.buffer, raw.buffer + raw.buffer_length};
}

class BridgeServerWsToRosUnitTest : public ::testing::Test {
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

TEST_F(BridgeServerWsToRosUnitTest, TracksInboundCountsAndClientPublishStats) {
  ASSERT_TRUE(server_->handle_client_advertise_for_test(21U, 33U, "/unit_inbound",
                                                        "std_msgs/msg/String", "cdr"));

  std_msgs::msg::String message;
  message.data = "from websocket";
  const auto cdr_payload = serialize_string_message(message);
  ASSERT_TRUE(server_->handle_client_message_for_test(21U, 33U, cdr_payload));

  const auto stats = server_->client_publish_stats(21U);
  EXPECT_EQ(stats.accepted_messages, 1U);
  EXPECT_EQ(stats.rejected_messages, 0U);
  EXPECT_EQ(server_->topic_inbound_count("/unit_inbound"), 1U);
}

TEST_F(BridgeServerWsToRosUnitTest, RejectsMessageAfterUnadvertise) {
  ASSERT_TRUE(server_->handle_client_advertise_for_test(31U, 55U, "/unit_reject",
                                                        "std_msgs/msg/String", "cdr"));
  ASSERT_TRUE(server_->handle_client_unadvertise_for_test(31U, 55U));

  std_msgs::msg::String message;
  message.data = "blocked";
  const auto cdr_payload = serialize_string_message(message);

  EXPECT_FALSE(server_->handle_client_message_for_test(31U, 55U, cdr_payload));
  EXPECT_GE(server_->client_publish_stats(31U).rejected_messages, 1U);
}

TEST_F(BridgeServerWsToRosUnitTest, AcceptsJsonEncodingPayloadPath) {
  ASSERT_TRUE(server_->handle_client_advertise_for_test(41U, 65U, "/unit_json",
                                                        "std_msgs/msg/String", "json"));

  const std::string json_payload = R"({"data":"hello json"})";
  const std::vector<std::uint8_t> payload(json_payload.begin(), json_payload.end());

  ASSERT_TRUE(server_->handle_client_message_for_test(41U, 65U, payload));
  EXPECT_EQ(server_->client_publish_stats(41U).accepted_messages, 1U);
  EXPECT_EQ(server_->topic_inbound_count("/unit_json"), 1U);
}

}  // namespace
}  // namespace my_foxglove_bridge
