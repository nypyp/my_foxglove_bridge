# 阶段 2：WebSocket 服务器

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [01_server_foundation.md](./01_server_foundation.md)
> and [02_ros_to_websocket.md](./02_ros_to_websocket.md).

## 📋 本阶段目标

实现一个能运行的 WebSocket 服务器，包含：

- 集成 Foxglove SDK
- 创建 WebSocketServer
- 实现基础 MyBridge 类

**验收标准：** 运行节点后，Foxglove Studio 能连接到 WebSocket 端口

---

## 📦 步骤 1：添加 Foxglove SDK 依赖

### 1.1 修改 CMakeLists.txt

在 `CMakeLists.txt` 中添加 Foxglove SDK：

```cmake
# 在 find_package 部分添加
find_package(foxglove REQUIRED)

# 在 ament_target_dependencies 中添加 foxglove
ament_target_dependencies(my_bridge_component
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
  foxglove
)

# 链接 foxglove 库
target_link_libraries(my_bridge_component
  foxglove::foxglove
)

# 在导出依赖中添加
ament_export_dependencies(
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
  foxglove
)
```

### 1.2 获取 Foxglove SDK

如果你还没有安装 Foxglove SDK，需要在 CMakeLists.txt 开头添加 FetchContent：

```cmake
cmake_minimum_required(VERSION 3.14)
project(my_foxglove_bridge LANGUAGES CXX)

# 使用 FetchContent 下载 Foxglove SDK
include(FetchContent)
FetchContent_Declare(
  foxglove_sdk
  GIT_REPOSITORY https://github.com/foxglove/foxglove-sdk.git
  GIT_TAG main
)
FetchContent_MakeAvailable(foxglove_sdk)
```

---

## 📝 步骤 2：实现头文件

### 2.1 修改 my_bridge.hpp

**文件位置：** `include/my_foxglove_bridge/my_bridge.hpp`

```cpp
#pragma once

#include <atomic>
#include <chrono>
#include <memory>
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

class MyBridge : public rclcpp::Node {
public:
  MyBridge(const rclcpp::NodeOptions& options = rclcpp::NodeOptions());
  ~MyBridge();

private:
  // === WebSocket 服务器 ===
  foxglove::Context _context;
  std::unique_ptr<foxglove::WebSocketServer> _server;
  
  // === 轮询线程 ===
  std::unique_ptr<std::thread> _rosgraphPollThread;
  std::atomic<bool> _shuttingDown{false};
  
  // === 仿真时间 ===
  bool _useSimTime = false;
  rclcpp::Subscription<rosgraph_msgs::msg::Clock>::SharedPtr _clockSubscription;
};

}  // namespace my_foxglove_bridge
```

---

## 💻 步骤 3：实现核心类

### 3.1 修改 my_bridge.cpp

**文件位置：** `src/my_bridge.cpp`

```cpp
#include "my_foxglove_bridge/my_bridge.hpp"

namespace my_foxglove_bridge {

using namespace std::chrono_literals;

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
  serverOptions.host = "0.0.0.0";  // 监听所有接口
  serverOptions.port = 8765;        // 默认端口
  serverOptions.context = _context;
  serverOptions.supported_encodings = {"cdr", "json"};
  
  // 设置基础能力
  serverOptions.capabilities = foxglove::WebSocketServerCapabilities::None;
  
  // 如果使用仿真时间，添加 Time 能力
  if (_useSimTime) {
    serverOptions.capabilities = 
      serverOptions.capabilities | foxglove::WebSocketServerCapabilities::Time;
  }
  
  // === 创建服务器 ===
  auto maybeServer = foxglove::WebSocketServer::create(std::move(serverOptions));
  if (!maybeServer.has_value()) {
    throw std::runtime_error(std::string("Failed to create WebSocket server: ") + 
                             foxglove::strerror(maybeServer.error()));
  }
  _server = std::make_unique<foxglove::WebSocketServer>(std::move(maybeServer.value()));
  
  RCLCPP_INFO(this->get_logger(), "Server listening on port %d", _server->port());
  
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

}  // namespace my_foxglove_bridge
```

---

## 🚀 步骤 4：创建节点入口

### 4.1 修改 my_bridge_node.cpp

**文件位置：** `src/my_bridge_node.cpp`

```cpp
#include <rclcpp/rclcpp.hpp>
#include "my_foxglove_bridge/my_bridge.hpp"

int main(int argc, char* argv[]) {
  rclcpp::init(argc, argv);
  
  // 创建节点选项
  rclcpp::NodeOptions options;
  
  // 可选：设置使用仿真时间
  // options.append_parameter_override("use_sim_time", true);
  
  // 创建并运行节点
  auto node = std::make_shared<my_foxglove_bridge::MyBridge>(options);
  
  RCLCPP_INFO(rclcpp::get_logger("my_bridge"), 
              "My Bridge Node running on ws://0.0.0.0:8765");
  
  rclcpp::spin(node);
  
  rclcpp::shutdown();
  return 0;
}
```

