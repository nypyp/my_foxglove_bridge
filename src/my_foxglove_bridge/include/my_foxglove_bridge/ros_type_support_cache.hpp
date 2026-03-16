#pragma once

#include "my_foxglove_bridge/visibility_control.hpp"

#include <mutex>
#include <string>
#include <unordered_map>

namespace my_foxglove_bridge {

struct MessageSchema {
  std::string topic_type;
  std::string schema_name;
  std::string schema_encoding;
  std::string schema_text;
};

class MY_FOXGLOVE_BRIDGE_PUBLIC RosTypeSupportCache {
public:
  RosTypeSupportCache() = default;

  auto get_or_create(const std::string& topic_type) -> const MessageSchema&;
  auto contains(const std::string& topic_type) const -> bool;
  void clear();

private:
  mutable std::mutex mutex_;
  std::unordered_map<std::string, MessageSchema> cache_;
};

}  // namespace my_foxglove_bridge
