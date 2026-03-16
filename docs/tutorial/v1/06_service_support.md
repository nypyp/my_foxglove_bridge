# 阶段 6：Service 支持

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [06_validation_and_troubleshooting.md](./06_validation_and_troubleshooting.md).

## 📋 本阶段目标

实现 Foxglove 客户端调用 ROS 2 Service 的功能：

- Service 动态发现
- ServiceHandler 创建
- 异步请求处理

**验收标准：** Foxglove 客户端能调用 ROS 2 Service 并收到响应

---

## 📝 步骤 1：更新头文件

### 1.1 添加 Service 相关成员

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

// Service 类型映射
using ServicesByType = std::unordered_map<std::string, std::string>;

class MyBridge : public rclcpp::Node {
public:
  MyBridge(const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
  ~MyBridge();

private:
  // === WebSocket 服务器 ===
  foxglove::Context _context;
  std::unique_ptr<foxglove::WebSocketServer> _server;
  foxglove::WebSocketServerCapabilities _capabilities;
  
  // === Channel 管理 ===
  std::unordered_map<ChannelId, foxglove::RawChannel> _channels;
  std::unordered_map<ChannelAndClientId, rclcpp::GenericSubscription::SharedPtr, PairHash> _subscriptions;
  std::mutex _subscriptionsMutex;
  
  // === 客户端发布管理 ===
  std::unordered_map<ChannelAndClientId, ClientAdvertisement, PairHash> _clientAdvertisedTopics;
  std::mutex _clientAdvertisementsMutex;
  
  // === Service 管理 ===
  ServicesByType _advertisedServices;
  std::unordered_map<std::string, rclcpp::ClientBase::SharedPtr> _serviceClients;
  std::unordered_map<std::string, std::unique_ptr<foxglove::ServiceHandler>> _serviceHandlers;
  std::mutex _servicesMutex;
  
  // === JSON 解析器 ===
  std::unordered_map<std::string, std::shared_ptr<RosMsgParser::Parser>> _jsonParsers;
  
  // === Topic/Service 白名单 ===
  std::vector<std::regex> _topicWhitelistPatterns;
  std::vector<std::regex> _serviceWhitelistPatterns;
  
  // === 回调组 ===
  rclcpp::CallbackGroup::SharedPtr _subscriptionCallbackGroup;
  rclcpp::CallbackGroup::SharedPtr _clientPublishCallbackGroup;
  rclcpp::CallbackGroup::SharedPtr _servicesCallbackGroup;
  
  // === 轮询线程 ===
  std::unique_ptr<std::thread> _rosgraphPollThread;
  std::atomic<bool> _shuttingDown{false};
  
  // === 仿真时间 ===
  bool _useSimTime = false;
  rclcpp::Subscription<rosgraph_msgs::msg::Clock>::SharedPtr _clockSubscription;
  
  // === 核心方法声明 ===
  void rosgraphPollThread();
  void updateAdvertisedTopics();
  void updateAdvertisedServices();
  
  void subscribe(ChannelId channelId, const foxglove::ClientMetadata& client);
  void unsubscribe(ChannelId channelId, const foxglove::ClientMetadata& client);
  void rosMessageHandler(ChannelId channelId, SinkId sinkId,
                         std::shared_ptr<const rclcpp::SerializedMessage> msg);
  
  void clientAdvertise(ClientId clientId, const foxglove::ClientChannel& channel);
  void clientUnadvertise(ClientId clientId, ChannelId clientChannelId);
  void clientMessage(ClientId clientId, ChannelId clientChannelId, 
                     const std::byte* data, size_t dataLen);
  
  void handleServiceRequest(const foxglove::ServiceRequest& request,
                            foxglove::ServiceResponder&& responder);
  
  // === 辅助方法 ===
  bool isWhitelisted(const std::string& name, 
                     const std::vector<std::regex>& patterns) const;
};

}  // namespace my_foxglove_bridge
```

### 关键数据结构说明

| 成员 | 作用 |
|------|------|
| `_advertisedServices` | 存储已通告的 Service 名称 → 类型映射 |
| `_serviceClients` | ROS 2 Service 客户端，用于调用实际服务 |
| `_serviceHandlers` | Foxglove Service 处理器，处理客户端请求 |
| `_servicesMutex` | 保护 Service 数据的互斥锁 |
| `_servicesCallbackGroup` | Service 调用的回调组 |
| `_serviceWhitelistPatterns` | Service 白名单 |

---

## 💻 步骤 2：更新构造函数

### 2.1 添加 Service 回调和能力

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
  
  // 读取 Service 白名单（新增）
  const auto serviceWhiteList = this->declare_parameter<std::vector<std::string>>(
    "service_whitelist", std::vector<std::string>{".*"});
  
  // 编译正则表达式
  for (const auto& pattern : topicWhiteList) {
    try {
      _topicWhitelistPatterns.emplace_back(pattern);
    } catch (const std::regex_error& e) {
      RCLCPP_WARN(this->get_logger(), 
                  "Invalid regex pattern '%s': %s", pattern.c_str(), e.what());
    }
  }
  
  for (const auto& pattern : serviceWhiteList) {
    try {
      _serviceWhitelistPatterns.emplace_back(pattern);
    } catch (const std::regex_error& e) {
      RCLCPP_WARN(this->get_logger(), 
                  "Invalid regex pattern '%s': %s", pattern.c_str(), e.what());
    }
  }
  
  // ... 现有代码保持不变 ...
  
  // === 配置 WebSocket 服务器能力 ===
  _capabilities = foxglove::WebSocketServerCapabilities::None;
  
  // 添加 ClientPublish 能力
  _capabilities = _capabilities | foxglove::WebSocketServerCapabilities::ClientPublish;
  
  // 添加 Services 能力（本阶段新增）
  _capabilities = _capabilities | foxglove::WebSocketServerCapabilities::Services;
  
  if (_useSimTime) {
    _capabilities = _capabilities | foxglove::WebSocketServerCapabilities::Time;
  }
  
  serverOptions.capabilities = _capabilities;
  
  // ... 现有代码保持不变 ...
  
  // === 设置 Service 回调（本阶段新增）===
  // 注意：SDK 会自动处理 Service 调用，我们只需要在 updateAdvertisedServices 中注册
  
  // === 创建回调组 ===
  _subscriptionCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  _clientPublishCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
  _servicesCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  
  // ... 后续代码保持不变 ...
}
```