---

## ⚙️ 步骤 5：注册组件（可选）

如果你希望使用 `ros2 run` 运行组件，需要在 CMakeLists.txt 中注册：

```cmake
# 在创建库之后添加
rclcpp_components_register_nodes(my_bridge_component "my_foxglove_bridge::MyBridge")
```

---

## 🏗️ 步骤 6：编译测试

### 6.1 编译

```bash
cd ~/ros2_ws
colcon build --packages-select my_foxglove_bridge
```

### 6.2 预期输出

```
Starting >>> my_foxglove_bridge
[... 编译过程 ...]
Finished <<< my_foxglove_bridge [15.23s]
```

### 6.3 运行节点

```bash
source install/setup.bash
ros2 run my_foxglove_bridge my_bridge_node
```

### 6.4 预期输出

```
[INFO] [my_bridge]: MyBridge starting...
[INFO] [my_bridge]: Server listening on port 8765
[INFO] [my_bridge]: MyBridge initialized
[INFO] [my_bridge]: My Bridge Node running on ws://0.0.0.0:8765
```

---

## 🧪 步骤 7：连接测试

### 7.1 使用 Foxglove Studio 连接

1. 打开 Foxglove Studio
2. 点击 "Connect" → "WebSocket"
3. 输入地址：`ws://localhost:8765`
4. 点击 "Connect"

### 7.2 预期结果

- Foxglove Studio 显示连接成功
- 终端输出连接日志

### 7.3 使用命令行测试

```bash
# 安装 wscat
npm install -g wscat

# 连接测试
wscat -c ws://localhost:8765
```

---

## 📂 当前文件结构

```
my_foxglove_bridge/
├── CMakeLists.txt          ← 已更新（添加 foxglove）
├── package.xml             ← 已更新
├── include/
│   └── my_foxglove_bridge/
│       └── my_bridge.hpp   ← 已实现
├── launch/
└── src/
    ├── my_bridge.cpp       ← 已实现
    └── my_bridge_node.cpp  ← 已实现
```

---

## ⚠️ 常见问题

### 问题 1：找不到 foxglove 包

**错误信息：**

```
CMake Error at CMakeLists.txt:XX (find_package):
  By not providing "Findfoxglove.cmake"...
```

**解决方法：**

方案 A - 使用 FetchContent（推荐）：

```cmake
include(FetchContent)
FetchContent_Declare(
  foxglove_sdk
  GIT_REPOSITORY https://github.com/foxglove/foxglove-sdk.git
  GIT_TAG main
)
FetchContent_MakeAvailable(foxglove_sdk)
```

方案 B - 先编译 foxglove-sdk：

```bash
cd ~/foxglove-sdk/ros
colcon build
source ~/foxglove-sdk/ros/install/setup.bash
```

### 问题 2：端口被占用

**错误信息：**

```
Failed to create WebSocket server: Address already in use
```

**解决方法：**

```bash
# 查看占用端口的进程
lsof -i :8765

# 杀死进程
kill -9 <PID>

# 或者修改端口
serverOptions.port = 8766;
```

### 问题 3：连接被拒绝

**可能原因：** 防火墙阻止

**解决方法：**

```bash
# 临时关闭防火墙测试
sudo ufw disable

# 或者允许端口
sudo ufw allow 8765
```

---

## 🔍 代码解析

### Context 是什么？

```cpp
_context = foxglove::Context::create();
```

Context 是 Foxglove SDK 的全局上下文对象，管理内部资源和状态。每个应用应该只创建一个 Context。

### WebSocketServerOptions 配置

```cpp
serverOptions.host = "0.0.0.0";   // 监听所有网络接口
serverOptions.port = 8765;         // WebSocket 端口
serverOptions.supported_encodings = {"cdr", "json"};  // 支持的消息编码
```

### 仿真时间广播

```cpp
_server->broadcastTime(static_cast<uint64_t>(timestamp));
```

当使用仿真时间时，需要将 `/clock` 的时间戳广播给所有客户端。

---

## ✅ 验收检查清单

- [ ] CMakeLists.txt 添加了 foxglove 依赖
- [ ] 头文件定义了必要的成员变量
- [ ] 构造函数创建了 WebSocket 服务器
- [ ] 析构函数正确清理资源
- [ ] 编译无错误
- [ ] 节点运行后显示监听端口
- [ ] Foxglove Studio 能成功连接
- [ ] 按 Ctrl+C 能正常关闭

---

## 📖 下一步

完成 WebSocket 服务器后，继续阅读：[03_topic_subscription.md](./03_topic_subscription.md) - Topic 订阅功能
