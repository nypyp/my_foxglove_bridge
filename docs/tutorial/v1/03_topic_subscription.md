# 阶段 3：Topic 订阅功能

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [02_ros_to_websocket.md](./02_ros_to_websocket.md).

## 📋 本阶段目标

实现 Foxglove 客户端订阅 ROS 2 Topic 的功能：

- Channel 管理
- 订阅/取消订阅回调
- ROS 消息转发

**验收标准：** Foxglove 客户端能订阅 ROS 2 Topic 并收到实时消息

---

## 📝 步骤 1：更新头文件

### 1.1 添加 Channel 管理成员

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

class MyBridge : public rclcpp::Node {
public:
  MyBridge(const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
  ~MyBridge();
  
  // === 公共访问器 ===
  foxglove::Context& getContext() { return _context; }

private:
  // === WebSocket 服务器 ===
  foxglove::Context _context;
  std::unique_ptr<foxglove::WebSocketServer> _server;
  
  // === Channel 管理 ===
  std::unordered_map<ChannelId, foxglove::RawChannel> _channels;
  std::unordered_map<ChannelAndClientId, rclcpp::GenericSubscription::SharedPtr, PairHash> _subscriptions;
  std::mutex _subscriptionsMutex;
  
  // === 回调组 ===
  rclcpp::CallbackGroup::SharedPtr _subscriptionCallbackGroup;
  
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
};

}  // namespace my_foxglove_bridge
```

### 关键数据结构说明

| 成员 | 作用 |
|------|------|
| `_channels` | 存储所有 Channel，Key 是 ChannelId |
| `_subscriptions` | 存储订阅关系，Key 是 (ChannelId, ClientId) |
| `_subscriptionsMutex` | 保护订阅关系的互斥锁 |
| `_subscriptionCallbackGroup` | Reentrant 类型，允许多个订阅回调并发执行 |

---

## 💻 步骤 2：实现 Channel 创建

### 2.1 添加辅助函数

在 `my_bridge.cpp` 中添加：

```cpp
#include "my_foxglove_bridge/my_bridge.hpp"

namespace my_foxglove_bridge {

using namespace std::chrono_literals;
using namespace std::placeholders;

// ============================================================================
// 辅助函数：手动创建 Channel 用于测试
// ============================================================================

ChannelId createTestChannel(MyBridge* node, 
                            foxglove::WebSocketServer* server,
                            std::unordered_map<ChannelId, foxglove::RawChannel>& channels,
                            const std::string& topic,
                            const std::string& datatype) {
  // 构建 Schema
  foxglove::Schema schema;
  schema.name = datatype;
  schema.encoding = "ros2msg";
  
  // 简单示例：std_msgs/msg/String 的定义
  std::string msgDef = "string data\n";
  schema.data = reinterpret_cast<const std::byte*>(msgDef.data());
  schema.data_len = msgDef.size();
  
  // 创建 Channel
  auto channelResult = foxglove::RawChannel::create(
    topic, "cdr", std::make_optional(schema), node->getContext());
  
  if (!channelResult.has_value()) {
    RCLCPP_ERROR(node->get_logger(), "Failed to create channel: %s",
                 foxglove::strerror(channelResult.error()));
    return 0;
  }
  
  ChannelId channelId = channelResult.value().id();
  channels.emplace(channelId, std::move(channelResult.value()));
  
  RCLCPP_INFO(node->get_logger(), "Created channel %lu for topic %s", 
              channelId, topic.c_str());
  
  return channelId;
}

}  // namespace my_foxglove_bridge
```

---

## 💻 步骤 3：实现构造函数

### 3.1 更新 my_bridge.cpp 构造函数

```cpp
// ============================================================================
// 构造函数
// ============================================================================

