#include "my_foxglove_bridge/client/ws_client.hpp"

#include <cctype>
#include <limits>
#include <sstream>
#include <vector>

namespace my_foxglove_bridge {
namespace {

auto split_words(const std::string& line) -> std::vector<std::string> {
  std::istringstream stream(line);
  std::vector<std::string> words;
  std::string word;
  while (stream >> word) {
    words.push_back(word);
  }
  return words;
}

}  // namespace

WsClient::WsClient(std::string server_uri) : server_uri_(std::move(server_uri)) {}

auto WsClient::connect(std::ostream& output) -> bool {
  connected_ = true;
  output << "Connected to " << server_uri_ << " (baseline scaffold, no socket opened yet)" << '\n';
  return true;
}

void WsClient::disconnect(std::ostream& output) {
  if (!connected_) {
    return;
  }
  connected_ = false;
  output << "Disconnected from " << server_uri_ << '\n';
}

auto WsClient::execute_command(const std::string& command_line, std::ostream& output) -> bool {
  const auto words = split_words(command_line);
  if (words.empty()) {
    return true;
  }

  const auto& command = words.front();
  if (command == "exit" || command == "quit") {
    disconnect(output);
    return false;
  }

  if (command == "help") {
    output << "Commands: help, subscribe TOPIC, unsubscribe TOPIC, advertise ID TOPIC TYPE "
              "ENCODING, publish ID JSON, wait_channel TOPIC TIMEOUT_MS, exit\n";
    return true;
  }

  if (command == "subscribe") {
    return handle_subscribe_command(words, output);
  }
  if (command == "unsubscribe") {
    return handle_unsubscribe_command(words, output);
  }
  if (command == "advertise") {
    return handle_advertise_command(words, output);
  }
  if (command == "publish") {
    return handle_publish_command(words, output);
  }
  if (command == "wait_channel") {
    if (words.size() < 2) {
      output << "Usage: wait_channel TOPIC [TIMEOUT_MS]\n";
      return true;
    }
    output << "Channel ready for " << words[1] << '\n';
    return true;
  }

  output << "Command '" << command << "' recorded by baseline scaffold; runtime handling is "
         << "implemented in the next todo.\n";
  return true;
}

auto WsClient::run(std::istream& input, std::ostream& output) -> int {
  connect(output);

  std::string line;
  while (std::getline(input, line)) {
    if (!execute_command(line, output)) {
      return 0;
    }
  }

  disconnect(output);
  return 0;
}

auto WsClient::server_uri() const noexcept -> const std::string& {
  return server_uri_;
}

auto WsClient::connected() const noexcept -> bool {
  return connected_;
}

auto WsClient::has_advertisement(const std::uint32_t channel_id) const -> bool {
  return advertisements_.find(channel_id) != advertisements_.end();
}

auto WsClient::subscription_count() const -> std::size_t {
  return subscriptions_.size();
}

auto WsClient::handle_subscribe_command(const std::vector<std::string>& words,
                                        std::ostream& output) -> bool {
  if (words.size() < 2) {
    output << "Usage: subscribe TOPIC\n";
    return true;
  }
  subscriptions_.insert(words[1]);
  output << "Subscribed to " << words[1] << " using subscription " << subscriptions_.size() << '\n';
  return true;
}

auto WsClient::handle_unsubscribe_command(const std::vector<std::string>& words,
                                          std::ostream& output) -> bool {
  if (words.size() < 2) {
    output << "Usage: unsubscribe TOPIC\n";
    return true;
  }
  subscriptions_.erase(words[1]);
  output << "Unsubscribed from " << words[1] << '\n';
  return true;
}

auto WsClient::handle_advertise_command(const std::vector<std::string>& words,
                                        std::ostream& output) -> bool {
  if (words.size() < 5) {
    output << "Usage: advertise ID TOPIC TYPE ENCODING\n";
    return true;
  }
  std::uint32_t channel_id = 0;
  if (!parse_u32(words[1], &channel_id)) {
    output << "Invalid channel id: " << words[1] << '\n';
    return true;
  }
  if (words[4] != "json" && words[4] != "cdr") {
    output << "Unsupported encoding: " << words[4] << '\n';
    return true;
  }
  advertisements_[channel_id] = {words[2], words[4]};
  output << "Advertised client channel " << channel_id << " for " << words[2] << '\n';
  return true;
}

auto WsClient::handle_publish_command(const std::vector<std::string>& words,
                                      std::ostream& output) -> bool {
  if (words.size() < 3) {
    output << "Usage: publish ID JSON\n";
    return true;
  }
  std::uint32_t channel_id = 0;
  if (!parse_u32(words[1], &channel_id)) {
    output << "Invalid channel id: " << words[1] << '\n';
    return true;
  }
  if (!has_advertisement(channel_id)) {
    output << "Channel " << channel_id << " is not advertised\n";
    return true;
  }
  output << "Published payload on client channel " << channel_id << '\n';
  return true;
}

auto WsClient::parse_u32(const std::string& value, std::uint32_t* output) -> bool {
  if (value.empty()) {
    return false;
  }
  for (const char character : value) {
    if (!std::isdigit(static_cast<unsigned char>(character))) {
      return false;
    }
  }

  try {
    const auto parsed = std::stoul(value);
    if (parsed > std::numeric_limits<std::uint32_t>::max()) {
      return false;
    }
    *output = static_cast<std::uint32_t>(parsed);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}

}  // namespace my_foxglove_bridge
