#include "my_foxglove_bridge/bridge_server.hpp"

#include <gtest/gtest.h>
#include <rclcpp/serialization.hpp>
#include <std_msgs/msg/string.hpp>
#include <websocketpp/config/asio_client.hpp>

#include <atomic>
#include <chrono>
#include <future>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "../../../foxglove_bridge/tests/client/test_client.hpp"

namespace my_foxglove_bridge {
namespace {

using TestClient = foxglove::test::Client<websocketpp::config::asio_client>;

std::atomic<std::uint16_t> g_next_contract_port{9500};

auto next_test_port() -> std::uint16_t {
  return g_next_contract_port.fetch_add(1U);
}

auto serialize_string_message(const std_msgs::msg::String& message) -> std::vector<std::uint8_t> {
  rclcpp::Serialization<std_msgs::msg::String> serializer;
  rclcpp::SerializedMessage serialized;
  serializer.serialize_message(&message, &serialized);

  const auto& serialized_message = serialized.get_rcl_serialized_message();
  return {serialized_message.buffer, serialized_message.buffer + serialized_message.buffer_length};
}

class BridgeServerSubscriptionContractTest : public ::testing::Test {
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
        rclcpp::Node::make_shared("bridge_server_contract_pub_" + std::to_string(config.port));
    publisher_ = publisher_node_->create_publisher<std_msgs::msg::String>(
        "/contract_chatter", rclcpp::QoS(rclcpp::KeepLast(1)).reliable().transient_local());

    executor_ =
        std::make_unique<rclcpp::executors::MultiThreadedExecutor>(rclcpp::ExecutorOptions(), 2U);
    executor_->add_node(server_);
    executor_->add_node(publisher_node_);
    executor_thread_ = std::thread([this]() { executor_->spin(); });
    server_->start();
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    server_->refresh_advertised_topics();
  }

  void TearDown() override {
    executor_->cancel();
    if (executor_thread_.joinable()) {
      executor_thread_.join();
    }
    executor_->remove_node(server_);
    executor_->remove_node(publisher_node_);
    server_->stop();
    publisher_.reset();
    publisher_node_.reset();
    server_.reset();
    executor_.reset();
  }

  auto server_uri() const -> std::string {
    return "ws://127.0.0.1:" + std::to_string(server_->server_port());
  }

  std::shared_ptr<BridgeServer> server_;
  rclcpp::Node::SharedPtr publisher_node_;
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr publisher_;
  std::unique_ptr<rclcpp::executors::MultiThreadedExecutor> executor_;
  std::thread executor_thread_;
};

TEST_F(BridgeServerSubscriptionContractTest,
       AdvertisesRosTopicAndDeliversFramesForSubscribeAndUnsubscribeFlow) {
  std_msgs::msg::String first_message;
  first_message.data = "hello foxglove";
  publisher_->publish(first_message);

  TestClient client;
  auto channel_future = client.waitForChannel("/contract_chatter");
  ASSERT_EQ(client.connect(server_uri()).wait_for(std::chrono::seconds(5)),
            std::future_status::ready);
  ASSERT_EQ(channel_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);

  const auto channel = channel_future.get();
  EXPECT_EQ(channel.topic, "/contract_chatter");
  EXPECT_EQ(channel.encoding, "cdr");
  EXPECT_EQ(channel.schemaName, "std_msgs/msg/String");

  constexpr foxglove::test::SubscriptionId kSubscriptionId = 1U;
  auto frame_future = client.waitForChannelMsg(kSubscriptionId);
  client.subscribe({{kSubscriptionId, channel.id}});

  std_msgs::msg::String subscribed_message;
  subscribed_message.data = "hello websocket";
  const auto expected_payload = serialize_string_message(subscribed_message);
  publisher_->publish(subscribed_message);

  ASSERT_EQ(frame_future.wait_for(std::chrono::seconds(5)), std::future_status::ready);
  EXPECT_EQ(frame_future.get(), expected_payload);
  EXPECT_EQ(server_->topic_outbound_count("/contract_chatter"), 1U);
  EXPECT_EQ(server_->connected_client_count(), 1U);

  auto no_frame_future = client.waitForChannelMsg(kSubscriptionId);
  client.unsubscribe({kSubscriptionId});
  std::this_thread::sleep_for(std::chrono::milliseconds(200));

  std_msgs::msg::String after_unsubscribe_message;
  after_unsubscribe_message.data = "no more frames";
  publisher_->publish(after_unsubscribe_message);

  EXPECT_EQ(no_frame_future.wait_for(std::chrono::milliseconds(500)), std::future_status::timeout);
}

}  // namespace
}  // namespace my_foxglove_bridge