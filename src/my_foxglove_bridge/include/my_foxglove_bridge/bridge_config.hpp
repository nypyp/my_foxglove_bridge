#pragma once

#include "my_foxglove_bridge/visibility_control.hpp"

#include <cstdint>
#include <string>

namespace my_foxglove_bridge {

enum class OutboundEncoding : std::uint8_t {
  kCdr,
  kJson,
};

enum class LogLevel : std::uint8_t {
  kDebug,
  kInfo,
  kWarn,
  kError,
};

namespace defaults {

inline constexpr char kHost[] = "0.0.0.0";
inline constexpr std::uint16_t kPort = 8765;
inline constexpr std::uint16_t kMinPort = 1024;
inline constexpr std::uint16_t kMaxPort = 65535;
inline constexpr std::uint32_t kMaxClients = 50;
inline constexpr std::uint32_t kMinClients = 1;
inline constexpr std::uint32_t kMaxClientLimit = 65535;
inline constexpr std::uint32_t kTopicDiscoveryIntervalMs = 1000;
inline constexpr std::uint32_t kMinTopicDiscoveryIntervalMs = 100;
inline constexpr std::uint32_t kMaxTopicDiscoveryIntervalMs = 10000;
inline constexpr std::uint32_t kPerClientQueueDepth = 256;
inline constexpr std::uint32_t kMinPerClientQueueDepth = 1;
inline constexpr std::uint32_t kMaxPerClientQueueDepth = 100000;

}  // namespace defaults

struct BridgeConfig {
  std::string host{defaults::kHost};
  std::uint16_t port{defaults::kPort};
  std::uint32_t max_clients{defaults::kMaxClients};
  OutboundEncoding ros_to_ws_encoding{OutboundEncoding::kCdr};
  std::uint32_t topic_discovery_interval_ms{defaults::kTopicDiscoveryIntervalMs};
  std::uint32_t per_client_queue_depth{defaults::kPerClientQueueDepth};
  LogLevel log_level{LogLevel::kInfo};
  std::string config_path;
};

MY_FOXGLOVE_BRIDGE_PUBLIC auto load_bridge_config(const std::string& config_path) -> BridgeConfig;
MY_FOXGLOVE_BRIDGE_PUBLIC auto to_string(OutboundEncoding encoding) -> std::string;
MY_FOXGLOVE_BRIDGE_PUBLIC auto to_string(LogLevel level) -> std::string;

}  // namespace my_foxglove_bridge
