# 阶段 5：动态 Topic 发现

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [02_ros_to_websocket.md](./02_ros_to_websocket.md)
> and [06_validation_and_troubleshooting.md](./06_validation_and_troubleshooting.md).

## 📋 本阶段目标

实现自动发现和移除 ROS 2 Topic 的功能：

- ROS 图轮询线程
- Topic 列表动态更新
- Channel 自动创建和销毁

**验收标准：** 启动新的 ROS 2 节点后，桥接器自动发现并显示新 Topic

---

## 📝 步骤 1：更新头文件

### 1.1 添加轮询相关方法

**文件位置：** `include/my_foxglove_bridge/my_bridge.hpp`

```cpp
#pragma once

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <regex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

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

// Topic 和数据类型的组合
using TopicAndDatatype = std::pair<std::string, std::string>;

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
  
  // === JSON 解析器 ===
  std::unordered_map<std::string, std::shared_ptr<RosMsgParser::Parser>> _jsonParsers;
  
  // === Topic 白名单 ===
  std::vector<std::regex> _topicWhitelistPatterns;
  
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
  void rosgraphPollThread();
  void updateAdvertisedTopics();
  
  void subscribe(ChannelId channelId, const foxglove::ClientMetadata& client);
  void unsubscribe(ChannelId channelId, const foxglove::ClientMetadata& client);
  void rosMessageHandler(ChannelId channelId, SinkId sinkId,
                         std::shared_ptr<const rclcpp::SerializedMessage> msg);
  
  void clientAdvertise(ClientId clientId, const foxglove::ClientChannel& channel);
  void clientUnadvertise(ClientId clientId, ChannelId clientChannelId);
  void clientMessage(ClientId clientId, ChannelId clientChannelId, 
                     const std::byte* data, size_t dataLen);
  
  // === 辅助方法 ===
  bool isWhitelisted(const std::string& name, 
                     const std::vector<std::regex>& patterns) const;
};

}  // namespace my_foxglove_bridge
```

---

## 💻 步骤 2：实现白名单检查

### 2.1 添加白名单辅助函数

在 `my_bridge.cpp` 中添加：

```cpp
#include "my_foxglove_bridge/my_bridge.hpp"

namespace my_foxglove_bridge {

using namespace std::chrono_literals;
using namespace std::placeholders;

// ============================================================================
// 辅助函数：检查名称是否匹配白名单
// ============================================================================

bool MyBridge::isWhitelisted(const std::string& name, 
                              const std::vector<std::regex>& patterns) const {
  if (patterns.empty()) {
    return true;  // 空白名单表示允许所有
  }
  
  for (const auto& pattern : patterns) {
    if (std::regex_match(name, pattern)) {
      return true;
    }
  }
  return false;
}

// ============================================================================
// 辅助函数：检查是否是隐藏 topic
// ============================================================================

inline bool isHiddenTopic(const std::string& name) {
  if (name.empty()) {
    return false;
  }
  return name.front() == '_' || name.find("/_") != std::string::npos;
}

}  // namespace my_foxglove_bridge
```

---

## 💻 步骤 3：更新构造函数

### 3.1 添加白名单参数和轮询线程

在构造函数中更新：

```cpp
MyBridge::MyBridge(const rclcpp::NodeOptions& options)
    : Node("my_bridge", options) {
  
  // ... 现有代码保持不变 ...
  
  // === 读取参数 ===
  _useSimTime = this->get_parameter("use_sim_time").as_bool();
  
  // 读取 Topic 白名单
  const auto topicWhiteList = this->declare_parameter<std::vector<std::string>>(
    "topic_whitelist", std::vector<std::string>{".*"});
  
  // 编译正则表达式
  for (const auto& pattern : topicWhiteList) {
    try {
      _topicWhitelistPatterns.emplace_back(pattern);
    } catch (const std::regex_error& e) {
      RCLCPP_WARN(this->get_logger(), 
                  "Invalid regex pattern '%s': %s", pattern.c_str(), e.what());
    }
  }
  
  RCLCPP_INFO(this->get_logger(), 
              "Loaded %zu topic whitelist patterns", _topicWhitelistPatterns.size());
  
  // ... 现有代码保持不变 ...
  
  // === 创建回调组 ===
  _subscriptionCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  _clientPublishCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
  
  // === 启动轮询线程（本阶段新增）===
  _rosgraphPollThread = std::make_unique<std::thread>(
    std::bind(&MyBridge::rosgraphPollThread, this));
  
  RCLCPP_INFO(this->get_logger(), "ROS graph polling thread started");
  
  // ... 后续代码保持不变 ...
}
```

---

## 💻 步骤 4：实现轮询线程

### 4.1 rosgraphPollThread() 函数