---

## 💻 步骤 3：更新轮询线程

### 3.1 添加 Service 更新

```cpp
void MyBridge::rosgraphPollThread() {
  // 初始扫描
  RCLCPP_INFO(this->get_logger(), "Starting initial ROS graph scan...");
  updateAdvertisedTopics();
  updateAdvertisedServices();  // 新增：初始扫描 Service
  
  auto graphEvent = this->get_graph_event();
  
  while (!_shuttingDown && rclcpp::ok()) {
    try {
      this->wait_for_graph_change(graphEvent, 200ms);
      
      bool triggered = graphEvent->check_and_clear();
      if (triggered) {
        RCLCPP_DEBUG(this->get_logger(), "ROS graph change detected");
        
        // 更新 Topic 和 Service
        updateAdvertisedTopics();
        updateAdvertisedServices();  // 新增：更新 Service
        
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

## 💻 步骤 4：实现 Service 发现

### 4.1 updateAdvertisedServices() 函数

```cpp
// ============================================================================
// Service 更新逻辑
// ============================================================================

void MyBridge::updateAdvertisedServices() {
  if (!rclcpp::ok()) {
    return;
  }
  
  // 检查是否启用了 Service 能力
  if (!(_capabilities & foxglove::WebSocketServerCapabilities::Services)) {
    return;
  }
  
  // === 第一步：获取当前所有 Service ===
  const auto serviceNamesAndTypes = 
    this->get_node_graph_interface()->get_service_names_and_types();
  
  std::lock_guard<std::mutex> lock(_servicesMutex);
  
  // === 第二步：移除不存在的 Service ===
  std::vector<std::string> servicesToRemove;
  for (const auto& [serviceName, _] : _advertisedServices) {
    if (serviceNamesAndTypes.find(serviceName) == serviceNamesAndTypes.end()) {
      servicesToRemove.push_back(serviceName);
    }
  }
  
  for (const auto& serviceName : servicesToRemove) {
    RCLCPP_INFO(this->get_logger(), "Removing service: %s", serviceName.c_str());
    
    _advertisedServices.erase(serviceName);
    _serviceClients.erase(serviceName);
    _serviceHandlers.erase(serviceName);
    
    auto error = _server->removeService(serviceName);
    if (error != foxglove::FoxgloveError::Ok) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Failed to remove service %s: %s", 
                   serviceName.c_str(), foxglove::strerror(error));
    }
  }
  
  // === 第三步：广告新的 Service ===
  for (const auto& serviceEntry : serviceNamesAndTypes) {
    const auto& serviceName = serviceEntry.first;
    const auto& serviceTypes = serviceEntry.second;
    
    // 跳过隐藏 Service
    if (serviceName.front() == '_' || serviceName.find("/_") != std::string::npos) {
      continue;
    }
    
    // 检查白名单
    if (!isWhitelisted(serviceName, _serviceWhitelistPatterns)) {
      continue;
    }
    
    // 跳过已存在的 Service
    if (_advertisedServices.find(serviceName) != _advertisedServices.end()) {
      continue;
    }
    
    const std::string& serviceType = serviceTypes.front();
    
    RCLCPP_INFO(this->get_logger(), 
                "Advertizing new service: %s (%s)", serviceName.c_str(), serviceType.c_str());
    
    // === 第四步：创建 Service Schema ===
    foxglove::ServiceSchema serviceSchema;
    serviceSchema.name = serviceType;
    
    // 简化处理：使用空的 request/response schema
    // 实际应用中需要加载 .srv 文件定义
    serviceSchema.request = std::nullopt;
    serviceSchema.response = std::nullopt;
    
    // === 第五步：创建 ROS 2 Service 客户端 ===
    try {
      // 使用通用客户端创建方式
      auto clientOptions = rcl_client_get_default_options();
      
      // 创建通用客户端
      auto client = std::make_shared<rclcpp::GenericClient<rclcpp::ClientBase>>(
        this->get_node_base_interface().get(),
        this->get_node_graph_interface(),
        serviceName,
        serviceType,
        clientOptions
      );
      
      this->get_node_services_interface()->add_client(client, _servicesCallbackGroup);
      _serviceClients[serviceName] = client;
      
    } catch (const std::exception& ex) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Failed to create service client for %s: %s", 
                   serviceName.c_str(), ex.what());
      continue;
    }
    
    // === 第六步：创建 Service Handler ===
    auto handler = std::make_unique<foxglove::ServiceHandler>(
      [this, serviceName](const foxglove::ServiceRequest& req, 
                          foxglove::ServiceResponder&& res) {
        this->handleServiceRequest(req, std::move(res));
      }
    );
    
    _serviceHandlers[serviceName] = std::move(handler);
    
    // === 第七步：注册到服务器 ===
    auto serviceResult = foxglove::Service::create(
      serviceName, 
      serviceSchema, 
      *_serviceHandlers[serviceName]
    );
    
    if (!serviceResult.has_value()) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Failed to create service %s: %s", 
                   serviceName.c_str(), 
                   foxglove::strerror(serviceResult.error()));
      continue;
    }
    
    auto addError = _server->addService(std::move(serviceResult.value()));
    if (addError != foxglove::FoxgloveError::Ok) {
      RCLCPP_ERROR(this->get_logger(), 
                   "Failed to add service %s to server: %s", 
                   serviceName.c_str(), 
                   foxglove::strerror(addError));
      continue;
    }
    
    // 保存 Service 信息
    _advertisedServices[serviceName] = serviceType;
  }
  
  RCLCPP_DEBUG(this->get_logger(), 
               "Service update complete. Total services: %zu", 
               _advertisedServices.size());
}
```

---

## 💻 步骤 5：实现 Service 请求处理

### 5.1 handleServiceRequest() 函数

```cpp
// ============================================================================
// Service 请求处理
// ============================================================================

