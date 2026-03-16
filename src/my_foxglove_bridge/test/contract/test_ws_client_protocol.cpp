#include "my_foxglove_bridge/client/ws_client.hpp"

#include <gtest/gtest.h>

#include <sstream>

namespace my_foxglove_bridge {
namespace {

TEST(WsClientProtocolContractTest, AcceptsAdvertiseSubscribePublishScriptFlow) {
  WsClient client("ws://127.0.0.1:8765");
  std::istringstream input("wait_channel /quickstart_out 5000\n"
                           "subscribe /quickstart_out\n"
                           "advertise 81 /reference_client_in std_msgs/msg/String json\n"
                           "publish 81 {\"data\":\"hello from reference client\"}\n"
                           "exit\n");
  std::ostringstream output;

  EXPECT_EQ(client.run(input, output), 0);
  EXPECT_TRUE(output.str().find("Subscribed to /quickstart_out") != std::string::npos);
  EXPECT_TRUE(output.str().find("Advertised client channel 81") != std::string::npos);
  EXPECT_TRUE(output.str().find("Published payload on client channel 81") != std::string::npos);
}

TEST(WsClientProtocolContractTest, RejectsPublishWithoutAdvertisement) {
  WsClient client("ws://127.0.0.1:8765");
  std::ostringstream output;

  ASSERT_TRUE(client.connect(output));
  EXPECT_TRUE(client.execute_command("publish 9 {\"data\":\"test\"}", output));
  EXPECT_TRUE(output.str().find("Channel 9 is not advertised") != std::string::npos);
}

}  // namespace
}  // namespace my_foxglove_bridge
