#include "my_foxglove_bridge/ros_message_codec.hpp"

#include <gtest/gtest.h>

namespace my_foxglove_bridge {
namespace {

TEST(RosMessageCodecTest, EncodeCdrReturnsOriginalBytes) {
  RosTypeSupportCache cache;
  RosMessageCodec codec(cache);
  const std::vector<std::uint8_t> input{0x01, 0x02, 0x03};

  EXPECT_EQ(codec.encode_cdr(input), input);
}

TEST(RosMessageCodecTest, EncodeJsonIncludesTopicTypeAndPayloadSize) {
  RosTypeSupportCache cache;
  RosMessageCodec codec(cache);

  const auto json = codec.encode_json("std_msgs/msg/String", {0x01, 0x02, 0x03, 0x04});

  EXPECT_NE(json.find("std_msgs/msg/String"), std::string::npos);
  EXPECT_NE(json.find("\"payload_size\":4"), std::string::npos);
  EXPECT_TRUE(cache.contains("std_msgs/msg/String"));
}

TEST(RosMessageCodecTest, DecodeJsonReturnsUtf8Bytes) {
  RosTypeSupportCache cache;
  RosMessageCodec codec(cache);
  const std::string payload = R"({"data":"hello"})";

  const auto decoded = codec.decode_json("std_msgs/msg/String", payload);

  EXPECT_EQ(std::string(decoded.begin(), decoded.end()), payload);
  EXPECT_TRUE(cache.contains("std_msgs/msg/String"));
}

}  // namespace
}  // namespace my_foxglove_bridge