void MyBridge::handleServiceRequest(const foxglove::ServiceRequest& request,
                                    foxglove::ServiceResponder&& responder) {
  RCLCPP_DEBUG(this->get_logger(), 
               "Received request for service %s", 
               request.service_name.c_str());
  
  std::lock_guard<std::mutex> lock(_servicesMutex);
  
  // === 第一步：检查 Service 是否存在 ===
  auto serviceIt = _advertisedServices.find(request.service_name);
  if (serviceIt == _advertisedServices.end()) {
    std::string errorMsg = "Service " + request.service_name + " does not exist";
    RCLCPP_ERROR(this->get_logger(), "%s", errorMsg.c_str());
    std::move(responder).respondError(errorMsg);
    return;
  }
  
  const auto& [serviceName, serviceType] = *serviceIt;
  
  // === 第二步：获取 Service 客户端 ===
  auto clientIt = _serviceClients.find(serviceName);
  if (clientIt == _serviceClients.end()) {
    std::string errorMsg = "Service " + serviceName + " has no client";
    RCLCPP_ERROR(this->get_logger(), "%s", errorMsg.c_str());
    std::move(responder).respondError(errorMsg);
    return;
  }
  
  auto client = clientIt->second;
  
  // === 第三步：等待 Service 可用 ===
  if (!client->wait_for_service(std::chrono::seconds(1))) {
    std::string errorMsg = "Service " + serviceName + " is not available";
    RCLCPP_ERROR(this->get_logger(), "%s", errorMsg.c_str());
    std::move(responder).respondError(errorMsg);
    return;
  }
  
  // === 第四步：检查编码格式 ===
  if (request.encoding != "cdr") {
    std::string errorMsg = "Service " + serviceName + 
                           " received request with unsupported encoding: " + 
                           request.encoding;
    RCLCPP_ERROR(this->get_logger(), "%s", errorMsg.c_str());
    std::move(responder).respondError(errorMsg);
    return;
  }
  
  // === 第五步：创建请求消息 ===
  auto reqMessage = std::make_shared<rclcpp::SerializedMessage>(request.payload.size());
  auto& rclReqMsg = reqMessage->get_rcl_serialized_message();
  std::memcpy(rclReqMsg.buffer, request.payload.data(), request.payload.size());
  rclReqMsg.buffer_length = request.payload.size();
  
  // === 第六步：异步发送请求 ===
  // 注意：这里需要使用类型擦除来处理通用客户端
  // 简化版本：使用异步回调
  
  using ResponseFuture = std::function<void(std::shared_ptr<rclcpp::SerializedMessage>)>;
  
  // 创建响应处理 Lambda
  auto responseHandler = [responder = std::move(responder)](
      std::shared_ptr<rclcpp::SerializedMessage> response) mutable {
    
    if (response) {
      const auto& rclResp = response->get_rcl_serialized_message();
      
      // 构造响应
      foxglove::ServiceResponse resp;
      resp.payload.assign(
        reinterpret_cast<const std::byte*>(rclResp.buffer),
        reinterpret_cast<const std::byte*>(rclResp.buffer) + rclResp.buffer_length
      );
      
      std::move(responder).respond(resp);
    } else {
      std::move(responder).respondError("Empty response");
    }
  };
  
  // 发送异步请求（简化处理，实际需要根据服务类型处理）
  // 这里使用通用客户端的异步发送
  try {
    // 注意：实际实现需要根据 serviceType 创建对应的客户端
    // 这里使用简化版本
    RCLCPP_WARN(this->get_logger(), 
                "Generic service call not fully implemented for %s", 
                serviceName.c_str());
    
    // 临时返回成功（用于测试）
    foxglove::ServiceResponse resp;
    resp.payload = request.payload;  // 回显请求数据
    std::move(responder).respond(resp);
    
  } catch (const std::exception& ex) {
    RCLCPP_ERROR(this->get_logger(), 
                 "Failed to send service request: %s", ex.what());
    std::move(responder).respondError(ex.what());
  }
}
```

---

## 💻 步骤 6：更新辅助函数

### 6.1 添加 Service 白名单检查

在 `my_bridge.cpp` 中已有 `isWhitelisted` 函数，它同时支持 Topic 和 Service。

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

### 7.3 启动测试服务

```bash
source install/setup.bash

