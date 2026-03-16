# 阶段 7：参数与高级功能

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [06_validation_and_troubleshooting.md](./06_validation_and_troubleshooting.md).

## 📋 本阶段目标

实现完整的 Foxglove Bridge 功能：

- 参数读写
- 参数订阅
- TLS 加密支持
- 仿真时间
- 连接图发布

**验收标准：** 完整功能的桥接器，支持所有 Foxglove 核心功能

---

## 📝 步骤 1：更新头文件

### 1.1 添加参数管理成员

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
#include <vector>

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
  std::vector<std::regex> _assetUriAllowlistPatterns;
  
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
  
  // === 客户端数量发布 ===
  rclcpp::Publisher<std_msgs::msg::UInt32>::SharedPtr _clientCountPublisher;
  bool _publishClientCount = false;
  
  // === 连接图订阅 ===
  std::atomic<bool> _subscribeGraphUpdates{false};
  bool _includeHidden = false;
  
  // === QoS 设置 ===
  size_t _minQosDepth = 10;
  size_t _maxQosDepth = 100;
  std::vector<std::regex> _bestEffortQosTopicWhiteListPatterns;
  
  // === TLS 配置 ===
  bool _useTls = false;
  std::string _certfile;
  std::string _keyfile;
  
  // === 核心方法声明 ===
  void rosgraphPollThread();
  void updateAdvertisedTopics();
  void updateAdvertisedServices();
  void updateConnectionGraph();
  
  void subscribeConnectionGraph(bool subscribe);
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
  
  void fetchAsset(const std::string_view uri, foxglove::FetchAssetResponder&& responder);
  
  void onClientConnect();
  void onClientDisconnect();
  void publishClientCount();
  
  // === 辅助方法 ===
  bool isWhitelisted(const std::string& name, 
                     const std::vector<std::regex>& patterns) const;
  bool isHiddenName(const std::string& name) const;
  rclcpp::QoS determineQoS(const std::string& topic);
};

}  // namespace my_foxglove_bridge
```

---

## 💻 步骤 2：更新构造函数

### 2.1 添加完整参数支持

```cpp
MyBridge::MyBridge(const rclcpp::NodeOptions& options)
    : Node("my_bridge", options) {
  
  RCLCPP_INFO(this->get_logger(), "MyBridge starting...");
  
  // === 读取参数 ===
  const auto port = this->declare_parameter<int>("port", 8765);
  const auto address = this->declare_parameter<std::string>("address", "0.0.0.0");
  _useSimTime = this->declare_parameter<bool>("use_sim_time", false);
  _publishClientCount = this->declare_parameter<bool>("publish_client_count", false);
  _includeHidden = this->declare_parameter<bool>("include_hidden", false);
  _minQosDepth = static_cast<size_t>(this->declare_parameter<int>("min_qos_depth", 10));
  _maxQosDepth = static_cast<size_t>(this->declare_parameter<int>("max_qos_depth", 100));
  
  // TLS 参数
  _useTls = this->declare_parameter<bool>("use_tls", false);
  _certfile = this->declare_parameter<std::string>("certfile", "");
  _keyfile = this->declare_parameter<std::string>("keyfile", "");
  
  // 白名单参数
  const auto topicWhiteList = this->declare_parameter<std::vector<std::string>>(
    "topic_whitelist", std::vector<std::string>{".*"});
  const auto serviceWhiteList = this->declare_parameter<std::vector<std::string>>(
    "service_whitelist", std::vector<std::string>{".*"});
  const auto assetUriAllowlist = this->declare_parameter<std::vector<std::string>>(
    "asset_uri_allowlist", std::vector<std::string>{"^package://.*", "^file://.*"});
  const auto bestEffortQosWhiteList = this->declare_parameter<std::vector<std::string>>(
    "best_effort_qos_whitelist", std::vector<std::string>{});
  
  // 编译正则表达式
  auto compilePatterns = [this](const std::vector<std::string>& patterns, 
                                 std::vector<std::regex>& output) {
    for (const auto& pattern : patterns) {
      try {
        output.emplace_back(pattern);
      } catch (const std::regex_error& e) {
        RCLCPP_WARN(this->get_logger(), 
                    "Invalid regex pattern '%s': %s", pattern.c_str(), e.what());
      }
    }
  };
  
  compilePatterns(topicWhiteList, _topicWhitelistPatterns);
  compilePatterns(serviceWhiteList, _serviceWhitelistPatterns);
  compilePatterns(assetUriAllowlist, _assetUriAllowlistPatterns);
  compilePatterns(bestEffortQosWhiteList, _bestEffortQosTopicWhiteListPatterns);
  
  RCLCPP_INFO(this->get_logger(), "Loaded %zu topic whitelist patterns", 
              _topicWhitelistPatterns.size());
  
  // === 创建 Context ===
  _context = foxglove::Context::create();
  
  // === 配置 WebSocket 服务器 ===
  foxglove::WebSocketServerOptions serverOptions;
  serverOptions.host = address;
  serverOptions.port = static_cast<uint16_t>(port);
  serverOptions.context = _context;
  serverOptions.supported_encodings = {"cdr", "json"};
  
  // 设置能力
  _capabilities = foxglove::WebSocketServerCapabilities::ClientPublish |
                  foxglove::WebSocketServerCapabilities::Parameters |
                  foxglove::WebSocketServerCapabilities::ParametersSubscribe |
                  foxglove::WebSocketServerCapabilities::Services |
                  foxglove::WebSocketServerCapabilities::ConnectionGraph |
                  foxglove::WebSocketServerCapabilities::Assets;
  
  if (_useSimTime) {
    _capabilities = _capabilities | foxglove::WebSocketServerCapabilities::Time;
  }
  
  serverOptions.capabilities = _capabilities;
  
  // === TLS 配置 ===
  if (_useTls) {
    if (_certfile.empty() || !std::filesystem::exists(_certfile)) {
      throw std::invalid_argument("certfile must be provided and exist when TLS is enabled");
    }
    if (_keyfile.empty() || !std::filesystem::exists(_keyfile)) {
      throw std::invalid_argument("keyfile must be provided and exist when TLS is enabled");
    }
    
    // 读取证书和密钥文件
    std::ifstream certFile(_certfile, std::ios::binary);
    std::vector<std::byte> certData((std::istreambuf_iterator<char>(certFile)),
                                     std::istreambuf_iterator<char>());
    
    std::ifstream keyFile(_keyfile, std::ios::binary);
    std::vector<std::byte> keyData((std::istreambuf_iterator<char>(keyFile)),
                                    std::istreambuf_iterator<char>());
    
    serverOptions.tls_identity = foxglove::TlsIdentity{
      .cert = certData,
      .key = keyData
    };
    
    RCLCPP_INFO(this->get_logger(), "TLS enabled");
  }
  
  // === 设置回调函数 ===
  serverOptions.callbacks.onSubscribe = 
    std::bind(&MyBridge::subscribe, this, _1, _2);
  serverOptions.callbacks.onUnsubscribe = 
    std::bind(&MyBridge::unsubscribe, this, _1, _2);
  serverOptions.callbacks.onClientAdvertise = 
    std::bind(&MyBridge::clientAdvertise, this, _1, _2);
  serverOptions.callbacks.onClientUnadvertise = 
    std::bind(&MyBridge::clientUnadvertise, this, _1, _2);
  serverOptions.callbacks.onMessageData = 
    std::bind(&MyBridge::clientMessage, this, _1, _2, _3, _4);
  
  // 连接图回调
  serverOptions.callbacks.onConnectionGraphSubscribe = 
    std::bind(&MyBridge::subscribeConnectionGraph, this, true);
  
  // 客户端连接回调
  if (_publishClientCount) {
    serverOptions.callbacks.onClientConnect = 
      std::bind(&MyBridge::onClientConnect, this);
    serverOptions.callbacks.onClientDisconnect = 
      std::bind(&MyBridge::onClientDisconnect, this);
  }
  
  // 资源获取回调
  serverOptions.fetch_asset = 
    std::bind(&MyBridge::fetchAsset, this, _1, _2);
  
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
  _clientPublishCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
  _servicesCallbackGroup = this->create_callback_group(rclcpp::CallbackGroupType::Reentrant);
  
  // === 客户端数量发布器 ===
  if (_publishClientCount) {
    _clientCountPublisher = this->create_publisher<std_msgs::msg::UInt32>(
      "/foxglove_bridge/client_count", 
      rclcpp::QoS{rclcpp::KeepLast(1)}.transient_local());
    
    auto initMsg = std_msgs::msg::UInt32();
    initMsg.data = _server->clientCount();
    _clientCountPublisher->publish(initMsg);
  }
  
  // === 启动轮询线程 ===
  _rosgraphPollThread = std::make_unique<std::thread>(
    std::bind(&MyBridge::rosgraphPollThread, this));
  
  RCLCPP_INFO(this->get_logger(), "ROS graph polling thread started");
  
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
    
    RCLCPP_INFO(this->get_logger(), "Using simulation time");
  }
  
  RCLCPP_INFO(this->get_logger(), "MyBridge initialized");
}
```

---

## 💻 步骤 3：实现连接图更新

### 3.1 updateConnectionGraph() 函数

```cpp
// ============================================================================
// 连接图更新
// ============================================================================

