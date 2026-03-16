# 阶段 1：项目搭建

> **Legacy tutorial notice**: This chapter is retained as legacy reference material.
> Follow the official path at [01_server_foundation.md](./01_server_foundation.md).

## 📋 本阶段目标

创建一个 ROS 2 包的基本结构，包含：

- 目录结构
- CMakeLists.txt
- package.xml

**验收标准：** 包能成功编译

---

## 📁 步骤 1：创建目录结构

### 1.1 选择工作空间

```bash
# 进入你的 ROS 2 workspace 的 src 目录
cd ~/ros2_ws/src

# 如果还没有工作空间，创建一个
# mkdir -p ~/ros2_ws/src && cd ~/ros2_ws/src
```

### 1.2 创建包目录结构

```bash
# 创建包目录
mkdir -p my_foxglove_bridge/{include/my_foxglove_bridge,src,launch}

# 进入包目录
cd my_foxglove_bridge

# 查看结构
tree -L 3
```

**预期输出：**

```
.
├── include
│   └── my_foxglove_bridge
├── launch
└── src
```

---

## 📄 步骤 2：创建 package.xml

### 2.1 创建文件

**文件位置：** `package.xml`

```xml
<?xml version="1.0"?>
<?xml-model href="http://download.ros.org/schema/package_format3.xsd" schematypens="http://www.w3.org/2001/XMLSchema"?>
<package format="3">
  <name>my_foxglove_bridge</name>
  <version>0.1.0</version>
  <description>My implementation of Foxglove Bridge for ROS 2 - Learning Project</description>
  <maintainer email="your.email@example.com">Your Name</maintainer>
  <license>MIT</license>

  <!-- 构建工具 -->
  <buildtool_depend>ament_cmake</buildtool_depend>

  <!-- ROS 2 核心依赖 -->
  <depend>rclcpp</depend>
  <depend>rclcpp_components</depend>
  <depend>std_msgs</depend>
  <depend>rosgraph_msgs</depend>

  <!-- 测试依赖 -->
  <test_depend>ament_lint_auto</test_depend>
  <test_depend>ament_lint_common</test_depend>

  <export>
    <build_type>ament_cmake</build_type>
  </export>
</package>
```

### 2.2 字段说明

| 字段 | 作用 |
|------|------|
| `name` | 包的名称，必须与目录名一致 |
| `buildtool_depend` | 构建工具，我们使用 ament_cmake |
| `depend` | 运行时依赖的包 |
| `rclcpp` | ROS 2 C++ 客户端库 |
| `rclcpp_components` | 用于创建可组合节点 |

---

## 🔧 步骤 3：创建 CMakeLists.txt

### 3.1 创建文件

**文件位置：** `CMakeLists.txt`

```cmake
cmake_minimum_required(VERSION 3.14)
project(my_foxglove_bridge LANGUAGES CXX)

# ============================================================================
# C++ 标准设置
# ============================================================================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================================
# 查找依赖
# ============================================================================
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(std_msgs REQUIRED)
find_package(rosgraph_msgs REQUIRED)

# 注意：foxglove 依赖将在后续阶段添加

# ============================================================================
# 创建组件库
# ============================================================================
# 暂时创建一个空的源文件用于测试
add_library(my_bridge_component SHARED
  src/my_bridge.cpp
)

# 设置头文件包含目录
target_include_directories(my_bridge_component PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

# 链接依赖
ament_target_dependencies(my_bridge_component
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
)

# ============================================================================
# 注册组件
# ============================================================================
# 这里先注册一个空组件，后续会实现真正的 MyBridge 类
# rclcpp_components_register_nodes(my_bridge_component "my_foxglove_bridge::MyBridge")

# ============================================================================
# 创建节点可执行文件（可选，用于独立运行）
# ============================================================================
add_executable(my_bridge_node
  src/my_bridge_node.cpp
)

target_link_libraries(my_bridge_node
  my_bridge_component
)

# ============================================================================
# 安装规则
# ============================================================================
install(TARGETS my_bridge_component
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(TARGETS my_bridge_node
  DESTINATION lib/${PROJECT_NAME}
)

# 安装头文件
install(DIRECTORY include/
  DESTINATION include
)

# 安装 launch 文件
install(DIRECTORY launch/
  DESTINATION share/${PROJECT_NAME}/launch
)

# ============================================================================
# 导出依赖
# ============================================================================
ament_export_dependencies(
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
)

# ============================================================================
# 打包
# ============================================================================
ament_package()
```

