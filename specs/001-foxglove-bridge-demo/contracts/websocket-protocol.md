# Interface Contract: WebSocket Protocol

**Date**: 2026-03-15  
**Feature**: `001-foxglove-bridge-demo`

## Normative Sources

This project has two protocol authorities, in order:

1. The official Foxglove WebSocket protocol specification
2. The workspace reference implementation at `src/foxglove_bridge` (package version `3.2.4`) for compatibility-parity behavior in the same ROS runtime environment

If this document conflicts with the official protocol, the official protocol wins.

## Compliance Rules

### Rule 1: No custom frame variants

- Control operations use protocol-defined JSON text frames.
- Data transfer uses protocol-defined binary frame semantics.
- The bridge must not invent a custom `message` envelope or any other compatibility shortcut.

### Rule 2: Server handshake

On connection, the server must expose protocol-consistent server identity and capabilities.

Required behavior:
- `serverInfo` semantics match the official protocol.
- Supported encodings expose `cdr` and `json` when available to the implementation.
- Capability flags use protocol-defined names only.

### Rule 3: Subscription lifecycle

The server must support protocol-consistent:
- `subscribe`
- `unsubscribe`
- channel advertisement / de-advertisement visibility

Behavioral requirements:
- Duplicate subscribe or unsubscribe requests do not crash the server.
- Subscription state is cleaned up on disconnect.
- Subscription state remains isolated per client.

### Rule 4: Client publish lifecycle

The server must support protocol-consistent:
- `advertise`
- client data publish
- `unadvertise`

Behavioral requirements:
- Missing required advertise metadata is rejected explicitly.
- Unsupported message types or schemas follow the same outcome class as upstream `foxglove_bridge` in the same environment.
- Malformed payloads do not terminate the process.

### Rule 5: Encoding behavior

- ROS->WebSocket uses the startup-selected outbound mode from configuration: `cdr` or `json`.
- WebSocket->ROS accepts the encodings required for compatibility with the official protocol and upstream behavior; the reference client and minimum acceptance tests require JSON publish support.
- Encoding mismatches generate explicit errors rather than silent coercion.

## Compatibility Target

Compatibility parity means matching upstream `foxglove_bridge` outcome classes for:
- topic advertisement availability
- schema handling behavior
- supported message-type pass/fail results
- error outcomes for invalid publish requests

The parity target is the upstream bridge shipped in this workspace, not an unspecified remote version.

## Required Contract Tests

The implementation is not ready for `/speckit.implement` unless regenerated tasks cover all of the following:

1. Handshake contract test (`serverInfo`, capabilities, supported encodings)
2. Subscription contract test (`subscribe`/`unsubscribe`)
3. Client publish contract test (`advertise`/publish/`unadvertise`)
4. Binary frame semantics contract test (no custom frame shapes)
5. Compatibility matrix regression test against workspace `src/foxglove_bridge`

## Error Handling Contract

- All protocol violations are surfaced with explicit protocol-consistent errors or closes.
- Malformed client messages are logged and do not crash the server.
- Connection teardown releases all subscriptions, publishers, and queued resources.
