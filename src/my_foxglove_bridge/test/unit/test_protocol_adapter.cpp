#include "my_foxglove_bridge/protocol_adapter.hpp"

#include <gtest/gtest.h>

namespace my_foxglove_bridge {
namespace {

TEST(ProtocolAdapterTest, BuildsErrorJsonWithoutOperation) {
  const auto payload = build_error_json("invalid publish");

  EXPECT_NE(payload.find("\"op\":\"error\""), std::string::npos);
  EXPECT_NE(payload.find("\"message\":\"invalid publish\""), std::string::npos);
  EXPECT_EQ(payload.find("\"for\":"), std::string::npos);
}

TEST(ProtocolAdapterTest, BuildsErrorJsonWithOperationAndEscapesStrings) {
  const auto payload = build_error_json("line1\nline2", std::string{"publish\"topic"});

  EXPECT_NE(payload.find("line1\\nline2"), std::string::npos);
  EXPECT_NE(payload.find("publish\\\"topic"), std::string::npos);
}

TEST(ProtocolAdapterTest, BuildsServerInfoJsonWithCapabilities) {
  ServerInfo info;
  info.capabilities.time = true;

  const auto payload = build_server_info_json(info);

  EXPECT_NE(payload.find("\"op\":\"serverInfo\""), std::string::npos);
  EXPECT_NE(payload.find("\"supportedEncodings\":[\"cdr\",\"json\"]"), std::string::npos);
  EXPECT_NE(payload.find("\"capabilities\":[\"clientPublish\",\"time\"]"), std::string::npos);
}

}  // namespace
}  // namespace my_foxglove_bridge