# 02. ROS to WebSocket

## Goal

Document topic discovery, channel advertisement, and outbound message forwarding.

## Prerequisites

- Complete [01_server_foundation.md](./01_server_foundation.md)
- Bridge server running from a valid config file
- ROS 2 publisher available for a test topic

## Estimated time

25-35 minutes

## Step-by-step

### 1) Start bridge server

```bash
source /opt/ros/<ros_distro>/setup.bash
unset LD_PRELOAD
source install/setup.bash
ros2 run my_foxglove_bridge bridge_server --config /tmp/my_bridge.yaml
```

### 2) Publish a ROS topic payload

```bash
ros2 topic pub /quickstart_out std_msgs/msg/String '{data: "hello quickstart receive"}' -r 2 --times 4 -w 0
```

### 3) Subscribe from reference client

In another shell:

```bash
ros2 run my_foxglove_bridge ws_client --server ws://127.0.0.1:8765
```

Then run:

```text
wait_channel /quickstart_out 5000
subscribe /quickstart_out
```

Expected output includes a received-message line for `/quickstart_out`.

## How the flow works

- Bridge discovers ROS topics and exposes protocol channels.
- Client `subscribe` creates per-client subscription state.
- Incoming ROS serialized messages are forwarded to subscribed WebSocket clients.
- Unsubscribe/disconnect cleanup keeps client states isolated.

## Verification checkpoints

- Topic appears in bridge-discovered channels
- `subscribe` succeeds without server crash
- Client receives outbound frames for published topic
- Duplicate subscribe/unsubscribe calls remain safe

## Troubleshooting

| Symptom | Likely cause | Detection check | Recovery action |
|---|---|---|---|
| No message received | Topic name mismatch | Compare `ros2 topic list` vs `wait_channel` target | Correct topic name and retry |
| Channel never appears | Discovery delay or wrong config | Check bridge logs for topic discovery cadence | Wait one cycle or reduce discovery interval |
| Client disconnects during subscribe | Server unavailable/port mismatch | Confirm `ws://host:port` matches config | Restart with correct endpoint |

## Next step

Continue to [03_message_encoding_and_config.md](./03_message_encoding_and_config.md).
