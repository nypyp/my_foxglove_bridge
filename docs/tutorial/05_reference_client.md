# 05. Reference Client

## Goal

Describe the websocketpp-based reference CLI for subscriptions and publish commands.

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
