#include "my_foxglove_bridge/protocol_adapter.hpp"

#include <sstream>

namespace my_foxglove_bridge {
namespace {

auto escape_json(const std::string& input) -> std::string {
  std::ostringstream stream;
  for (const char character : input) {
    switch (character) {
    case '\\':
      stream << "\\\\";
      break;
    case '"':
      stream << "\\\"";
      break;
    case '\n':
      stream << "\\n";
      break;
    default:
      stream << character;
      break;
    }
  }
  return stream.str();
}

}  // namespace

auto build_server_info_json(const ServerInfo& info) -> std::string {
  std::ostringstream stream;
  stream << "{";
  stream << R"("op":"serverInfo",)";
  stream << R"("name":")" << escape_json(info.name) << "\",";
  stream << R"("version":")" << escape_json(info.version) << "\",";
  stream << "\"supportedEncodings\":[";
  for (std::size_t index = 0; index < info.supported_encodings.size(); ++index) {
    if (index != 0U) {
      stream << ',';
    }
    stream << "\"" << escape_json(info.supported_encodings[index]) << "\"";
  }
  stream << "],";
  stream << "\"capabilities\":[";
  bool emitted_capability = false;
  if (info.capabilities.client_publish) {
    stream << "\"clientPublish\"";
    emitted_capability = true;
  }
  if (info.capabilities.time) {
    if (emitted_capability) {
      stream << ',';
    }
    stream << "\"time\"";
  }
  stream << "]}";
  return stream.str();
}

auto build_error_json(const std::string& message,
                      const std::optional<std::string>& operation) -> std::string {
  std::ostringstream stream;
  stream << R"({"op":"error","message":")" << escape_json(message) << "\"";
  if (operation.has_value()) {
    stream << R"(,"for":")" << escape_json(*operation) << "\"";
  }
  stream << '}';
  return stream.str();
}

}  // namespace my_foxglove_bridge
