#include "my_foxglove_bridge/client/ws_client.hpp"

#include <gtest/gtest.h>

#include <sstream>

namespace my_foxglove_bridge {
namespace {

TEST(WsClientUnitTest, ConnectAndExitFromScriptedInput) {
  WsClient client("ws://127.0.0.1:8765");
  std::istringstream input("help\nexit\n");
  std::ostringstream output;

  const auto return_code = client.run(input, output);

  EXPECT_EQ(return_code, 0);
  EXPECT_FALSE(client.connected());
  EXPECT_NE(output.str().find("Connected to ws://127.0.0.1:8765"), std::string::npos);
}

TEST(WsClientUnitTest, RejectsUnknownCommandWithHelpfulOutput) {
  WsClient client("ws://127.0.0.1:8765");
  std::ostringstream output;

  EXPECT_TRUE(client.connect(output));
  EXPECT_TRUE(client.execute_command("unknown_cmd", output));
  EXPECT_NE(output.str().find("Command 'unknown_cmd'"), std::string::npos);
}

}  // namespace
}  // namespace my_foxglove_bridge