void MyBridge::updateConnectionGraph() {
  if (!_subscribeGraphUpdates) {
    return;
  }
  
  auto topicNamesAndTypes = get_topic_names_and_types();
  foxglove::ConnectionGraph graph;
  
  // 发布/订阅者信息
  std::unordered_map<std::string, std::unordered_set<std::string>> publishers;
  std::unordered_map<std::string, std::unordered_set<std::string>> subscribers;
  
  for (const auto& topicEntry : topicNamesAndTypes) {
    const auto& topicName = topicEntry.first;
    
    if (!isWhitelisted(topicName, _topicWhitelistPatterns)) {
      continue;
    }
    
    // 获取发布者信息
    const auto pubInfo = get_publishers_info_by_topic(topicName);
    for (const auto& pub : pubInfo) {
      const auto& ns = pub.node_namespace();
      const auto sep = (!ns.empty() && ns.back() == '/') ? "" : "/";
      publishers[topicName].insert(ns + sep + pub.node_name());
    }
    
    // 获取订阅者信息
    const auto subInfo = get_subscriptions_info_by_topic(topicName);
    for (const auto& sub : subInfo) {
      const auto& ns = sub.node_namespace();
      const auto sep = (!ns.empty() && ns.back() == '/') ? "" : "/";
      subscribers[topicName].insert(ns + sep + sub.node_name());
    }
  }
  
  // 服务提供者信息
  std::unordered_map<std::string, std::unordered_set<std::string>> serviceProviders;
  for (const auto& fqnNodeName : get_node_names()) {
    const auto [nodeNs, nodeName] = getNodeAndNodeNamespace(fqnNodeName);
    const auto serviceNamesAndTypes = get_service_names_and_types_by_node(nodeName, nodeNs);
    
    for (const auto& [serviceName, serviceTypes] : serviceNamesAndTypes) {
      if (isWhitelisted(serviceName, _serviceWhitelistPatterns)) {
        serviceProviders[serviceName].insert(fqnNodeName);
      }
    }
  }
  
  // 设置到连接图
  for (const auto& [topicName, pubIds] : publishers) {
    std::vector<std::string> ids(pubIds.begin(), pubIds.end());
    graph.setPublishedTopic(topicName, ids);
  }
  
  for (const auto& [topicName, subIds] : subscribers) {
    std::vector<std::string> ids(subIds.begin(), subIds.end());
    graph.setSubscribedTopic(topicName, ids);
  }
  
  for (const auto& [serviceName, providerIds] : serviceProviders) {
    std::vector<std::string> ids(providerIds.begin(), providerIds.end());
    graph.setAdvertisedService(serviceName, ids);
  }
  
  // 发布连接图
  RCLCPP_DEBUG(this->get_logger(), "Publishing connection graph");
  _server->publishConnectionGraph(graph);
}
```

### 3.2 subscribeConnectionGraph() 函数

```cpp
void MyBridge::subscribeConnectionGraph(bool subscribe) {
  RCLCPP_INFO(this->get_logger(), 
              "Received connection graph subscribe request");
  _subscribeGraphUpdates = subscribe;
  if (subscribe) {
    updateConnectionGraph();
  }
}
```

---

## 💻 步骤 4：实现客户端管理

### 4.1 客户端连接/断开回调

```cpp
// ============================================================================
// 客户端管理
// ============================================================================

