#pragma once

#include <string>

namespace my_foxglove_bridge::test {

struct ProtocolSmokeExpectation {
  std::string operation;
  std::string required_fragment;
};

inline bool contains_fragment(const std::string& payload, const std::string& fragment) {
  return payload.find(fragment) != std::string::npos;
}

} // namespace my_foxglove_bridge::test