```cpp
// ============================================================================
// ROS 图轮询线程
// ============================================================================

void MyBridge::rosgraphPollThread() {
  // 初始扫描
  RCLCPP_INFO(this->get_logger(), "Starting initial ROS graph scan...");
  updateAdvertisedTopics();
  
  // 获取图事件监视器
  auto graphEvent = this->get_graph_event();
  
  // 进入轮询循环
  while (!_shuttingDown && rclcpp::ok()) {
    try {
      // 等待图变化，超时 200ms
      this->wait_for_graph_change(graphEvent, 200ms);
      
      // 检查是否有事件触发
      bool triggered = graphEvent->check_and_clear();
      if (triggered) {
        RCLCPP_DEBUG(this->get_logger(), "ROS graph change detected");
        
        // 更新 Topic 列表
        updateAdvertisedTopics();
        
        // 批量处理：等待 500ms，避免频繁刷新
        // ROS 节点启动时会产生多次图变化
        std::this_thread::sleep_for(500ms);
      }
    } catch (const std::exception& ex) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Exception in rosgraphPollThread: %s", ex.what());
    }
  }
  
  RCLCPP_DEBUG(this->get_logger(), "ROS graph polling thread exiting");
}
```

---

## 💻 步骤 5：实现 Topic 更新逻辑

### 5.1 updateAdvertisedTopics() 函数

这是本阶段最核心的函数：

```cpp
// ============================================================================
// Topic 更新逻辑
// ============================================================================

void MyBridge::updateAdvertisedTopics() {
  if (!rclcpp::ok()) {
    return;
  }
  
  // === 第一步：获取当前所有 Topic ===
  auto topicNamesAndTypes = get_topic_names_and_types();
  
  // === 第二步：构建最新的 Topic 集合 ===
  std::unordered_set<TopicAndDatatype, PairHash> latestTopics;
  latestTopics.reserve(topicNamesAndTypes.size());
  
  for (const auto& topicEntry : topicNamesAndTypes) {
    const auto& topicName = topicEntry.first;
    const auto& datatypes = topicEntry.second;
    
    // 跳过隐藏 Topic（以_开头或包含/_）
    if (isHiddenTopic(topicName)) {
      RCLCPP_DEBUG(this->get_logger(), "Skipping hidden topic: %s", topicName.c_str());
      continue;
    }
    
    // 检查白名单
    if (isWhitelisted(topicName, _topicWhitelistPatterns)) {
      for (const auto& datatype : datatypes) {
        latestTopics.emplace(topicName, datatype);
      }
    } else {
      RCLCPP_DEBUG(this->get_logger(), 
                   "Skipping topic not on whitelist: %s", topicName.c_str());
    }
  }
  
  RCLCPP_DEBUG(this->get_logger(), 
               "Found %zu topics after filtering", latestTopics.size());
  
  // === 第三步：移除不存在的 Channel ===
  std::lock_guard<std::mutex> lock(_subscriptionsMutex);
  
  for (auto channelIt = _channels.begin(); channelIt != _channels.end(); ) {
    auto& channel = channelIt->second;
    std::string channelTopic = channel.topic();
    std::string schemaName = channel.schema().value().name;
    TopicAndDatatype topicAndSchema = {channelTopic, schemaName};
    
    // 如果最新列表中不存在该 Topic，则删除 Channel
    if (latestTopics.find(topicAndSchema) == latestTopics.end()) {
      RCLCPP_INFO(this->get_logger(), 
                  "Removing channel %lu for topic \"%s\" (%s)", 
                  channel.id(), channelTopic.c_str(), schemaName.c_str());
      
      channel.close();  // 通知所有订阅的客户端
      channelIt = _channels.erase(channelIt);  // erase 返回下一个迭代器
    } else {
      ++channelIt;
    }
  }
  
  // === 第四步：创建新的 Channel ===
  for (const auto& topicAndDatatype : latestTopics) {
    const auto& topic = topicAndDatatype.first;
    const auto& datatype = topicAndDatatype.second;
    
    // 检查是否已存在该 Topic 的 Channel
    bool alreadyExists = false;
    for (const auto& [channelId, channel] : _channels) {
      if (channel.topic() == topic && channel.schema().value().name == datatype) {
        alreadyExists = true;
        break;
      }
    }
    
    if (alreadyExists) {
      continue;  // 已存在，跳过
    }
    
    // === 第五步：加载消息定义 ===
    std::optional<foxglove::Schema> schema = foxglove::Schema();
    schema->name = datatype;
    std::string messageEncoding = "cdr";
    
    // 尝试加载 .msg 定义
    try {
      // 简化处理：构建基本的 schema
      // 实际应用中可以使用 MessageDefinitionCache 加载完整定义
      std::string msgDef = "# Type: " + datatype + "\n";
      schema->encoding = "ros2msg";
      schema->data = reinterpret_cast<const std::byte*>(msgDef.data());
      schema->data_len = msgDef.size();
      
    } catch (const std::exception& e) {
      RCLCPP_WARN(this->get_logger(), 
                  "Could not load definition for type %s: %s", 
                  datatype.c_str(), e.what());
      // 使用空 schema 继续
    }
    
    // === 第六步：创建 Channel ===
    auto channelResult = foxglove::RawChannel::create(
      topic, messageEncoding, schema, _context);
    
    if (!channelResult.has_value()) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Failed to create channel for topic \"%s\" (%s): %s",
                   topic.c_str(), datatype.c_str(), 
                   foxglove::strerror(channelResult.error()));
      continue;
    }
    
    ChannelId channelId = channelResult.value().id();
    _channels.insert({channelId, std::move(channelResult.value())});
    
    RCLCPP_INFO(this->get_logger(), 
                "Created channel %lu for topic \"%s\" (%s)", 
                channelId, topic.c_str(), datatype.c_str());
  }
  
  RCLCPP_INFO(this->get_logger(), 
              "Topic update complete. Total channels: %zu", _channels.size());
}
```

