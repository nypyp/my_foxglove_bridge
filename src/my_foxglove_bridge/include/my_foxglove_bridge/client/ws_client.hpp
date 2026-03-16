#pragma once

#include "my_foxglove_bridge/visibility_control.hpp"

#include <cstdint>
#include <istream>
#include <map>
#include <ostream>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace my_foxglove_bridge {

class MY_FOXGLOVE_BRIDGE_PUBLIC WsClient {
public:
  explicit WsClient(std::string server_uri);

  auto connect(std::ostream& output) -> bool;
  void disconnect(std::ostream& output);
  auto execute_command(const std::string& command_line, std::ostream& output) -> bool;
  auto run(std::istream& input, std::ostream& output) -> int;

  [[nodiscard]] auto server_uri() const noexcept -> const std::string&;
  [[nodiscard]] auto connected() const noexcept -> bool;
  [[nodiscard]] auto has_advertisement(std::uint32_t channel_id) const -> bool;
  [[nodiscard]] auto subscription_count() const -> std::size_t;

private:
  auto handle_subscribe_command(const std::vector<std::string>& words,
                                std::ostream& output) -> bool;
  auto handle_unsubscribe_command(const std::vector<std::string>& words,
                                  std::ostream& output) -> bool;
  auto handle_advertise_command(const std::vector<std::string>& words,
                                std::ostream& output) -> bool;
  auto handle_publish_command(const std::vector<std::string>& words, std::ostream& output) -> bool;
  static auto parse_u32(const std::string& value, std::uint32_t* output) -> bool;

  std::string server_uri_;
  bool connected_{false};
  std::set<std::string> subscriptions_;
  std::map<std::uint32_t, std::pair<std::string, std::string>> advertisements_;
};

}  // namespace my_foxglove_bridge
