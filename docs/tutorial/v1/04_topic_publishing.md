# 阶段 4：Topic 发布功能

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [04_websocket_to_ros.md](./04_websocket_to_ros.md).

## 📋 本阶段目标

实现 Foxglove 客户端向 ROS 2 Topic 发布消息的功能：

- 客户端发布通告处理
- 消息格式转换（JSON → CDR）
- ROS 2 消息发布

**验收标准：** Foxglove 客户端能发布消息，`ros2 topic echo` 能收到

---

## 📝 步骤 1：更新头文件

### 1.1 添加客户端发布相关成员

**文件位置：** `include/my_foxglove_bridge/my_bridge.hpp`

```cpp
#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>

#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>
#include <std_msgs/msg/u_int32.hpp>

#include <foxglove/foxglove.hpp>
#include <foxglove/server.hpp>

namespace my_foxglove_bridge {

using ChannelId = uint64_t;
using ClientId = uint32_t;
using SinkId = uint64_t;

// Channel 和客户端的组合 ID
using ChannelAndClientId = std::pair<ChannelId, ClientId>;

// 自定义哈希函数用于 pair
struct PairHash {
  template <class T1, class T2>
  std::size_t operator()(const std::pair<T1, T2>& pair) const {
    return std::hash<T1>()(pair.first) ^ std::hash<T2>()(pair.second);
  }
};

// 客户端广告信息结构
struct ClientAdvertisement {
  rclcpp::GenericPublisher::SharedPtr publisher;
  std::string topicName;
  std::string topicType;
  std::string encoding;
};

class MyBridge : public rclcpp::Node {
public:
  MyBridge(const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
  ~MyBridge();

private:
  // === WebSocket 服务器 ===
  foxglove::Context _context;
  std::unique_ptr<foxglove::WebSocketServer> _server;
  
  // === Channel 管理 ===
  std::unordered_map<ChannelId, foxglove::RawChannel> _channels;
  std::unordered_map<ChannelAndClientId, rclcpp::GenericSubscription::SharedPtr, PairHash> _subscriptions;
  std::mutex _subscriptionsMutex;
  
  // === 客户端发布管理 ===
  std::unordered_map<ChannelAndClientId, ClientAdvertisement, PairHash> _clientAdvertisedTopics;
  std::mutex _clientAdvertisementsMutex;
  
  // === JSON 解析器（用于 JSON 到 CDR 转换）===
  std::unordered_map<std::string, std::shared_ptr<RosMsgParser::Parser>> _jsonParsers;
  
  // === 回调组 ===
  rclcpp::CallbackGroup::SharedPtr _subscriptionCallbackGroup;
  rclcpp::CallbackGroup::SharedPtr _clientPublishCallbackGroup;
  
  // === 轮询线程 ===
  std::unique_ptr<std::thread> _rosgraphPollThread;
  std::atomic<bool> _shuttingDown{false};
  
  // === 仿真时间 ===
  bool _useSimTime = false;
  rclcpp::Subscription<rosgraph_msgs::msg::Clock>::SharedPtr _clockSubscription;
  
  // === 核心方法声明 ===
  void subscribe(ChannelId channelId, const foxglove::ClientMetadata& client);
  void unsubscribe(ChannelId channelId, const foxglove::ClientMetadata& client);
  void rosMessageHandler(ChannelId channelId, SinkId sinkId,
                         std::shared_ptr<const rclcpp::SerializedMessage> msg);
  
  void clientAdvertise(ClientId clientId, const foxglove::ClientChannel& channel);
  void clientUnadvertise(ClientId clientId, ChannelId clientChannelId);
  void clientMessage(ClientId clientId, ChannelId clientChannelId, 
                     const std::byte* data, size_t dataLen);
};

}  // namespace my_foxglove_bridge
```

### 新增数据结构说明

| 成员 | 作用 |
|------|------|
| `ClientAdvertisement` | 存储客户端发布的 Topic 信息 |
| `_clientAdvertisedTopics` | 映射 (ChannelId, ClientId) 到发布器 |
| `_clientAdvertisementsMutex` | 保护客户端发布信息的互斥锁 |
| `_jsonParsers` | JSON 到 CDR 转换的解析器 |
| `_clientPublishCallbackGroup` | 处理客户端发布的回调组 |

---

## 💻 步骤 2：添加 RosMsgParser 依赖

### 2.1 修改 CMakeLists.txt

```cmake
# 在 find_package 部分添加
find_package(rosx_introspection REQUIRED)

# 在 ament_target_dependencies 中添加
ament_target_dependencies(my_bridge_component
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
  foxglove
  rosx_introspection
)
```

