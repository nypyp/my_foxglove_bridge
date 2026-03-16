# 04. WebSocket to ROS

## Goal

Cover client advertisement, payload validation, and generic ROS publication.

## Prerequisites

- Complete [03_message_encoding_and_config.md](./03_message_encoding_and_config.md)
- Bridge server running and reachable by `ws_client`
- ROS shell sourced for topic inspection

## Estimated time

20-30 minutes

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

## Verification checkpoints

- `advertise` creates a writable client channel
- `publish` succeeds only after advertisement
- `ros2 topic echo` confirms published payload on ROS side
- error conditions are explicit and non-crashing

## Troubleshooting

| Symptom | Likely cause | Detection check | Recovery action |
|---|---|---|---|
| `publish` rejected | Channel not advertised | Verify prior `advertise` command output | Advertise channel first |
| No ROS message observed | Wrong topic/type pair | Compare advertise topic/type with `ros2 topic info` | Correct topic/type and retry |
| Encoding error | Unsupported encoding value | Inspect advertise command fields | Use `json` or `cdr` |

## Notes

This tutorial step mirrors the implemented callback flow (`onClientAdvertise`,
`onMessageData`, `onClientUnadvertise`) in `bridge_server`.

## Next step

Continue to [05_reference_client.md](./05_reference_client.md).
