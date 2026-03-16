cmake_minimum_required(VERSION 3.16)
project(my_foxglove_bridge LANGUAGES CXX VERSION 0.1.0)

if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(FetchContent)

option(USE_LOCAL_SDK "Use a prebuilt Foxglove SDK from the local source tree" OFF)
option(ENABLE_COVERAGE "Enable coverage instrumentation and report generation" OFF)

if(ENABLE_COVERAGE)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-O0 -g --coverage)
    add_link_options(--coverage)
  else()
    message(WARNING "Coverage instrumentation is only supported with GCC or Clang")
  endif()
endif()

function(enable_strict_compiler_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endfunction()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(rosgraph_msgs REQUIRED)
find_package(rosx_introspection REQUIRED)
find_package(std_msgs REQUIRED)
find_package(yaml-cpp REQUIRED)

if(USE_LOCAL_SDK)
  set(FOXGLOVE_SDK_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../../..)
  add_library(foxglove_cpp_static STATIC IMPORTED)
  set_target_properties(foxglove_cpp_static PROPERTIES
    IMPORTED_LOCATION ${FOXGLOVE_SDK_ROOT}/cpp/build/libfoxglove_cpp_static.a
  )
  target_include_directories(foxglove_cpp_static INTERFACE
    ${FOXGLOVE_SDK_ROOT}/cpp/foxglove/include
  )
else()
  set(FOXGLOVE_SDK_VERSION "0.19.0")
  if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set(FOXGLOVE_SDK_PLATFORM "aarch64-unknown-linux-gnu")
    set(FOXGLOVE_SDK_SHA
      "7b1a7911f4cdf491ea6d38486af6f730ab3c90d4e54071a85bb887994424e51b")
  elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    set(FOXGLOVE_SDK_PLATFORM "x86_64-unknown-linux-gnu")
    set(FOXGLOVE_SDK_SHA
      "f3d2f6a8ba97fedeae13b978f5e8a51dec4803eddfd23b198a292bf9ab6675ff")
  else()
    message(FATAL_ERROR
      "Unsupported platform/architecture combination: ${CMAKE_SYSTEM_PROCESSOR}-${CMAKE_SYSTEM_NAME}")
  endif()

  set(FOXGLOVE_SDK_URL
    "https://github.com/foxglove/foxglove-sdk/releases/download/sdk%2Fv${FOXGLOVE_SDK_VERSION}/foxglove-v${FOXGLOVE_SDK_VERSION}-cpp-${FOXGLOVE_SDK_PLATFORM}.zip")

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
      $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  )
  file(GLOB_RECURSE FOXGLOVE_SDK_SOURCES CONFIGURE_DEPENDS
    "${foxglove_sdk_SOURCE_DIR}/src/*.cpp")
  target_sources(foxglove_cpp_static PRIVATE ${FOXGLOVE_SDK_SOURCES})
  set_target_properties(foxglove_cpp_static PROPERTIES POSITION_INDEPENDENT_CODE ON)
  target_link_libraries(foxglove_cpp_static PRIVATE ${foxglove_sdk_SOURCE_DIR}/lib/libfoxglove.a)
endif()