---

## 📝 步骤 4：创建空源文件

### 4.1 创建 my_bridge.cpp

**文件位置：** `src/my_bridge.cpp`

```cpp
// 阶段 1: 空文件用于测试编译
// 在阶段 2 中将实现 MyBridge 类

#include <rclcpp/rclcpp.hpp>

namespace my_foxglove_bridge {

// 占位函数，后续会替换为完整的 MyBridge 类
void dummy_function() {
  RCLCPP_INFO(rclcpp::get_logger("my_bridge"), "Stage 1: Compilation test");
}

}  // namespace my_foxglove_bridge
```

### 4.2 创建 my_bridge_node.cpp

**文件位置：** `src/my_bridge_node.cpp`

```cpp
// 阶段 1: 节点入口文件
// 在阶段 2 中将实现真正的节点

#include <rclcpp/rclcpp.hpp>
#include "my_foxglove_bridge/my_bridge.hpp"

int main(int argc, char* argv[]) {
  rclcpp::init(argc, argv);
  
  RCLCPP_INFO(rclcpp::get_logger("my_bridge"), "My Bridge Node Starting...");
  
  // 阶段 1: 仅用于测试编译
  rclcpp::spin(std::make_shared<rclcpp::Node>("my_bridge"));
  
  rclcpp::shutdown();
  return 0;
}
```

### 4.3 创建头文件占位符

**文件位置：** `include/my_foxglove_bridge/my_bridge.hpp`

```cpp
#pragma once

// 阶段 1: 空头文件用于测试编译
// 在阶段 2 中将实现完整的 MyBridge 类
```

---

## 🏗️ 步骤 5：编译测试

### 5.1 返回工作空间根目录

```bash
cd ~/ros2_ws
```

### 5.2 编译包

```bash
# 只编译我们的包
colcon build --packages-select my_foxglove_bridge

# 或者编译所有包
colcon build
```

### 5.3 预期输出

```
Starting >>> my_foxglove_bridge
Finished <<< my_foxglove_bridge [3.45s]

Summary: 1 package finished
```

### 5.4 设置环境并运行

```bash
# 设置环境
source install/setup.bash

# 运行节点测试
ros2 run my_foxglove_bridge my_bridge_node
```

### 5.5 预期输出

```
[INFO] [my_bridge]: My Bridge Node Starting...
```

按 `Ctrl+C` 停止节点。

---

## 📂 本阶段完成后的文件结构

```
my_foxglove_bridge/
├── CMakeLists.txt          ← 你创建的
├── package.xml             ← 你创建的
├── include/
│   └── my_foxglove_bridge/
│       └── my_bridge.hpp   ← 你创建的（空）
├── launch/                  ← 空目录，阶段 7 使用
└── src/
    ├── my_bridge.cpp       ← 你创建的
    └── my_bridge_node.cpp  ← 你创建的
```

---

## ⚠️ 常见问题

### 问题 1：找不到 rclcpp

**错误信息：**

```
CMake Error at CMakeLists.txt:XX (find_package):
  By not providing "Findrclcpp.cmake" in CMAKE_MODULE_PATH...
```

**解决方法：**

```bash
# 确认 ROS 2 环境已设置
source /opt/ros/humble/setup.bash

# 验证
echo $ROS_DISTRO
```

### 问题 2：编译成功但运行失败

**错误信息：**

```
Executable not found
```

**解决方法：**

```bash
# 确保 source 了 install 目录
source ~/ros2_ws/install/setup.bash
```

---

## ✅ 验收检查清单

- [ ] 目录结构创建完成
- [ ] package.xml 内容正确
- [ ] CMakeLists.txt 配置正确
- [ ] 编译无错误
- [ ] 节点能运行并输出日志
- [ ] 按 Ctrl+C 能正常退出

---

## 📖 下一步

完成项目搭建后，继续阅读：[02_websocket_server.md](./02_websocket_server.md) - WebSocket 服务器
