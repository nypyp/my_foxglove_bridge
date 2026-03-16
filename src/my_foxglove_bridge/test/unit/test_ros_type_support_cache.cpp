#include "my_foxglove_bridge/ros_type_support_cache.hpp"

#include <gtest/gtest.h>

#include <thread>
#include <vector>

namespace my_foxglove_bridge {
namespace {

TEST(RosTypeSupportCacheTest, CreatesAndCachesSchemas) {
  RosTypeSupportCache cache;

  EXPECT_FALSE(cache.contains("std_msgs/msg/String"));
  const auto& schema = cache.get_or_create("std_msgs/msg/String");

  EXPECT_TRUE(cache.contains("std_msgs/msg/String"));
  EXPECT_EQ(schema.topic_type, "std_msgs/msg/String");
  EXPECT_EQ(schema.schema_name, "std_msgs/msg/String");
  EXPECT_EQ(schema.schema_encoding, "ros2msg");
  EXPECT_EQ(schema.schema_text, "std_msgs/msg/String");
  EXPECT_EQ(&schema, &cache.get_or_create("std_msgs/msg/String"));
}

TEST(RosTypeSupportCacheTest, ClearsEntries) {
  RosTypeSupportCache cache;
  cache.get_or_create("std_msgs/msg/String");
  cache.clear();

  EXPECT_FALSE(cache.contains("std_msgs/msg/String"));
}

TEST(RosTypeSupportCacheTest, SupportsConcurrentAccess) {
  RosTypeSupportCache cache;
  std::vector<std::thread> workers;
  workers.reserve(4);

  for (int index = 0; index < 4; ++index) {
    workers.emplace_back([&cache, index]() {
      cache.get_or_create("std_msgs/msg/String");
      cache.get_or_create("geometry_msgs/msg/Twist");
      cache.get_or_create("custom_msgs/msg/Test" + std::to_string(index));
    });
  }

  for (auto& worker : workers) {
    worker.join();
  }

  EXPECT_TRUE(cache.contains("std_msgs/msg/String"));
  EXPECT_TRUE(cache.contains("geometry_msgs/msg/Twist"));
  EXPECT_TRUE(cache.contains("custom_msgs/msg/Test0"));
  EXPECT_TRUE(cache.contains("custom_msgs/msg/Test3"));
}

}  // namespace
}  // namespace my_foxglove_bridge