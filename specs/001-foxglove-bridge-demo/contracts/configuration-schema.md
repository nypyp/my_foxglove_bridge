# Interface Contract: Configuration Schema

**Date**: 2026-03-15  
**Feature**: `001-foxglove-bridge-demo`

## File Location

Default configuration file: `src/my_foxglove_bridge/config/bridge_config.yaml`

The server may accept an explicit override path through its CLI.

## YAML Schema

```yaml
server:
  host: "0.0.0.0"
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

## Field Definitions

### `server.host`
- Type: string
- Default: `0.0.0.0`
- Meaning: bind address for the WebSocket server

### `server.port`
- Type: integer
- Default: `8765`
- Valid range: `1024..65535`

### `server.max_clients`
- Type: integer
- Default: `50`
- Valid range: `1..65535`
- Planning target: keep default aligned with the constitution's minimum concurrent-client expectation

### `bridge.ros_to_ws_encoding`
- Type: string
- Default: `cdr`
- Allowed values: `cdr`, `json`
- Meaning: outbound ROS->WebSocket encoding for all advertised channels in v1

### `bridge.topic_discovery_interval_ms`
- Type: integer
- Default: `1000`
- Valid range: `100..10000`
- Meaning: ROS graph polling cadence for topic discovery reconciliation

### `limits.per_client_queue_depth`
- Type: integer
- Default: `256`
- Valid range: `1..100000`
- Meaning: maximum queued outbound messages per client before explicit backpressure/drop logic applies

### `logging.level`
- Type: string
- Default: `info`
- Allowed values: `debug`, `info`, `warn`, `error`

## Validation Rules

- Missing optional fields use documented defaults.
- Explicit invalid values are fatal startup errors.
- Invalid YAML structure is a fatal startup error.
- Unknown top-level sections should be logged as warnings and ignored only if they do not affect required behavior.

## Failure Behavior

### Invalid file path
- Log `ERROR`
- Exit non-zero

### Malformed YAML
- Log `ERROR` with parser context
- Exit non-zero

### Invalid encoding value
- Log `ERROR`
- Exit non-zero

### Invalid port or queue depth
- Log `ERROR`
- Exit non-zero

## Example Files

### Minimal configuration

```yaml
server:
  port: 8765

bridge:
  ros_to_ws_encoding: "cdr"
```

### Debug-friendly configuration

```yaml
server:
  host: "127.0.0.1"
  port: 8765
  max_clients: 50

bridge:
  ros_to_ws_encoding: "json"
  topic_discovery_interval_ms: 500

limits:
  per_client_queue_depth: 128

logging:
  level: "debug"
```