add_library(${PROJECT_NAME}_core SHARED
  src/bridge_config.cpp
  src/bridge_server.cpp
  src/protocol_adapter.cpp
  src/ros_message_codec.cpp
  src/ros_type_support_cache.cpp
  src/client/ws_client.cpp
)
target_include_directories(${PROJECT_NAME}_core
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
ament_target_dependencies(${PROJECT_NAME}_core
  rclcpp
  rclcpp_components
  rosgraph_msgs
  rosx_introspection
  std_msgs
)
target_link_libraries(${PROJECT_NAME}_core
  yaml-cpp
  foxglove_cpp_static
)
enable_strict_compiler_warnings(${PROJECT_NAME}_core)

target_compile_definitions(${PROJECT_NAME}_core PRIVATE MY_FOXGLOVE_BRIDGE_BUILDING_LIBRARY)

add_executable(bridge_server src/bridge_server_main.cpp)
target_link_libraries(bridge_server ${PROJECT_NAME}_core)
enable_strict_compiler_warnings(bridge_server)

add_executable(ws_client src/client/ws_client_main.cpp)
target_link_libraries(ws_client ${PROJECT_NAME}_core)
enable_strict_compiler_warnings(ws_client)

file(GLOB_RECURSE PROJECT_CLANG_FORMAT_FILES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp
)
file(GLOB_RECURSE PROJECT_CLANG_TIDY_FILES CONFIGURE_DEPENDS
  ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp
)

find_program(CLANG_FORMAT_EXECUTABLE clang-format)
if(CLANG_FORMAT_EXECUTABLE)
  add_custom_target(clang-format-check
    COMMAND ${CLANG_FORMAT_EXECUTABLE} --dry-run --Werror --style=file ${PROJECT_CLANG_FORMAT_FILES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Check project formatting with clang-format"
    VERBATIM
  )
  add_custom_target(clang-format-fix
    COMMAND ${CLANG_FORMAT_EXECUTABLE} -i --style=file ${PROJECT_CLANG_FORMAT_FILES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Apply clang-format fixes to project sources"
    VERBATIM
  )
endif()

find_program(CLANG_TIDY_EXECUTABLE clang-tidy)
if(CLANG_TIDY_EXECUTABLE)
  add_custom_target(clang-tidy-check
    COMMAND ${CLANG_TIDY_EXECUTABLE}
      -p ${CMAKE_CURRENT_BINARY_DIR}
      --config-file=${CMAKE_CURRENT_SOURCE_DIR}/../../.clang-tidy
      ${PROJECT_CLANG_TIDY_FILES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Check project sources with clang-tidy"
    VERBATIM
    USES_TERMINAL
  )
  add_custom_target(clang-tidy-fix
    COMMAND ${CLANG_TIDY_EXECUTABLE}
      -p ${CMAKE_CURRENT_BINARY_DIR}
      --config-file=${CMAKE_CURRENT_SOURCE_DIR}/../../.clang-tidy
      --fix
      --format-style=file
      ${PROJECT_CLANG_TIDY_FILES}
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Apply clang-tidy fixes to project sources"
    VERBATIM
    USES_TERMINAL
  )
endif()

install(TARGETS
  ${PROJECT_NAME}_core
  bridge_server
  ws_client
  EXPORT ${PROJECT_NAME}_targets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION lib/${PROJECT_NAME}
)

install(DIRECTORY include/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY config launch
  DESTINATION share/${PROJECT_NAME}
  PATTERN "__pycache__" EXCLUDE
  PATTERN "*.pyc" EXCLUDE
)
install(FILES README.md
  DESTINATION share/${PROJECT_NAME}
)

ament_export_dependencies(
  rclcpp
  rclcpp_components
  rosgraph_msgs
  rosx_introspection
  std_msgs
  yaml-cpp
)
ament_export_include_directories(include)
ament_export_libraries(${PROJECT_NAME}_core)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  find_package(ament_cmake_cpplint REQUIRED)
  find_package(ament_cmake_cppcheck REQUIRED)
  find_package(OpenSSL REQUIRED)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)

  set(_lint_paths
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/launch
  )

  ament_cpplint(
    ${_lint_paths}
    MAX_LINE_LENGTH 100
    FILTERS
      -legal/copyright
      -build/include_order
  )
  ament_cppcheck(
    LANGUAGE c++
    EXCLUDE ${CMAKE_CURRENT_SOURCE_DIR}/launch
    INCLUDE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
  )

  ament_add_gtest(test_bridge_config test/unit/test_bridge_config.cpp)
  target_link_libraries(test_bridge_config ${PROJECT_NAME}_core)

  ament_add_gtest(test_ros_type_support_cache test/unit/test_ros_type_support_cache.cpp)
  target_link_libraries(test_ros_type_support_cache ${PROJECT_NAME}_core)

  ament_add_gtest(test_protocol_adapter test/unit/test_protocol_adapter.cpp)
  target_link_libraries(test_protocol_adapter ${PROJECT_NAME}_core)

  ament_add_gtest(test_ros_message_codec test/unit/test_ros_message_codec.cpp)
  target_link_libraries(test_ros_message_codec ${PROJECT_NAME}_core)

  ament_add_gtest(test_server_handshake test/contract/test_server_handshake.cpp)
  target_link_libraries(test_server_handshake ${PROJECT_NAME}_core)

  ament_add_gtest(test_bridge_server_ros_to_ws test/unit/test_bridge_server_ros_to_ws.cpp)
  target_link_libraries(test_bridge_server_ros_to_ws ${PROJECT_NAME}_core)

  ament_add_gtest(test_server_subscription test/contract/test_server_subscription.cpp)
  target_link_libraries(test_server_subscription ${PROJECT_NAME}_core)
  target_link_libraries(test_server_subscription OpenSSL::SSL OpenSSL::Crypto)

  ament_add_gtest(test_client_publish test/contract/test_client_publish.cpp)
  target_link_libraries(test_client_publish ${PROJECT_NAME}_core)

  ament_add_gtest(test_bridge_server_ws_to_ros test/unit/test_bridge_server_ws_to_ros.cpp)
  target_link_libraries(test_bridge_server_ws_to_ros ${PROJECT_NAME}_core)

  ament_add_gtest(test_ws_client test/unit/test_ws_client.cpp)
  target_link_libraries(test_ws_client ${PROJECT_NAME}_core)

  ament_add_gtest(test_ws_client_protocol test/contract/test_ws_client_protocol.cpp)
  target_link_libraries(test_ws_client_protocol ${PROJECT_NAME}_core)

  add_executable(bridge_benchmark src/benchmark_main.cpp)
  target_link_libraries(bridge_benchmark ${PROJECT_NAME}_core)
  enable_strict_compiler_warnings(bridge_benchmark)

  add_test(
    NAME test_bridge_startup
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/integration/test_bridge_startup.py
      $<TARGET_FILE:bridge_server>)

  add_test(
    NAME test_ros_to_websocket
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/integration/test_ros_to_websocket.py
      $<TARGET_FILE:bridge_server>)

  add_test(
    NAME test_performance_matrix
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/integration/test_performance_matrix.py
      $<TARGET_FILE:bridge_benchmark>
      ${CMAKE_CURRENT_BINARY_DIR}/benchmark-results.json)

  add_test(
    NAME test_websocket_to_ros
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/integration/test_websocket_to_ros.py
      $<TARGET_FILE:bridge_server>
      $<TARGET_FILE:ws_client>)

  add_test(
    NAME test_reference_client
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test/integration/test_reference_client.py
      $<TARGET_FILE:ws_client>)

  if(ENABLE_COVERAGE)
    find_program(GCOVR_EXECUTABLE gcovr)
    if(GCOVR_EXECUTABLE)
      set(COVERAGE_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/coverage)
      add_custom_target(coverage-report
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${COVERAGE_OUTPUT_DIR}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${COVERAGE_OUTPUT_DIR}
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
        COMMAND ${GCOVR_EXECUTABLE}
          --root ${CMAKE_CURRENT_SOURCE_DIR}
          --filter ${CMAKE_CURRENT_SOURCE_DIR}/src
          --filter ${CMAKE_CURRENT_SOURCE_DIR}/include
          --exclude ${CMAKE_CURRENT_SOURCE_DIR}/test
          --exclude ${CMAKE_CURRENT_BINARY_DIR}/_deps
          --xml-pretty --xml ${COVERAGE_OUTPUT_DIR}/coverage.xml
          --html-details ${COVERAGE_OUTPUT_DIR}/index.html
          --print-summary
          --fail-under-line 80
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
        USES_TERMINAL
        COMMENT "Run tests and generate coverage report with an 80% line coverage gate")
    else()
      message(WARNING "ENABLE_COVERAGE is ON but gcovr was not found; coverage-report target will be unavailable")
    endif()
  endif()
endif()

ament_package()
