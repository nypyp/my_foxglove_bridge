#include "my_foxglove_bridge/bridge_config.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace my_foxglove_bridge {
namespace {

class BridgeConfigTest : public ::testing::Test {
protected:
  void SetUp() override {
    temp_dir_ = std::filesystem::temp_directory_path() / "my_foxglove_bridge_config_tests";
    std::filesystem::create_directories(temp_dir_);
  }

  void TearDown() override {
    std::error_code error;
    std::filesystem::remove_all(temp_dir_, error);
  }

  auto write_config(const std::string& file_name,
                    std::string_view content) -> std::filesystem::path {
    const auto path = temp_dir_ / file_name;
    std::ofstream output(path);
    output << content;
    output.close();
    return path;
  }

  std::filesystem::path temp_dir_;
};

TEST_F(BridgeConfigTest, LoadsCompleteConfiguration) {
  const auto path = write_config("valid.yaml", "server:\n"
                                               "  host: 127.0.0.1\n"
                                               "  port: 9000\n"
                                               "  max_clients: 12\n"
                                               "bridge:\n"
                                               "  ros_to_ws_encoding: json\n"
                                               "  topic_discovery_interval_ms: 250\n"
                                               "limits:\n"
                                               "  per_client_queue_depth: 32\n"
                                               "logging:\n"
                                               "  level: debug\n");

  const auto config = load_bridge_config(path.string());

  EXPECT_EQ(config.host, "127.0.0.1");
  EXPECT_EQ(config.port, 9000);
  EXPECT_EQ(config.max_clients, 12U);
  EXPECT_EQ(config.ros_to_ws_encoding, OutboundEncoding::kJson);
  EXPECT_EQ(config.topic_discovery_interval_ms, 250U);
  EXPECT_EQ(config.per_client_queue_depth, 32U);
  EXPECT_EQ(config.log_level, LogLevel::kDebug);
  EXPECT_EQ(config.config_path, std::filesystem::absolute(path).string());
}

TEST_F(BridgeConfigTest, UsesDefaultsWhenOptionalSectionsMissing) {
  const auto path = write_config("minimal.yaml", "server:\n  host: 0.0.0.0\n");

  const auto config = load_bridge_config(path.string());

  EXPECT_EQ(config.host, defaults::kHost);
  EXPECT_EQ(config.port, defaults::kPort);
  EXPECT_EQ(config.max_clients, defaults::kMaxClients);
  EXPECT_EQ(config.ros_to_ws_encoding, OutboundEncoding::kCdr);
  EXPECT_EQ(config.topic_discovery_interval_ms, defaults::kTopicDiscoveryIntervalMs);
  EXPECT_EQ(config.per_client_queue_depth, defaults::kPerClientQueueDepth);
  EXPECT_EQ(config.log_level, LogLevel::kInfo);
}

TEST_F(BridgeConfigTest, RejectsInvalidEncoding) {
  const auto path = write_config("invalid_encoding.yaml", "bridge:\n"
                                                          "  ros_to_ws_encoding: text\n");

  EXPECT_THROW(load_bridge_config(path.string()), std::runtime_error);
}

TEST_F(BridgeConfigTest, RejectsOutOfRangePort) {
  const auto path = write_config("invalid_port.yaml", "server:\n"
                                                      "  port: 100\n");

  EXPECT_THROW(load_bridge_config(path.string()), std::runtime_error);
}

TEST_F(BridgeConfigTest, RejectsMalformedYaml) {
  const auto path = write_config("invalid_yaml.yaml", "server: [unterminated\n");

  EXPECT_THROW(load_bridge_config(path.string()), std::runtime_error);
}

TEST_F(BridgeConfigTest, RejectsMissingFile) {
  EXPECT_THROW(load_bridge_config((temp_dir_ / "missing.yaml").string()), std::runtime_error);
}

}  // namespace
}  // namespace my_foxglove_bridge