MyBridge::MyBridge(const rclcpp::NodeOptions& options)
    : Node("my_bridge", options) {
  
  RCLCPP_INFO(this->get_logger(), "MyBridge starting...");
  
  // === 读取参数 ===
  _useSimTime = this->get_parameter("use_sim_time").as_bool();
  
  // === 创建 Context ===
  _context = foxglove::Context::create();
  
  // === 配置 WebSocket 服务器 ===
  foxglove::WebSocketServerOptions serverOptions;
  serverOptions.host = "0.0.0.0";
  serverOptions.port = 8765;
  serverOptions.context = _context;
  serverOptions.supported_encodings = {"cdr", "json"};
  
  // 设置能力（本阶段添加订阅回调）
  serverOptions.capabilities = foxglove::WebSocketServerCapabilities::None;
  
  if (_useSimTime) {
    serverOptions.capabilities = 
      serverOptions.capabilities | foxglove::WebSocketServerCapabilities::Time;
  }
  
  // === 设置回调函数 ===
  // 订阅回调
  serverOptions.callbacks.onSubscribe = 
    std::bind(&MyBridge::subscribe, this, _1, _2);
  serverOptions.callbacks.onUnsubscribe = 
    std::bind(&MyBridge::unsubscribe, this, _1, _2);
  
  // === 创建服务器 ===
  auto maybeServer = foxglove::WebSocketServer::create(serverOptions);
  if (!maybeServer.has_value()) {
    throw std::runtime_error("Failed to create WebSocket server: " + 
                             foxglove::strerror(maybeServer.error()));
  }
  _server = std::make_unique<foxglove::WebSocketServer>(std::move(maybeServer.value()));
  
  RCLCPP_INFO(this->get_logger(), "Server listening on port %d", _server->port());
  
  // === 创建回调组 ===
  _subscriptionCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  
  // === 创建测试 Channel（用于演示）===
  // 实际应用中会在阶段 5 实现动态发现
  RCLCPP_INFO(this->get_logger(), "Creating test channel for /chatter topic...");
  
  // 构建 Schema（std_msgs/String）
  foxglove::Schema schema;
  schema.name = "std_msgs/msg/String";
  schema.encoding = "ros2msg";
  std::string msgDef = "string data\n";
  schema.data = reinterpret_cast<const std::byte*>(msgDef.data());
  schema.data_len = msgDef.size();
  
  auto channelResult = foxglove::RawChannel::create(
    "/chatter", "cdr", std::make_optional(schema), _context);
  
  if (channelResult.has_value()) {
    ChannelId channelId = channelResult.value().id();
    _channels.emplace(channelId, std::move(channelResult.value()));
    RCLCPP_INFO(this->get_logger(), "Test channel %lu created for /chatter", channelId);
  }
  
  // === 仿真时间支持 ===
  if (_useSimTime) {
    _clockSubscription = this->create_subscription<rosgraph_msgs::msg::Clock>(
      "/clock", rclcpp::QoS(1).best_effort(),
      [this](std::shared_ptr<const rosgraph_msgs::msg::Clock> msg) {
        const auto timestamp = rclcpp::Time{msg->clock}.nanoseconds();
        if (timestamp >= 0) {
          _server->broadcastTime(static_cast<uint64_t>(timestamp));
        }
      });
  }
  
  RCLCPP_INFO(this->get_logger(), "MyBridge initialized");
}
```

---

## 💻 步骤 4：实现订阅回调

### 4.1 subscribe() 函数

```cpp
// ============================================================================
// 订阅处理
// ============================================================================