void MyBridge::onClientConnect() {
  publishClientCount();
}

void MyBridge::onClientDisconnect() {
  publishClientCount();
}

void MyBridge::publishClientCount() {
  if (!_clientCountPublisher) {
    return;
  }
  
  const auto currentCount = _server->clientCount();
  auto msg = std_msgs::msg::UInt32{};
  msg.data = currentCount;
  _clientCountPublisher->publish(msg);
  
  RCLCPP_DEBUG(this->get_logger(), "Client count: %u", currentCount);
}
```

---

## 💻 步骤 5：实现 QoS 确定

### 5.1 determineQoS() 函数

```cpp
// ============================================================================
// QoS 确定
// ============================================================================

rclcpp::QoS MyBridge::determineQoS(const std::string& topic) {
  size_t depth = 0;
  size_t reliabilityReliableEndpointsCount = 0;
  size_t durabilityTransientLocalEndpointsCount = 0;
  
  const auto publisherInfo = this->get_publishers_info_by_topic(topic);
  
  for (const auto& publisher : publisherInfo) {
    const auto& qos = publisher.qos_profile();
    
    if (qos.reliability() == rclcpp::ReliabilityPolicy::Reliable) {
      ++reliabilityReliableEndpointsCount;
    }
    if (qos.durability() == rclcpp::DurabilityPolicy::TransientLocal) {
      ++durabilityTransientLocalEndpointsCount;
    }
    
    const size_t publisherHistoryDepth = std::max(static_cast<size_t>(1), qos.depth());
    depth += publisherHistoryDepth;
  }
  
  // 应用最小/最大深度限制
  depth = std::max(depth, _minQosDepth);
  if (depth > _maxQosDepth) {
    RCLCPP_WARN(this->get_logger(), 
                "Limiting history depth for topic '%s' to %zu (was %zu)",
                topic.c_str(), _maxQosDepth, depth);
    depth = _maxQosDepth;
  }
  
  rclcpp::QoS qos{rclcpp::KeepLast(depth)};
  
  // 检查白名单，强制使用 Best Effort
  if (isWhitelisted(topic, _bestEffortQosTopicWhiteListPatterns)) {
    qos.best_effort();
  } else if (!publisherInfo.empty() && 
             reliabilityReliableEndpointsCount == publisherInfo.size()) {
    qos.reliable();
  } else {
    qos.best_effort();
  }
  
  // Durability 策略
  if (!publisherInfo.empty() && 
      durabilityTransientLocalEndpointsCount == publisherInfo.size()) {
    qos.transient_local();
  } else {
    qos.durability_volatile();
  }
  
  return qos;
}
```

---

## 💻 步骤 6：实现资源获取

### 6.1 fetchAsset() 函数

```cpp
// ============================================================================
// 资源获取
// ============================================================================

