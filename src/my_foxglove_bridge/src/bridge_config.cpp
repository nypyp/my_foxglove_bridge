#include "my_foxglove_bridge/bridge_config.hpp"

#include <yaml-cpp/yaml.h>

#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace my_foxglove_bridge {
namespace {

template <typename T> struct Bounds {
  T minimum;
  T maximum;
  T fallback;
};

template <typename T>
auto require_bounded(const YAML::Node& node, const char* field_name, const Bounds<T>& bounds) -> T {
  if (!node || node.IsNull()) {
    return bounds.fallback;
  }

  const auto value = node.as<T>();
  if (value < bounds.minimum || value > bounds.maximum) {
    std::ostringstream stream;
    stream << field_name << " must be in [" << bounds.minimum << ", " << bounds.maximum << "]";
    throw std::runtime_error(stream.str());
  }
  return value;
}

auto require_string(const YAML::Node& node, const char* field_name,
                    const std::string& fallback) -> std::string {
  if (!node || node.IsNull()) {
    return fallback;
  }

  const auto value = node.as<std::string>();
  if (value.empty()) {
    std::ostringstream stream;
    stream << field_name << " must not be empty";
    throw std::runtime_error(stream.str());
  }
  return value;
}

auto parse_encoding(const YAML::Node& node) -> OutboundEncoding {
  const auto value = require_string(node, "bridge.ros_to_ws_encoding", "cdr");
  if (value == "cdr") {
    return OutboundEncoding::kCdr;
  }
  if (value == "json") {
    return OutboundEncoding::kJson;
  }
  throw std::runtime_error("bridge.ros_to_ws_encoding must be 'cdr' or 'json'");
}

auto parse_log_level(const YAML::Node& node) -> LogLevel {
  const auto value = require_string(node, "logging.level", "info");
  if (value == "debug") {
    return LogLevel::kDebug;
  }
  if (value == "info") {
    return LogLevel::kInfo;
  }
  if (value == "warn") {
    return LogLevel::kWarn;
  }
  if (value == "error") {
    return LogLevel::kError;
  }
  throw std::runtime_error("logging.level must be one of: debug, info, warn, error");
}

void validate_top_level_keys(const YAML::Node& root) {
  if (!root.IsMap()) {
    throw std::runtime_error("configuration root must be a map");
  }

  const std::unordered_set<std::string> allowed_keys{"server", "bridge", "limits", "logging"};
  for (const auto& entry : root) {
    const auto key = entry.first.as<std::string>();
    if (allowed_keys.find(key) == allowed_keys.end()) {
      // Unknown sections are intentionally tolerated at baseline for forward compatibility.
    }
  }
}

}  // namespace

auto load_bridge_config(const std::string& config_path) -> BridgeConfig {
  if (config_path.empty()) {
    throw std::runtime_error("configuration path must not be empty");
  }

  const auto resolved_path = std::filesystem::absolute(config_path);
  if (!std::filesystem::exists(resolved_path)) {
    throw std::runtime_error("configuration file does not exist: " + resolved_path.string());
  }

  YAML::Node root;
  try {
    root = YAML::LoadFile(resolved_path.string());
  } catch (const YAML::Exception& error) {
    throw std::runtime_error("failed to parse configuration: " + std::string(error.what()));
  }

  validate_top_level_keys(root);

  const auto server = root["server"];
  const auto bridge = root["bridge"];
  const auto limits = root["limits"];
  const auto logging = root["logging"];

  BridgeConfig config;
  config.host = require_string(server["host"], "server.host", defaults::kHost);
  config.port = require_bounded<std::uint16_t>(
      server["port"], "server.port",
      Bounds<std::uint16_t>{defaults::kMinPort, defaults::kMaxPort, defaults::kPort});
  config.max_clients = require_bounded<std::uint32_t>(
      server["max_clients"], "server.max_clients",
      Bounds<std::uint32_t>{defaults::kMinClients, defaults::kMaxClientLimit,
                            defaults::kMaxClients});
  config.ros_to_ws_encoding = parse_encoding(bridge["ros_to_ws_encoding"]);
  config.topic_discovery_interval_ms = require_bounded<std::uint32_t>(
      bridge["topic_discovery_interval_ms"], "bridge.topic_discovery_interval_ms",
      Bounds<std::uint32_t>{defaults::kMinTopicDiscoveryIntervalMs,
                            defaults::kMaxTopicDiscoveryIntervalMs,
                            defaults::kTopicDiscoveryIntervalMs});
  config.per_client_queue_depth = require_bounded<std::uint32_t>(
      limits["per_client_queue_depth"], "limits.per_client_queue_depth",
      Bounds<std::uint32_t>{defaults::kMinPerClientQueueDepth, defaults::kMaxPerClientQueueDepth,
                            defaults::kPerClientQueueDepth});
  config.log_level = parse_log_level(logging["level"]);
  config.config_path = resolved_path.string();
  return config;
}

auto to_string(const OutboundEncoding encoding) -> std::string {
  switch (encoding) {
  case OutboundEncoding::kCdr:
    return "cdr";
  case OutboundEncoding::kJson:
    return "json";
  }
  return "unknown";
}

auto to_string(const LogLevel level) -> std::string {
  switch (level) {
  case LogLevel::kDebug:
    return "debug";
  case LogLevel::kInfo:
    return "info";
  case LogLevel::kWarn:
    return "warn";
  case LogLevel::kError:
    return "error";
  }
  return "unknown";
}

}  // namespace my_foxglove_bridge