void MyBridge::subscribe(ChannelId channelId, const foxglove::ClientMetadata& client) {
  // 检查客户端是否有有效的 sink_id
  if (!client.sink_id.has_value()) {
    RCLCPP_ERROR(this->get_logger(), 
                 "Subscribe request from client %u without sink_id", client.id);
    return;
  }
  
  RCLCPP_INFO(this->get_logger(), 
              "Subscribe request for channel %lu from client %u (sink %lu)", 
              channelId, client.id, client.sink_id.value());
  
  std::lock_guard<std::mutex> lock(_subscriptionsMutex);
  
  // 第一步：查找 Channel 是否存在
  auto channelIt = _channels.find(channelId);
  if (channelIt == _channels.end()) {
    RCLCPP_ERROR(this->get_logger(), "Unknown channel: %lu", channelId);
    return;
  }
  
  auto& channel = channelIt->second;
  const std::string topic = channel.topic();
  const std::string datatype = channel.schema().value().name;
  
  // 第二步：确定 QoS
  auto qos = rclcpp::SystemDefaultsQoS();
  
  // 第三步：设置 QoS 不兼容回调
  rclcpp::SubscriptionEventCallbacks eventCallbacks;
  eventCallbacks.incompatible_qos_callback = 
    [this, topic, datatype](const rclcpp::QOSRequestedIncompatibleQoSInfo&) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Incompatible QoS for topic %s (%s)", topic.c_str(), datatype.c_str());
    };
  
  // 第四步：配置订阅选项
  rclcpp::SubscriptionOptions subscriptionOptions;
  subscriptionOptions.event_callbacks = eventCallbacks;
  subscriptionOptions.callback_group = _subscriptionCallbackGroup;
  
  // 第五步：创建 ROS 2 订阅者
  auto subscription = this->create_generic_subscription(
    topic, datatype, qos,
    // Lambda 回调：当 ROS 消息到达时
    [this, channelId, client](std::shared_ptr<const rclcpp::SerializedMessage> msg) {
      this->rosMessageHandler(channelId, client.sink_id.value(), msg);
    },
    subscriptionOptions);
  
  // 第六步：保存订阅关系
  _subscriptions[{channelId, client.id}] = subscription;
  
  RCLCPP_INFO(this->get_logger(), 
              "Created subscription for %s on channel %lu", topic.c_str(), channelId);
}
```

### 4.2 unsubscribe() 函数

```cpp
// ============================================================================
// 取消订阅处理
// ============================================================================

void MyBridge::unsubscribe(ChannelId channelId, const foxglove::ClientMetadata& client) {
  std::lock_guard<std::mutex> lock(_subscriptionsMutex);
  
  RCLCPP_INFO(this->get_logger(), "Unsubscribe request for channel %lu", channelId);
  
  auto key = std::make_pair(channelId, client.id);
  auto it = _subscriptions.find(key);
  
  if (it == _subscriptions.end()) {
    RCLCPP_WARN(this->get_logger(), 
                "No subscription found for channel %lu from client %u", 
                channelId, client.id);
    return;
  }
  
  const std::string topic = it->second->get_topic_name();
  RCLCPP_INFO(this->get_logger(), "Removed subscription for %s on channel %lu", 
              topic.c_str(), channelId);
  
  _subscriptions.erase(it);
}
```

---

## 💻 步骤 5：实现消息转发

### 5.1 rosMessageHandler() 函数

```cpp
// ============================================================================
// ROS 消息处理
// ============================================================================

void MyBridge::rosMessageHandler(ChannelId channelId, SinkId sinkId,
                                 std::shared_ptr<const rclcpp::SerializedMessage> msg) {
  // 重要：不要在这里调用 RCLCPP_* 日志函数
  // 否则订阅/rosout 会导致反馈循环
  
  // 第一步：获取时间戳
  const auto timestamp = this->now().nanoseconds();
  
  // 第二步：获取底层序列化数据
  const auto& rclSerializedMsg = msg->get_rcl_serialized_message();
  
  std::lock_guard<std::mutex> lock(_subscriptionsMutex);
  
  // 第三步：检查 Channel 是否仍然有效
  auto channelIt = _channels.find(channelId);
  if (channelIt == _channels.end()) {
    return;  // Channel 已被移除，丢弃消息
  }
  
  auto& channel = channelIt->second;
  
  // 第四步：通过 Channel 发送消息给指定的客户端
  channel.log(
    reinterpret_cast<const std::byte*>(rclSerializedMsg.buffer),
    rclSerializedMsg.buffer_length,
    timestamp,
    sinkId  // 目标客户端 ID
  );
}
```

---

## 💻 步骤 6：更新析构函数

```cpp
// ============================================================================
// 析构函数
// ============================================================================