void MyBridge::fetchAsset(const std::string_view uriView,
                          foxglove::FetchAssetResponder&& responder) {
  std::string uri(uriView);
  
  try {
    // 安全检查：拒绝包含 ".." 或不在白名单的 URI
    if (uri.find("..") != std::string::npos || 
        !isWhitelisted(uri, _assetUriAllowlistPatterns)) {
      throw std::runtime_error("Asset URI not allowed: " + uri);
    }
    
    // 使用 resource_retriever 获取资源
    resource_retriever::Retriever resourceRetriever;
    const auto memoryResource = resourceRetriever.get(uri);
    
    std::vector<std::byte> data(memoryResource.size);
    std::memcpy(data.data(), memoryResource.data.get(), memoryResource.size);
    
    std::move(responder).respondOk(data);
    
  } catch (const std::exception& ex) {
    RCLCPP_WARN(this->get_logger(), 
                "Failed to retrieve asset '%s': %s", uri.c_str(), ex.what());
    std::move(responder).respondError("Failed to retrieve asset: " + uri);
  }
}
```

---

## 💻 步骤 7：实现辅助函数

### 7.1 isHiddenName() 函数

```cpp
// ============================================================================
// 辅助函数
// ============================================================================

bool MyBridge::isHiddenName(const std::string& name) const {
  if (name.empty()) {
    return false;
  }
  if (!_includeHidden) {
    return name.front() == '_' || name.find("/_") != std::string::npos;
  }
  return false;
}
```

### 7.2 updateAdvertisedTopics() 和 updateAdvertisedServices()

参考阶段 5 的实现，添加 `isHiddenName()` 检查即可。

---

## 💻 步骤 8：更新析构函数

```cpp
MyBridge::~MyBridge() {
  _shuttingDown = true;
  RCLCPP_INFO(this->get_logger(), "Shutting down...");
  
  if (_rosgraphPollThread) {
    _rosgraphPollThread->join();
  }
  
  _server->stop();
  
  RCLCPP_INFO(this->get_logger(), "Shutdown complete");
}
```

---

## 🧪 步骤 9：编译与测试

### 9.1 添加资源检索器依赖

在 `CMakeLists.txt` 中添加：

```cmake
find_package(resource_retriever REQUIRED)

