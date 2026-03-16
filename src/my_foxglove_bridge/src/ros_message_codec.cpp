#include "my_foxglove_bridge/ros_message_codec.hpp"

namespace my_foxglove_bridge {

RosMessageCodec::RosMessageCodec(RosTypeSupportCache& schema_cache) : schema_cache_(schema_cache) {}

std::vector<std::uint8_t>
RosMessageCodec::encode_cdr(const std::vector<std::uint8_t>& serialized_message) {
  return serialized_message;
}

auto RosMessageCodec::encode_json(const std::string& topic_type,
                                  const std::vector<std::uint8_t>& serialized_message)
    -> std::string {
  const auto& schema = schema_cache_.get_or_create(topic_type);
  return std::string(R"({"topic_type":")") + schema.schema_name + R"(","payload_size":)" +
         std::to_string(serialized_message.size()) + "}";
}

auto RosMessageCodec::decode_json(const std::string& topic_type,
                                  const std::string& json_payload) -> std::vector<std::uint8_t> {
  static_cast<void>(schema_cache_.get_or_create(topic_type));
  return std::vector<std::uint8_t>(json_payload.begin(), json_payload.end());
}

}  // namespace my_foxglove_bridge
