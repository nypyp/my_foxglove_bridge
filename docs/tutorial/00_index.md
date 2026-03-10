# FoxgloveBridge 重写教程 - 总览

## 📖 教程介绍

本教程将带你从零开始，逐步实现一个完整的 ROS 2 Foxglove Bridge。通过 7 个渐进式阶段，你将深入理解 WebSocket 桥接的核心原理，并亲手构建一个可用的桥接器。

---

## 🎯 学习目标

完成本教程后，你将能够：

1. 理解 Foxglove Bridge 的整体架构
2. 掌握 ROS 2 节点开发基础
3. 理解 WebSocket 服务器与 ROS 2 的集成方式
4. 实现 Topic 订阅/发布功能
5. 实现动态 Topic 发现
6. 实现 Service 调用支持
7. 实现参数管理功能

---

## 📋 前置要求

### 知识要求

- ✅ 熟悉 C++17（智能指针、Lambda 表达式、STL 容器）
- ✅ 了解 ROS 2 基础概念（节点、Topic、Service、参数）
- ✅ 基本的 Linux 命令行操作

### 环境要求

| 组件 | 版本要求 |
|------|----------|
| ROS 2 | Humble / Foxy / Galactic |
| C++ 编译器 | 支持 C++17 (GCC 7+) |
| CMake | 3.14+ |
| Foxglove SDK | 通过 CMake 自动获取 |

### 环境准备

```bash
# 设置 ROS 2 环境（根据你的 shell 选择）
source /opt/ros/humble/setup.bash    # bash
source /opt/ros/humble/setup.zsh     # zsh

# 验证环境
echo $ROS_DISTRO   # 应输出：humble (或其他版本)
```

---

## 🗺️ 学习路线

```
第 1 阶段 (1 天)   第 2 阶段 (1 天)   第 3 阶段 (2 天)   第 4 阶段 (2 天)
    ↓                ↓                ↓                ↓
项目搭建 ──────→ WebSocket 服务器 ──→ Topic 订阅 ──────→ Topic 发布
                                                     ↓
第 7 阶段 (2 天)   第 6 阶段 (2 天)   第 5 阶段 (2 天)
    ↑                ↑                ↑
参数与高级 ←────── Service 支持 ←───── 动态发现
```

---

## 📚 教程目录

| 文档 | 主题 | 主要内容 |
|------|------|----------|
| [01_project_setup.md](./01_project_setup.md) | 项目搭建 | 创建 ROS 2 包、CMake 配置 |
| [02_websocket_server.md](./02_websocket_server.md) | WebSocket 服务器 | SDK 集成、服务器创建 |
| [03_topic_subscription.md](./03_topic_subscription.md) | Topic 订阅 | Channel 管理、消息转发 |
| [04_topic_publishing.md](./04_topic_publishing.md) | Topic 发布 | 客户端发布、消息转换 |
| [05_dynamic_discovery.md](./05_dynamic_discovery.md) | 动态发现 | ROS 图轮询、自动发现 |
| [06_service_support.md](./06_service_support.md) | Service 支持 | 服务调用、异步处理 |
| [07_parameters_advanced.md](./07_parameters_advanced.md) | 参数与高级 | 参数管理、TLS、仿真时间 |

---

## 🔧 核心概念预览

### 什么是 Foxglove Bridge？

Foxglove Bridge 是一个**双向通信桥接器**：

```
┌─────────────────┐     WebSocket      ┌─────────────────┐
│  Foxglove Studio │ ←────────────────→ │   ROS 2 Network │
│  (可视化客户端)  │    8765 端口        │  (机器人系统)    │
└─────────────────┘                     └─────────────────┘
         ↑                                      ↑
         │                                      │
    订阅/发布                             订阅/发布
    Service 调用                          Service 服务
    参数读写                              参数服务器
```

### 核心组件

| 组件 | 作用 |
|------|------|
| **WebSocketServer** | 监听端口，处理客户端连接 |
| **RawChannel** | 表示一个 Topic 的数据通道 |
| **GenericSubscription** | 通用订阅者，可订阅任意类型 Topic |
| **GenericPublisher** | 通用发布器，可发布到任意类型 Topic |

---

## 🏃 快速开始

```bash
# 1. 进入你的 ROS 2 workspace
cd ~/ros2_ws/src

# 2. 跟随教程逐步实现
# 从第一篇文档开始
```

---

## 📞 遇到问题？

如果在实现过程中遇到问题：

1. 检查 ROS 2 环境是否正确设置
2. 确认 CMake 版本要求
3. 查看编译错误信息
4. 参考原 foxglove_bridge 源码

---

## 📖 下一步

继续阅读：[01_project_setup.md](./01_project_setup.md) - 项目搭建
