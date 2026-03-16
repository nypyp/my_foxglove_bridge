#include "my_foxglove_bridge/protocol_adapter.hpp"
#include "protocol_test_client.hpp"

#include <gtest/gtest.h>

namespace my_foxglove_bridge {
namespace {

TEST(ServerHandshakeContractTest, AdvertisesExpectedDefaultServerInfoShape) {
  const ServerInfo info;
  const auto payload = build_server_info_json(info);

  const test::ProtocolSmokeExpectation expectations[] = {
      {"serverInfo", R"("op":"serverInfo")"},
      {"name", R"("name":"my_foxglove_bridge")"},
      {"version", R"("version":"0.1.0")"},
      {"supportedEncodings", R"("supportedEncodings":["cdr","json"])"},
      {"clientPublish", R"("capabilities":["clientPublish"])"},
  };

  for (const auto& expectation : expectations) {
    EXPECT_TRUE(test::contains_fragment(payload, expectation.required_fragment))
        << expectation.operation;
  }
}

TEST(ServerHandshakeContractTest, EscapesHandshakeFieldsForProtocolSafety) {
  ServerInfo info;
  info.name = "bridge\n\"demo\"";
  info.version = "0.1.0\\dev";

  const auto payload = build_server_info_json(info);

  EXPECT_TRUE(test::contains_fragment(payload, "bridge\\n\\\"demo\\\""));
  EXPECT_TRUE(test::contains_fragment(payload, "0.1.0\\\\dev"));
}

}  // namespace
}  // namespace my_foxglove_bridge