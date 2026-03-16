# 04. WebSocket to ROS

## Goal

Cover client advertisement, payload validation, and generic ROS publication.

## What you can do now

1. Start `bridge_server` with your YAML config.
2. Start `ws_client` and advertise a writable topic:

```text
advertise 81 /reference_client_in std_msgs/msg/String json
```

3. Publish JSON payloads from the client:

```text
publish 81 {"data":"hello from reference client"}
```

4. Verify on ROS side:

```bash
ros2 topic echo /reference_client_in std_msgs/msg/String --once
```

Expected behavior:

- malformed advertise metadata is rejected
- unsupported encoding is rejected
- unadvertised channels reject publish attempts
- accepted publish traffic increments inbound per-topic counters

## Notes

This tutorial step mirrors the implemented callback flow (`onClientAdvertise`,
`onMessageData`, `onClientUnadvertise`) in `bridge_server`.
