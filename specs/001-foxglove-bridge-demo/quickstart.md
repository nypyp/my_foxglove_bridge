# Quickstart: Foxglove Bridge Demo Project

**Date**: 2026-03-15  
**Feature**: `001-foxglove-bridge-demo`

## Prerequisites

- Ubuntu 22.04+
- ROS 2 Humble or later
- `colcon`, `rosdep`, and a C++17 toolchain
- Network access during the first configure/build if the Foxglove SDK must be fetched via CMake

If your shell injects preload libraries such as `proxychains`, clear `LD_PRELOAD` before
starting ROS test processes or bridge executables. The validated commands below use that
environment cleanup explicitly.

This quickstart documents the current implemented state of the package:

- `bridge_server` is available and validated for ROS -> WebSocket bridging.
- The publish-side WebSocket -> ROS path is implemented and validated for the targeted JSON publish
  story.
- The standalone `ws_client` CLI is available for scripted end-to-end validation.

## 1. Install workspace dependencies

From repository root:

```bash
source /opt/ros/<ros_distro>/setup.bash
rosdep install --from-paths src --ignore-src -r -y
sudo apt install -y libyaml-cpp-dev libwebsocketpp-dev
```

## 2. Build the package

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
colcon build --packages-select my_foxglove_bridge
source install/setup.bash
```

## 3. Prepare a configuration file

Start from the package default:

```bash
cp src/my_foxglove_bridge/config/bridge_config.yaml /tmp/my_bridge.yaml
```

Minimal example:

```yaml
server:
  host: "127.0.0.1"
  port: 8765
  max_clients: 50

bridge:
  ros_to_ws_encoding: "cdr"
  topic_discovery_interval_ms: 1000

limits:
  per_client_queue_depth: 256

logging:
  level: "info"
```

## 4. Run the bridge server

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ros2 run my_foxglove_bridge bridge_server --config /tmp/my_bridge.yaml
```

Expected behavior:

- Server starts without crashing
- The websocket port opens and accepts Foxglove protocol clients
- Invalid config values cause a logged startup error and non-zero exit

## 5. Smoke-test ROS -> WebSocket flow

The current repository already contains the supported automated US1 checks. The following
command sequence was re-validated from the workspace root:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ctest --test-dir build/my_foxglove_bridge \
  -R 'test_server_subscription|test_binary_frame_semantics|test_ros_to_websocket' \
  --output-on-failure
```

What these checks cover:

- `test_server_subscription` validates protocol advertisement and subscribe or unsubscribe flows.
- `test_binary_frame_semantics` locks the Foxglove binary frame header shape so no custom
  envelope variants slip in.
- `test_ros_to_websocket` starts `bridge_server`, publishes a ROS topic, and verifies a
  websocket client receives the outbound CDR payload.

For an interactive manual check, you can also:

- start `bridge_server`
- publish a ROS topic such as `/chatter`
- connect from Foxglove Desktop or another Foxglove-protocol client to `ws://127.0.0.1:8765`
- subscribe to the advertised channel and confirm payload reception

Example ROS publisher that does not wait for local subscribers:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ros2 topic pub /chatter std_msgs/msg/String '{data: "hello from ros"}' -r 1 --times 4 -w 0
```

Success condition:

- A subscribed Foxglove-protocol client receives `/chatter` payloads in the configured outbound encoding.

## 6. Smoke-test WebSocket -> ROS flow

Run the automated checks:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ctest --test-dir build/my_foxglove_bridge \
  -R 'test_bridge_server_ws_to_ros|test_client_publish|test_websocket_to_ros' \
  --output-on-failure
```

To exercise the flow with the reference client, use two shells.

Shell A:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ros2 run my_foxglove_bridge ws_client --server ws://127.0.0.1:8765
```

In Shell A, validate receive-side behavior first:

```text
wait_channel /quickstart_out 5000
subscribe /quickstart_out
```

Shell B can then publish a short burst:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ros2 topic pub /quickstart_out std_msgs/msg/String '{data: "hello quickstart receive"}' -r 2 --times 4 -w 0
```

Expected Shell A output includes:

```text
Subscribed to /quickstart_out using subscription 1
Received message on /quickstart_out ...
```

To validate client publish in the same running `ws_client` session, advertise the writable
channel before starting the ROS subscriber.

Shell A:

```text
advertise 81 /reference_client_in std_msgs/msg/String json
```

Shell B:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ros2 topic echo /reference_client_in std_msgs/msg/String --once
```

Then return to Shell A and send:

```text
publish 81 {"data":"hello from reference client"}
exit
```

Expected results:

- Shell A prints `Published payload on client channel 81`
- Shell B prints `data: hello from reference client`

## 7. Run the targeted validation suite

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ctest --test-dir build/my_foxglove_bridge \
  -R 'test_server_subscription|test_binary_frame_semantics|test_bridge_server_ws_to_ros|test_client_publish|test_websocket_to_ros' \
  --output-on-failure
```

## 8. Run the CI Quality Gates Locally

The repository now includes `.github/workflows/bridge_quality_gates.yml` to protect style,
static analysis, coverage, and performance thresholds in CI. The closest local replication is:

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
colcon build --packages-select my_foxglove_bridge --cmake-args -DENABLE_COVERAGE=ON -DCMAKE_BUILD_TYPE=Debug
ctest --test-dir build/my_foxglove_bridge --output-on-failure
cmake --build build/my_foxglove_bridge --target coverage-report
```

Expected quality gates:

- `clang-format` must pass with the repository `.clang-format` rules.
- `clang-tidy` must pass with the repository `.clang-tidy` checks.
- `cpplint` and `cppcheck` must both pass with no blocking findings.
- The coverage report target fails if total line coverage drops below `80%`.

Coverage report outputs are written to:

- `build/my_foxglove_bridge/coverage/coverage.xml`
- `build/my_foxglove_bridge/coverage/index.html`

## 9. Performance Regression Thresholds

The CI workflow also reserves a benchmark regression gate for `test_performance_matrix` once the
benchmark suite lands. That gate tracks the following thresholds:

- `p95_latency_ms` must remain at or below `10.0` ms.
- `throughput_msgs_per_sec` must remain at or above `1000.0` messages per second per channel.
- `concurrent_clients` must remain at or above `50`.
- Relative regressions against the stored baseline must stay within `10%` for latency and throughput.

Until `test_performance_matrix` and `benchmark-results.json` are implemented, the workflow keeps
the regression-check framework active but skips enforcement gracefully.

## 10. Validation checklist

A validated quickstart run is successful when all of the following hold:

- Package builds with no manual dependency patching
- `bridge_server` starts from a YAML config file
- ROS->WebSocket flow succeeds
- WebSocket->ROS flow succeeds
- `ws_client` can connect, subscribe, and publish successfully
- Any local preload wrappers are cleared before ROS test or bridge processes start
