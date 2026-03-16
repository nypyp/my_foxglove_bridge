#include "my_foxglove_bridge/ros_type_support_cache.hpp"

namespace my_foxglove_bridge {

auto RosTypeSupportCache::get_or_create(const std::string& topic_type) -> const MessageSchema& {
  std::lock_guard<std::mutex> lock(mutex_);
  auto iterator = cache_.find(topic_type);
  if (iterator == cache_.end()) {
    MessageSchema schema;
    schema.topic_type = topic_type;
    schema.schema_name = topic_type;
    schema.schema_encoding = "ros2msg";
    schema.schema_text = topic_type;
    iterator = cache_.emplace(topic_type, std::move(schema)).first;
  }
  return iterator->second;
}

auto RosTypeSupportCache::contains(const std::string& topic_type) const -> bool {
  std::lock_guard<std::mutex> lock(mutex_);
  return cache_.find(topic_type) != cache_.end();
}

void RosTypeSupportCache::clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  cache_.clear();
}

}  // namespace my_foxglove_bridge