ament_target_dependencies(my_bridge_component
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
  foxglove
  rosx_introspection
  resource_retriever
)
```

### 9.2 编译

```bash
cd ~/ros2_ws
colcon build --packages-select my_foxglove_bridge
```

### 9.3 运行完整测试

```bash
source install/setup.bash

# 运行桥接节点（启用所有功能）
ros2 run my_foxglove_bridge my_bridge_node \
  --ros-args \
  -p port:=8765 \
  -p topic_whitelist:=[".*"] \
  -p service_whitelist:=[".*"] \
  -p publish_client_count:=true
```

### 9.4 在 Foxglove 中测试所有功能

1. **Topic 订阅** - 添加 Topic 面板，查看实时数据
2. **Topic 发布** - 添加 Publisher 面板，发布消息
3. **Service 调用** - 添加 Service 面板，调用服务
4. **参数查看** - 添加 Parameters 面板，查看/设置参数
5. **连接图** - 查看节点连接关系

---

## 🔍 代码解析

### TLS 加密原理

```cpp
// 读取证书文件
std::ifstream certFile(_certfile, std::ios::binary);
std::vector<std::byte> certData(...);

serverOptions.tls_identity = foxglove::TlsIdentity{
  .cert = certData,
  .key = keyData
};
```

TLS 通过证书和密钥加密 WebSocket 连接，防止中间人攻击。

### QoS 自适应匹配

```cpp
if (所有发布者都是 Reliable) {
  使用 Reliable;
} else {
  使用 Best Effort;  // 兼容性优先
}
```

确保桥接器能与所有发布者通信。

### 资源获取安全

```cpp
// 双重检查
if (uri.find("..") != std::string::npos ||  // 防止目录遍历
    !isWhitelisted(uri, _assetUriAllowlistPatterns)) {  // 白名单检查
  throw std::runtime_error("URI not allowed");
}
```

防止通过 URI 访问敏感文件。

---

## ⚠️ 常见问题

### 问题 1：TLS 证书加载失败

**解决方法：**

```bash
# 生成自签名证书
openssl req -x509 -newkey rsa:2048 \
  -keyout key.pem -out cert.pem \
  -days 365 -nodes
```

### 问题 2：参数不生效

**解决方法：**

```bash
# 使用 ros2 param 设置
ros2 param set /my_bridge use_sim_time true
```

---

## ✅ 验收检查清单

- [ ] 参数读写功能正常
- [ ] 参数订阅功能正常
- [ ] TLS 加密连接正常
- [ ] 仿真时间支持正常
- [ ] 连接图发布正常
- [ ] 客户端数量发布正常
- [ ] 资源获取功能正常
- [ ] 所有功能在 Foxglove 中可用

---

## 🎉 教程完成

恭喜你完成了整个 FoxgloveBridge 重写教程！

### 你已经学会了

1. ✅ ROS 2 节点开发基础
2. ✅ WebSocket 服务器集成
3. ✅ Topic 订阅/发布
4. ✅ 动态 Topic 发现
5. ✅ Service 调用支持
6. ✅ 参数管理
7. ✅ TLS 加密
8. ✅ 仿真时间支持
9. ✅ 连接图发布

### 下一步建议

- 优化性能（减少锁竞争、批量处理）
- 添加单元测试
- 实现更多 Foxglove 功能（如日志、诊断）
- 贡献到开源项目

---

## 📖 参考资源

- [Foxglove SDK 文档](https://docs.foxglove.dev/)
- [ROS 2 文档](https://docs.ros.org/)
- [原 foxglove_bridge 源码](https://github.com/foxglove/ros-foxglove-bridge)
