#pragma once

#include "my_foxglove_bridge/visibility_control.hpp"

#include <optional>
#include <string>
#include <vector>

namespace my_foxglove_bridge {

struct ServerCapabilities {
  bool client_publish{true};
  bool time{false};
};

struct ServerInfo {
  std::string name{"my_foxglove_bridge"};
  std::string version{"0.1.0"};
  std::vector<std::string> supported_encodings{"cdr", "json"};
  ServerCapabilities capabilities{};
};

MY_FOXGLOVE_BRIDGE_PUBLIC auto build_server_info_json(const ServerInfo& info) -> std::string;
MY_FOXGLOVE_BRIDGE_PUBLIC auto
build_error_json(const std::string& message,
                 const std::optional<std::string>& operation = std::nullopt) -> std::string;

}  // namespace my_foxglove_bridge
