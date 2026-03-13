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
find_package(rosx_introspection REQUIRED)

set(FOXGLOVE_SDK_VERSION "0.19.0")
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
  set(FOXGLOVE_SDK_PLATFORM "aarch64-unknown-linux-gnu")
  set(FOXGLOVE_SDK_SHA "7b1a7911f4cdf491ea6d38486af6f730ab3c90d4e54071a85bb887994424e51b")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
  set(FOXGLOVE_SDK_PLATFORM "x86_64-unknown-linux-gnu")
  set(FOXGLOVE_SDK_SHA "f3d2f6a8ba97fedeae13b978f5e8a51dec4803eddfd23b198a292bf9ab6675ff")
else()
  message(FATAL_ERROR "Unsupported platform/architecture combination: ${CMAKE_SYSTEM_PROCESSOR}-${CMAKE_SYSTEM_NAME}")
endif()
set(FOXGLOVE_SDK_URL "https://github.com/foxglove/foxglove-sdk/releases/download/sdk%2Fv${FOXGLOVE_SDK_VERSION}/foxglove-v${FOXGLOVE_SDK_VERSION}-cpp-${FOXGLOVE_SDK_PLATFORM}.zip")

include(FetchContent)
FetchContent_Declare(
  foxglove_sdk
  URL ${FOXGLOVE_SDK_URL}
  URL_HASH SHA256=${FOXGLOVE_SDK_SHA}
)
FetchContent_MakeAvailable(foxglove_sdk)
add_library(foxglove_cpp_static STATIC)
target_include_directories(foxglove_cpp_static SYSTEM
  PUBLIC
    $<BUILD_INTERFACE:${foxglove_sdk_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
file(GLOB_RECURSE FOXGLOVE_SDK_SOURCES CONFIGURE_DEPENDS "${foxglove_sdk_SOURCE_DIR}/src/*.cpp")
target_sources(foxglove_cpp_static PRIVATE ${FOXGLOVE_SDK_SOURCES})
set_target_properties(foxglove_cpp_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(foxglove_cpp_static PRIVATE ${foxglove_sdk_SOURCE_DIR}/lib/libfoxglove.a)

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
  $<BUILD_INTERFACE:${foxglove_sdk_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

# 链接依赖
ament_target_dependencies(my_bridge_component
  rclcpp
  rclcpp_components
  std_msgs
  rosgraph_msgs
  rosx_introspection
)

# ============================================================================
# 注册组件
# ============================================================================
# 这里先注册一个空组件，后续会实现真正的 MyBridge 类
rclcpp_components_register_nodes(my_bridge_component "my_foxglove_bridge::MyBridge")

# ============================================================================
# 创建节点可执行文件（可选，用于独立运行）
# ============================================================================
add_executable(my_bridge_node
  src/my_bridge_node.cpp
)

target_link_libraries(my_bridge_node
  my_bridge_component
)

target_link_libraries(my_bridge_component
  foxglove_cpp_static 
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
  rosx_introspection
)

# ============================================================================
# 打包
# ============================================================================
ament_package()