### 2.2 获取 RosMsgParser

RosMsgParser 用于 JSON 和 CDR 之间的消息转换。在 CMakeLists.txt 中添加：

```cmake
# 使用 FetchContent 获取 RosMsgParser
include(FetchContent)
FetchContent_Declare(
  rosx_introspection
  GIT_REPOSITORY https://github.com/facontidavide/ROSX_Introspection.git
  GIT_TAG master
)
FetchContent_MakeAvailable(rosx_introspection)
```

---

## 💻 步骤 3：更新构造函数

### 3.1 添加客户端发布回调

在 `my_bridge.cpp` 的构造函数中更新：

```cpp
MyBridge::MyBridge(const rclcpp::NodeOptions& options)
    : Node("my_bridge", options) {
  
  // ... 现有代码保持不变 ...
  
  // === 设置回调函数 ===
  // 订阅回调
  serverOptions.callbacks.onSubscribe = 
    std::bind(&MyBridge::subscribe, this, _1, _2);
  serverOptions.callbacks.onUnsubscribe = 
    std::bind(&MyBridge::unsubscribe, this, _1, _2);
  
  // 客户端发布回调（本阶段新增）
  serverOptions.callbacks.onClientAdvertise = 
    std::bind(&MyBridge::clientAdvertise, this, _1, _2);
  serverOptions.callbacks.onClientUnadvertise = 
    std::bind(&MyBridge::clientUnadvertise, this, _1, _2);
  serverOptions.callbacks.onMessageData = 
    std::bind(&MyBridge::clientMessage, this, _1, _2, _3, _4);
  
  // === 创建服务器 ===
  auto maybeServer = foxglove::WebSocketServer::create(serverOptions);
  // ... 保持后续代码不变 ...
  
  // === 创建回调组 ===
  _subscriptionCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  _clientPublishCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
  
  // ... 后续代码不变 ...
}
```

---

## 💻 步骤 4：实现客户端发布处理

### 4.1 clientAdvertise() 函数

当客户端想要发布消息时，首先会发送广告请求：

```cpp
// ============================================================================
// 客户端发布处理
// ============================================================================

void MyBridge::clientAdvertise(ClientId clientId, const foxglove::ClientChannel& channel) {
  std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);
  
  ChannelAndClientId key = {channel.id, clientId};
  const std::string topicName = channel.topic;
  const std::string topicType = channel.schema_name;
  const std::string encoding = channel.encoding;
  
  // 检查是否已存在
  if (_clientAdvertisedTopics.find(key) != _clientAdvertisedTopics.end()) {
    throw std::runtime_error("Client " + std::to_string(clientId) + 
                             " already advertised channel " + 
                             std::to_string(channel.id));
  }
  
  // 检查 schema_name 是否为空
  if (topicType.empty()) {
    throw std::runtime_error("Client " + std::to_string(clientId) + 
                             " advertised channel " + 
                             std::to_string(channel.id) + " with empty schema name");
  }
  
  // 如果是 JSON 编码，注册解析器
  if (encoding == "json") {
    auto parserIt = _jsonParsers.find(topicType);
    if (parserIt == _jsonParsers.end()) {
      std::string schema = "";
      
      if (channel.schema_len > 0 && channel.schema != nullptr) {
        // Schema 由客户端提供
        schema = std::string(reinterpret_cast<const char*>(channel.schema), 
                            channel.schema_len);
      } else {
        // Schema 未提供，尝试从缓存加载
        // 简化处理：使用空 schema
        RCLCPP_WARN(this->get_logger(), 
                    "No schema provided for %s, using empty schema", topicType.c_str());
      }
      
      // 创建解析器
      auto parser = std::make_shared<RosMsgParser::Parser>(
        topicName, RosMsgParser::ROSType(topicType), schema);
      _jsonParsers.insert({topicType, parser});
      
      RCLCPP_INFO(this->get_logger(), 
                  "Registered JSON parser for %s", topicType.c_str());
    }
  }
  
  try {
    // 检查是否有其他节点已发布该 topic
    const auto otherPublishers = get_publishers_info_by_topic(topicName);
    const auto otherPublisherIt = 
      std::find_if(otherPublishers.begin(), otherPublishers.end(),
                   [this](const rclcpp::TopicEndpointInfo& endpoint) {
                     return endpoint.node_name() != this->get_name() ||
                            endpoint.node_namespace() != this->get_namespace();
                   });
    
    // 确定 QoS
    rclcpp::QoS qos = (otherPublisherIt == otherPublishers.end()) 
                      ? rclcpp::SystemDefaultsQoS()
                      : otherPublisherIt->qos_profile();
    
    // 修复 Unknown history 策略问题
    if (qos.history() == rclcpp::HistoryPolicy::Unknown) {
      qos.history(rclcpp::HistoryPolicy::SystemDefault);
    }
    
    // 创建发布器
    rclcpp::PublisherOptions publisherOptions{};
    publisherOptions.callback_group = _clientPublishCallbackGroup;
    
    auto publisher = this->create_generic_publisher(topicName, topicType, qos, publisherOptions);
    
    RCLCPP_INFO(this->get_logger(), 
                "Client %d advertising \"%s\" (%s) on channel %d with encoding \"%s\"",
                clientId, topicName.c_str(), topicType.c_str(), 
                channel.id, encoding.c_str());
    
    // 保存发布器信息
    ClientAdvertisement ad{std::move(publisher), topicName, topicType, encoding};
    _clientAdvertisedTopics.emplace(key, std::move(ad));
    
  } catch (const std::exception& ex) {
    throw std::runtime_error("Failed to create publisher for channel " + 
                             std::to_string(channel.id) + ": " + ex.what());
  }
}
```