---

## 💻 步骤 6：更新析构函数

```cpp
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

### 7.3 测试动态发现

**终端 1 - 查看桥接节点输出：**

```bash
# 应该看到初始扫描的日志
[INFO] Starting initial ROS graph scan...
[INFO] Created channel X for topic "/rosout"
```

**终端 2 - 启动新的发布器：**

```bash
source install/setup.bash

# 启动 talker 节点
ros2 run demo_nodes_cpp talker
```

**预期输出（终端 1）：**

```
[INFO] ROS graph change detected
[INFO] Created channel X for topic "/chatter" (std_msgs/msg/String)
[INFO] Topic update complete. Total channels: X
```

### 7.4 在 Foxglove 中验证

1. 打开 Foxglove Studio
2. 连接 `ws://localhost:8765`
3. 点击 "Topics" 面板
4. 启动 talker 节点后，应该看到 `/chatter` topic 自动出现

---

## 🔍 代码解析

### ROS 图事件机制

```cpp
auto graphEvent = this->get_graph_event();
this->wait_for_graph_change(graphEvent, 200ms);
bool triggered = graphEvent->check_and_clear();
```

ROS 2 提供图事件机制，当节点/Topic/Service 变化时触发：

- `get_graph_event()` - 获取事件监视器
- `wait_for_graph_change()` - 阻塞等待事件
- `check_and_clear()` - 检查并清除事件标志

### 三步更新策略

```
1. 收集最新列表
       ↓
2. 删除不存在的
       ↓
3. 新增缺少的
```

这种策略确保：

- 不会遗漏任何 Topic
- 及时清理已删除的 Topic
- 避免重复创建

### 隐藏 Topic 过滤

```cpp
bool isHiddenTopic(const std::string& name) {
  return name.front() == '_' || name.find("/_") != std::string::npos;
}
```

ROS 2 约定以 `_` 开头的 Topic 是隐藏的（如 `/_ros2cli_*`），应该被忽略。

---

## ⚠️ 常见问题

### 问题 1：轮询线程不启动

**可能原因：** 构造函数中线程启动顺序问题

**解决方法：**

```cpp
// 确保在其他依赖初始化之后启动线程
_rosgraphPollThread = std::make_unique<std::thread>(
  std::bind(&MyBridge::rosgraphPollThread, this));
```

### 问题 2：Topic 发现延迟

**可能原因：** 批量处理延时导致

**解决方法：**

```cpp
// 减少延时（但会增加 CPU 使用）
std::this_thread::sleep_for(100ms);  // 改为 100ms
```

### 问题 3：白名单不生效

**可能原因：** 正则表达式语法错误

**解决方法：**

```bash
# 测试正则表达式
python3 -c "import re; print(re.match('your_pattern', '/your/topic'))"
```

---

## 📊 性能优化建议

### 1. 增加日志级别控制

```cpp
// 在构造函数中
this->declare_parameter<bool>("debug_mode", false);
if (this->get_parameter("debug_mode").as_bool()) {
  auto logger = this->get_logger();
  rclcpp::Logger::set_level(logger, rclcpp::Logger::Level::Debug);
}
```

### 2. 优化正则表达式匹配

```cpp
// 预编译正则表达式，避免重复编译
_topicWhitelistPatterns.reserve(patterns.size());
for (const auto& pattern : patterns) {
  _topicWhitelistPatterns.emplace_back(pattern);
}
```

### 3. 减少锁竞争

```cpp
// 只在必要时加锁
{
  std::lock_guard<std::mutex> lock(_subscriptionsMutex);
  // 只在删除 Channel 时需要锁
}
// Channel 创建不需要锁
```

---

## ✅ 验收检查清单

- [ ] 头文件添加了轮询线程成员
- [ ] 添加了白名单支持
- [ ] rosgraphPollThread() 实现轮询逻辑
- [ ] updateAdvertisedTopics() 实现增删逻辑
- [ ] 编译无错误
- [ ] 启动新节点后自动发现 Topic
- [ ] 节点关闭后 Channel 被移除
- [ ] Foxglove 中能看到新 Topic

---

## 📖 下一步

完成动态发现后，继续阅读：[06_service_support.md](./06_service_support.md) - Service 支持
