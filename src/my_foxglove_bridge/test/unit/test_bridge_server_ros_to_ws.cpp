#include "my_foxglove_bridge/bridge_server.hpp"

#include <gtest/gtest.h>
#include <std_msgs/msg/string.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>
#include <thread>

namespace my_foxglove_bridge {
namespace {

std::atomic<std::uint16_t> g_next_test_port{9400};

auto next_test_port() -> std::uint16_t {
  return g_next_test_port.fetch_add(1U);
}

class BridgeServerRosToWsUnitTest : public ::testing::Test {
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
    publisher_node_ =
        rclcpp::Node::make_shared("bridge_server_unit_pub_" + std::to_string(config.port));
    executor_ =
        std::make_unique<rclcpp::executors::MultiThreadedExecutor>(rclcpp::ExecutorOptions(), 2U);
    executor_->add_node(server_);
    executor_->add_node(publisher_node_);
    executor_thread_ = std::thread([this]() { executor_->spin(); });
    server_->start();
  }

  void TearDown() override {
    executor_->cancel();
    if (executor_thread_.joinable()) {
      executor_thread_.join();
    }
    executor_->remove_node(server_);
    executor_->remove_node(publisher_node_);
    server_->stop();
    publisher_node_.reset();
    server_.reset();
    executor_.reset();
  }

  void advertise_string_topic(const std::string& topic_name) {
    publisher_ = publisher_node_->create_publisher<std_msgs::msg::String>(
        topic_name, rclcpp::QoS(rclcpp::KeepLast(1)).reliable().transient_local());
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    server_->refresh_advertised_topics();
  }

  auto wait_for_channel_id(const std::string& topic_name,
                           const std::string& topic_type = "std_msgs/msg/String") const
      -> std::optional<std::uint64_t> {
    for (int attempt = 0; attempt < 20; ++attempt) {
      const auto channel_id = server_->find_channel_id(topic_name, topic_type);
      if (channel_id.has_value()) {
        return channel_id;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return std::nullopt;
  }

  std::shared_ptr<BridgeServer> server_;
  rclcpp::Node::SharedPtr publisher_node_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
  std::unique_ptr<rclcpp::executors::MultiThreadedExecutor> executor_;
  std::thread executor_thread_;
};

TEST_F(BridgeServerRosToWsUnitTest, RefreshAdvertisedTopicsRegistersVisibleRosTopics) {
  advertise_string_topic("/unit_chatter");

  const auto channel_id = wait_for_channel_id("/unit_chatter");
  ASSERT_TRUE(channel_id.has_value());

  const auto channels = server_->advertised_channels();
  const auto iterator = std::find_if(
      channels.begin(), channels.end(),
      [channel_id](const AdvertisedChannel& channel) { return channel.id == *channel_id; });

  ASSERT_NE(iterator, channels.end());
  EXPECT_EQ(iterator->topic_name, "/unit_chatter");
  EXPECT_EQ(iterator->topic_type, "std_msgs/msg/String");
  EXPECT_EQ(iterator->encoding, "cdr");
}

TEST_F(BridgeServerRosToWsUnitTest, TracksSubscriptionLifecycleWithoutDuplicatingBookkeeping) {
  advertise_string_topic("/unit_subscription");

  const auto channel_id = wait_for_channel_id("/unit_subscription");
  ASSERT_TRUE(channel_id.has_value());

  EXPECT_TRUE(server_->handle_subscribe_for_test(*channel_id, 7U, 7007U));
  EXPECT_EQ(server_->active_subscription_count(), 1U);

  EXPECT_TRUE(server_->handle_subscribe_for_test(*channel_id, 7U, 7007U));
  EXPECT_EQ(server_->active_subscription_count(), 1U);

  EXPECT_TRUE(server_->handle_unsubscribe_for_test(*channel_id, 7U));
  EXPECT_EQ(server_->active_subscription_count(), 0U);
  EXPECT_FALSE(server_->handle_unsubscribe_for_test(*channel_id, 7U));
}

}  // namespace
}  // namespace my_foxglove_bridge