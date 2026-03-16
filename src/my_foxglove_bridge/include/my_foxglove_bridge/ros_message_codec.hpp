#pragma once

#include "my_foxglove_bridge/ros_type_support_cache.hpp"
#include "my_foxglove_bridge/visibility_control.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace my_foxglove_bridge {

class MY_FOXGLOVE_BRIDGE_PUBLIC RosMessageCodec {
public:
  explicit RosMessageCodec(RosTypeSupportCache& schema_cache);

  [[nodiscard]] static auto
  encode_cdr(const std::vector<std::uint8_t>& serialized_message) -> std::vector<std::uint8_t>;
  auto encode_json(const std::string& topic_type,
                   const std::vector<std::uint8_t>& serialized_message) -> std::string;
  auto decode_json(const std::string& topic_type,
                   const std::string& json_payload) -> std::vector<std::uint8_t>;

private:
  RosTypeSupportCache& schema_cache_;
};

}  // namespace my_foxglove_bridge
