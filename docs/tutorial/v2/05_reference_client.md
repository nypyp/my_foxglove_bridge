# 05. Reference Client

## Goal

Describe the websocketpp-based reference CLI for subscriptions and publish commands.

## Prerequisites

- Complete [04_websocket_to_ros.md](./04_websocket_to_ros.md)
- Bridge server started and reachable
- ROS topic tools available (`ros2 topic pub/echo`)

## Estimated time

15-25 minutes

## Commands

Start the client:

```bash
ros2 run my_foxglove_bridge ws_client --server ws://127.0.0.1:8765
```

Core interactive commands:

```text
help
wait_channel /quickstart_out 5000
subscribe /quickstart_out
advertise 81 /reference_client_in std_msgs/msg/String json
publish 81 {"data":"hello from reference client"}
unsubscribe /quickstart_out
exit
```

Scripted mode for automated demos/tests:

```bash
ros2 run my_foxglove_bridge ws_client \
  --server ws://127.0.0.1:8765 \
  --script /tmp/ws_client_commands.txt
```

Expected outcomes:

- subscribe/unsubscribe updates local client session state
- advertise registers a writable client channel with encoding validation
- publish succeeds only for previously advertised channels

## Verification checkpoints

- `help` lists supported commands
- `subscribe`/`unsubscribe` behavior is observable in client output
- `advertise` + `publish` path works end-to-end with ROS echo confirmation
- scripted mode executes command file without manual input

## Troubleshooting

| Symptom | Likely cause | Detection check | Recovery action |
|---|---|---|---|
| Connection refused | Wrong server URI or bridge down | Check bridge logs and URI host/port | Start bridge and use correct URI |
| `publish` fails | No advertisement for channel ID | Review prior command history | Run `advertise` before `publish` |
| Script mode no-op | Invalid script path/format | Check file path and each command line | Fix file and rerun with `--script` |

## Next step

Continue to [06_validation_and_troubleshooting.md](./06_validation_and_troubleshooting.md).