### 4.2 clientUnadvertise() 函数

```cpp
// ============================================================================
// 客户端取消发布处理
// ============================================================================

void MyBridge::clientUnadvertise(ClientId clientId, ChannelId clientChannelId) {
  std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);
  
  ChannelAndClientId key = {clientChannelId, clientId};
  
  auto it = _clientAdvertisedTopics.find(key);
  if (it == _clientAdvertisedTopics.end()) {
    throw std::runtime_error("Ignoring client unadvertisement from client " + 
                             std::to_string(clientId) + " for unknown channel " + 
                             std::to_string(clientChannelId));
  }
  
  const auto& publisher = it->second.publisher;
  RCLCPP_INFO(this->get_logger(), 
              "Client %d no longer advertising %s (%zu subscribers) on channel %lu", 
              clientId, publisher->get_topic_name(), 
              publisher->get_subscription_count(), clientChannelId);
  
  _clientAdvertisedTopics.erase(it);
  
  // 触发发布器清理（ROS 2 内部引用计数）
  if (!_shuttingDown && rclcpp::ok()) {
    // 创建临时定时器触发清理（ROS 2 内部机制）
    this->create_wall_timer(1s, []() {});
  }
}
```

---

## 💻 步骤 5：实现消息转发

### 5.1 clientMessage() 函数

当客户端发送实际消息时：

```cpp
// ============================================================================
// 客户端消息处理
// ============================================================================

void MyBridge::clientMessage(ClientId clientId, ChannelId clientChannelId,
                             const std::byte* data, size_t dataLen) {
  // 第一步：获取发布器
  rclcpp::GenericPublisher::SharedPtr publisher;
  std::string encoding;
  std::string schemaName;
  
  {
    const ChannelAndClientId key = {clientChannelId, clientId};
    std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);
    
    auto it = _clientAdvertisedTopics.find(key);
    if (it == _clientAdvertisedTopics.end()) {
      throw std::runtime_error("Dropping message from client " + 
                               std::to_string(clientId) + " for unknown channel " + 
                               std::to_string(clientChannelId));
    }
    
    publisher = it->second.publisher;
    encoding = it->second.encoding;
    schemaName = it->second.topicType;
  }
  
  // 第二步：定义发布 Lambda
  auto publishMessage = [publisher, this](const void* data, size_t size) {
    // 复制数据到 SerializedMessage
    rclcpp::SerializedMessage serializedMessage{size};
    auto& rclSerializedMsg = serializedMessage.get_rcl_serialized_message();
    std::memcpy(rclSerializedMsg.buffer, data, size);
    rclSerializedMsg.buffer_length = size;
    
    // 发布消息
    if (!publisher->can_loan_messages()) {
      publisher->publish(serializedMessage);
    } else {
      publisher->publish_as_loaned_msg(serializedMessage);
    }
  };
  
  // 第三步：根据编码格式处理
  if (encoding == "cdr") {
    // CDR 格式：直接发布
    publishMessage(data, dataLen);
    
  } else if (encoding == "json") {
    // JSON 格式：需要转换为 CDR
    std::shared_ptr<RosMsgParser::Parser> parser;
    
    {
      std::lock_guard<std::mutex> lock(_clientAdvertisementsMutex);
      auto parserIt = _jsonParsers.find(schemaName);
      if (parserIt != _jsonParsers.end()) {
        parser = parserIt->second;
      }
    }
    
    if (!parser) {
      throw std::runtime_error("No parser found for schema " + schemaName);
    }
    
    // 创建序列化器（线程局部存储）
    thread_local RosMsgParser::ROS2_Serializer serializer;
    serializer.reset();
    
    const std::string jsonMessage(reinterpret_cast<const char*>(data), dataLen);
    
    try {
      // JSON → CDR 转换
      parser->serializeFromJson(jsonMessage, &serializer);
      publishMessage(serializer.getBufferData(), serializer.getBufferSize());
      
    } catch (const std::exception& ex) {
      throw std::runtime_error("Failed to parse JSON message: " + std::string(ex.what()));
    }
    
  } else {
    throw std::runtime_error("Unknown encoding: " + encoding);
  }
}
```

