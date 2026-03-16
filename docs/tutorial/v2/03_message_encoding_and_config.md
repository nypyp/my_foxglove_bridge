# 03. Message Encoding and Configuration

## Goal

Describe the YAML configuration contract and the CDR or JSON encoding options.

## Prerequisites

- Complete [02_ros_to_websocket.md](./02_ros_to_websocket.md)
- Understand where `bridge_config.yaml` is loaded
- Bridge executable available in workspace

## Estimated time

20-30 minutes

## Configuration contract

Primary config file:

- `src/my_foxglove_bridge/config/bridge_config.yaml`

Key sections:

- `server`: host, port, max clients
- `bridge`: outbound encoding and discovery cadence
- `limits`: per-client queue depth
- `logging`: level

The bridge treats malformed YAML and invalid explicit values as startup errors.

## Encoding behavior

- ROS -> WebSocket outbound encoding is selected at startup by config (`cdr` or `json`).
- WebSocket -> ROS publish supports cdr/json according to channel advertise metadata.
- Encoding mismatch is handled as explicit error (no silent coercion).

## Step-by-step

### 1) Start from default config

```bash
cp src/my_foxglove_bridge/config/bridge_config.yaml /tmp/my_bridge.yaml
```

### 2) Run with cdr outbound mode

Set in YAML:

```yaml
bridge:
  ros_to_ws_encoding: "cdr"
```

Then start:

```bash
ros2 run my_foxglove_bridge bridge_server --config /tmp/my_bridge.yaml
```

### 3) Switch to json outbound mode

Set in YAML:

```yaml
bridge:
  ros_to_ws_encoding: "json"
```

Restart server and verify downstream client behavior reflects json outbound payloads.

## Verification checkpoints

- Config file loads and server starts successfully
- Invalid encoding value causes non-zero startup failure
- Selected encoding mode is observable in runtime behavior/logs

## Troubleshooting

| Symptom | Likely cause | Detection check | Recovery action |
|---|---|---|---|
| Startup fails immediately | Invalid YAML syntax | Validate YAML indentation/keys | Fix YAML and rerun |
| Encoding not applied | Wrong config path | Print command args and file in use | Pass correct `--config` path |
| Unexpected payload format | Wrong outbound mode | Inspect `bridge.ros_to_ws_encoding` | Set desired mode and restart |

## Next step

Continue to [04_websocket_to_ros.md](./04_websocket_to_ros.md).
