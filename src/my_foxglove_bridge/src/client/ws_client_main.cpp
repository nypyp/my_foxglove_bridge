#include "my_foxglove_bridge/client/ws_client.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

void print_usage() {
  std::cout << "Usage: ws_client --server ws://HOST:PORT [--script FILE] [--help]\n";
}

struct ClientArgs {
  std::string server_uri;
  std::string script_path;
};

auto parse_args(const std::vector<std::string>& arguments) -> ClientArgs {
  ClientArgs parsed;

  for (std::size_t index = 1; index < arguments.size(); ++index) {
    if (arguments[index] == "--help") {
      print_usage();
      std::exit(0);
    }
    if (arguments[index] == "--server") {
      if (index + 1 >= arguments.size()) {
        throw std::runtime_error("missing value after --server");
      }
      parsed.server_uri = arguments[++index];
      continue;
    }
    if (arguments[index] == "--script") {
      if (index + 1 >= arguments.size()) {
        throw std::runtime_error("missing value after --script");
      }
      parsed.script_path = arguments[++index];
      continue;
    }
    throw std::runtime_error("unknown argument: " + arguments[index]);
  }

  if (parsed.server_uri.rfind("ws://", 0) != 0 && parsed.server_uri.rfind("wss://", 0) != 0) {
    throw std::runtime_error("--server must start with ws:// or wss://");
  }
  if (parsed.server_uri == "ws://" || parsed.server_uri == "wss://") {
    throw std::runtime_error("--server must include a host and optional port");
  }

  return parsed;
}

}  // namespace

auto main(int argc, char* argv[]) -> int {
  try {
    const std::vector<std::string> arguments(argv, argv + argc);
    const auto parsed = parse_args(arguments);

    my_foxglove_bridge::WsClient client(parsed.server_uri);
    if (!parsed.script_path.empty()) {
      std::ifstream script(parsed.script_path);
      if (!script) {
        throw std::runtime_error("failed to open script: " + parsed.script_path);
      }
      return client.run(script, std::cout);
    }

    return client.run(std::cin, std::cout);
  } catch (const std::exception& error) {
    std::cerr << "ws_client startup failed: " << error.what() << '\n';
    return 1;
  }
}