---

## 🧪 步骤 6：编译与测试

### 6.1 编译

```bash
cd ~/ros2_ws
colcon build --packages-select my_foxglove_bridge
```

### 6.2 运行桥接节点

```bash
source install/setup.bash
ros2 run my_foxglove_bridge my_bridge_node
```

### 6.3 监听 ROS 2 Topic

打开新终端：

```bash
source install/setup.bash

# 监听 /cmd_vel topic
ros2 topic echo /cmd_vel geometry_msgs/msg/Twist
```

### 6.4 使用 Foxglove 发布消息

1. 打开 Foxglove Studio
2. 连接 `ws://localhost:8765`
3. 添加 "Publisher" 面板
4. 创建新发布器：
   - Topic: `/cmd_vel`
   - Message Type: `geometry_msgs/msg/Twist`
   - 设置 `linear.x = 0.5`
5. 启用发布器

### 6.5 预期结果

- `ros2 topic echo` 显示接收到的 Twist 消息
- 消息频率与 Foxglove 中设置的发布频率一致

---

## 🔍 代码解析

### 为什么需要 ClientAdvertisement 结构？

```cpp
struct ClientAdvertisement {
  rclcpp::GenericPublisher::SharedPtr publisher;
  std::string topicName;
  std::string topicType;
  std::string encoding;
};
```

保存客户端发布的所有必要信息，以便在收到消息时能快速找到对应的发布器。

### JSON 到 CDR 转换流程

```
Foxglove 客户端
     ↓ (JSON 格式)
  WebSocket
     ↓
 clientMessage()
     ↓
 parser->serializeFromJson()
     ↓ (CDR 格式)
 SerializedMessage
     ↓
 publisher->publish()
     ↓
 ROS 2 Network
```

### thread_local 的作用

```cpp
thread_local RosMsgParser::ROS2_Serializer serializer;
```

每个线程一个独立的 serializer 实例：

- 避免重复创建/销毁
- 避免多线程竞争
- 提高性能

---

## ⚠️ 常见问题

### 问题 1：找不到 rosx_introspection

**解决方法：**

使用 FetchContent 获取：

```cmake
include(FetchContent)
FetchContent_Declare(
  rosx_introspection
  GIT_REPOSITORY https://github.com/facontidavide/ROSX_Introspection.git
  GIT_TAG master
)
FetchContent_MakeAvailable(rosx_introspection)
```

### 问题 2：JSON 消息格式错误

**错误信息：**

```
Failed to parse JSON message: ...
```

**解决方法：**

确保 JSON 格式正确。例如 `geometry_msgs/msg/Twist`：

```json
{
  "linear": {
    "x": 0.5,
    "y": 0.0,
    "z": 0.0
  },
  "angular": {
    "x": 0.0,
    "y": 0.0,
    "z": 0.0
  }
}
```

### 问题 3：消息发布后收不到

**可能原因：** QoS 不匹配

**解决方法：**

```bash
# 检查是否有其他订阅者
ros2 topic info --verbose /cmd_vel
```

---

## ✅ 验收检查清单

- [ ] 头文件添加了 ClientAdvertisement 结构
- [ ] 添加了客户端发布相关成员变量
- [ ] clientAdvertise() 能创建发布器
- [ ] clientUnadvertise() 能清理发布器
- [ ] clientMessage() 能转发消息
- [ ] JSON 到 CDR 转换正常工作
- [ ] 编译无错误
- [ ] Foxglove 能发布消息到 ROS 2
- [ ] `ros2 topic echo` 能收到消息

---

## 📖 下一步

完成 Topic 发布后，继续阅读：[05_dynamic_discovery.md](./05_dynamic_discovery.md) - 动态 Topic 发现