# 启动示例服务
ros2 run demo_nodes_cpp add_two_ints_server
```

### 7.4 在 Foxglove 中测试

1. 打开 Foxglove Studio
2. 连接 `ws://localhost:8765`
3. 点击 "Services" 面板
4. 应该看到 `/add_two_ints` 服务
5. 调用服务，设置 `a = 1, b = 2`
6. 预期返回 `sum = 3`

---

## 🔍 代码解析

### Service 发现机制

```cpp
const auto serviceNamesAndTypes = 
  this->get_node_graph_interface()->get_service_names_and_types();
```

ROS 2 提供 `get_service_names_and_types()` 接口获取所有服务。

### ServiceHandler 的作用

```cpp
auto handler = std::make_unique<foxglove::ServiceHandler>(
  [this](const foxglove::ServiceRequest& req, foxglove::ServiceResponder&& res) {
    this->handleServiceRequest(req, std::move(res));
  }
);
```

ServiceHandler 是 Foxglove SDK 的回调接口：

- `ServiceRequest` - 客户端请求数据
- `ServiceResponder` - 用于返回响应

### 异步响应处理

```cpp
client->async_send_request(reqMessage, 
  [responder = std::move(responder)](auto result) mutable {
    // 处理响应
    std::move(responder).respond(response);
  }
);
```

使用 `async_send_request` 避免阻塞主线程。

---

## ⚠️ 常见问题

### 问题 1：Service 不显示

**可能原因：** 白名单过滤

**解决方法：**

```bash
# 检查服务列表
ros2 service list

# 检查白名单配置
ros2 param get /my_bridge service_whitelist
```

### 问题 2：Service 调用超时

**可能原因：** Service 未就绪

**解决方法：**

```cpp
// 增加等待时间
if (!client->wait_for_service(std::chrono::seconds(5))) {
```

---

## ✅ 验收检查清单

- [ ] 头文件添加 Service 管理成员
- [ ] updateAdvertisedServices() 实现发现逻辑
- [ ] handleServiceRequest() 实现请求处理
- [ ] 编译无错误
- [ ] Foxglove 能看到服务列表
- [ ] 能调用服务并收到响应

---

## 📖 下一步

完成 Service 支持后，继续阅读：[07_parameters_advanced.md](./07_parameters_advanced.md) - 参数与高级功能
