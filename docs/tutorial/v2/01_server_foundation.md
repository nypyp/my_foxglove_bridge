# 01. Server Foundation

## Goal

Understand the bridge package layout, configuration loading flow, startup entry points, and
the minimum commands needed to build and run the server.

## Prerequisites

- Ubuntu 22.04 with ROS 2 Humble (or newer compatible distro)
- Workspace dependencies installed (`rosdep install --from-paths src --ignore-src -r -y`)
- Successful package build at least once

## Estimated time

20-30 minutes

## Step-by-step

### 1) Review key files

Focus on the server startup path:

- `src/my_foxglove_bridge/src/bridge_server_main.cpp`
- `src/my_foxglove_bridge/src/bridge_config.cpp`
- `src/my_foxglove_bridge/config/bridge_config.yaml`
- `src/my_foxglove_bridge/launch/bridge.launch.py`

What this gives you:

- CLI entry (`bridge_server`) and config argument parsing
- YAML configuration schema and validation behavior
- Launch entry for ROS 2 runtime usage

### 2) Build the package

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
colcon build --packages-select my_foxglove_bridge
source install/setup.bash
```

Expected outcome:

- Build completes without fatal errors
- `bridge_server` executable is available via `ros2 run`

### 3) Start the server with config

```bash
ros2 run my_foxglove_bridge bridge_server --config src/my_foxglove_bridge/config/bridge_config.yaml
```

Expected outcome:

- Server logs startup details and selected capabilities
- WebSocket endpoint binds to configured host/port

### 4) Optional launch-based startup

```bash
ros2 launch my_foxglove_bridge bridge.launch.py config:=src/my_foxglove_bridge/config/bridge_config.yaml
```

Expected outcome:

- Bridge launches with the same configuration path
- Logs indicate successful initialization

## Verification checkpoints

- `bridge_server` starts from YAML config without manual patching
- Invalid config values fail fast with clear errors
- Startup path is understandable from CLI/launch/config files

## Troubleshooting

| Symptom | Likely cause | Detection check | Recovery action |
|---|---|---|---|
| `bridge_server` not found | Build not sourced | `which ros2 && ros2 pkg executables my_foxglove_bridge` | Re-source `install/setup.bash` |
| Startup fails on config | Invalid YAML field/value | Check error line in startup logs | Fix config and restart |
| Port bind error | Port already in use | `ss -lntp | grep 8765` | Stop conflicting process or change port |

## Next step

Continue to [02_ros_to_websocket.md](./02_ros_to_websocket.md).