MyBridge::~MyBridge() {
  _shuttingDown = true;
  RCLCPP_INFO(this->get_logger(), "Shutting down...");
  
  // 等待轮询线程退出
  if (_rosgraphPollThread) {
    _rosgraphPollThread->join();
  }
  
  // 停止服务器
  _server->stop();
  
  RCLCPP_INFO(this->get_logger(), "Shutdown complete");
}
```

---

## 🧪 步骤 7：编译与测试

### 7.1 编译

```bash
cd ~/ros2_ws
colcon build --packages-select my_foxglove_bridge
```

### 7.2 运行桥接节点

```bash
source install/setup.bash
ros2 run my_foxglove_bridge my_bridge_node
```

### 7.3 运行测试发布器

打开新终端，发布测试消息：

```bash
source install/setup.bash

# 使用 talker 节点发布
ros2 run demo_nodes_cpp talker

# 或者手动发布
ros2 topic pub /chatter std_msgs/msg/String '{data: "Hello Foxglove"}' -r 1
```

### 7.4 连接 Foxglove Studio

1. 打开 Foxglove Studio
2. 连接 `ws://localhost:8765`
3. 添加 "Topic" 面板
4. 订阅 `/chatter` topic

### 7.5 预期结果

- Foxglove 中能看到 `/chatter` topic
- 实时显示发布的字符串消息

---

## 🔍 代码解析

### 为什么需要锁？

```cpp
std::lock_guard<std::mutex> lock(_subscriptionsMutex);
```

因为 ROS 消息回调和 WebSocket 回调在不同线程执行，必须用锁保护共享数据。

### Lambda 捕获的作用

```cpp
[this, channelId, client](std::shared_ptr<const rclcpp::SerializedMessage> msg) {
  this->rosMessageHandler(channelId, client.sink_id.value(), msg);
}
```

- `this` - 访问类成员
- `channelId` - 知道是哪个 Channel 的消息
- `client` - 知道是哪个客户端订阅的

### GenericSubscription 的优势

```cpp
create_generic_subscription(topic, datatype, qos, callback, options)
```

不需要预先知道消息类型，可以订阅任意 Topic！

---

## ⚠️ 常见问题

### 问题 1：订阅后收不到消息

**可能原因：**

- QoS 不匹配
- Topic 名称不一致

**解决方法：**

```bash
# 查看实际发布的 topic
ros2 topic list

# 查看 topic 类型
ros2 topic type /chatter

# 查看 QoS
ros2 topic info --verbose /chatter
```

### 问题 2：编译错误 'incomplete type'

**可能原因：** Foxglove 头文件未正确包含

**解决方法：**

```cpp
// 确保包含这些头文件
#include <foxglove/foxglove.hpp>
#include <foxglove/server.hpp>
```

### 问题 3：消息乱码

**可能原因：** 编码格式不匹配

**解决方法：**

- 确保 `supported_encodings = {"cdr", "json"}`
- Foxglove 使用 CDR 编码接收

---

## ✅ 验收检查清单

- [ ] 头文件添加了 Channel 管理成员
- [ ] 构造函数创建了测试 Channel
- [ ] subscribe() 能创建 ROS 订阅者
- [ ] unsubscribe() 能清理订阅
- [ ] rosMessageHandler() 能转发消息
- [ ] 编译无错误
- [ ] Foxglove 能订阅并看到消息
- [ ] 取消订阅后不再收到消息

---

## 📖 下一步

完成 Topic 订阅后，继续阅读：[04_topic_publishing.md](./04_topic_publishing.md) - Topic 发布功能
