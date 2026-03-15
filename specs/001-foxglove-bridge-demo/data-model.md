# Data Model: Foxglove Bridge Demo Project

**Date**: 2026-03-15  
**Feature**: `001-foxglove-bridge-demo`

## Entity 1: BridgeConfig

**Purpose**: Immutable validated configuration loaded at server startup.

| Field | Type | Required | Notes |
|------|------|----------|-------|
| `host` | string | Yes | Bind address for the WebSocket server. Default `0.0.0.0`. |
| `port` | uint16 | Yes | Must be within `1024..65535`. Default `8765`. |
| `max_clients` | uint32 | Yes | Default `50`; cannot be lower than `1`. Constitution-aligned deployments use `>=50`. |
| `ros_to_ws_encoding` | enum(`cdr`,`json`) | Yes | Startup-selected outbound encoding mode. |
| `topic_discovery_interval_ms` | uint32 | Yes | Poll cadence for ROS graph reconciliation. |
| `per_client_queue_depth` | uint32 | Yes | Outbound backpressure cap for each client. |
| `log_level` | enum(`debug`,`info`,`warn`,`error`) | Yes | ROS log verbosity. |
| `config_path` | string | No | Resolved path of the loaded YAML file for diagnostics. |

**Validation rules**:
- Omitted optional fields receive defaults.
- Explicit invalid values are fatal startup errors.
- `ros_to_ws_encoding` is case-sensitive and limited to `cdr` or `json`.

## Entity 2: ClientSession

**Purpose**: Runtime state for one connected WebSocket client.

| Field | Type | Notes |
|------|------|-------|
| `client_id` | uint32 | Stable for the lifetime of the connection. |
| `remote_endpoint` | string | Peer address for logging/debugging. |
| `connected_at` | timestamp | Connection establishment time. |
| `last_activity_at` | timestamp | Updated on control/data traffic. |
| `subscriptions` | set<uint64> | Active protocol channel subscriptions. |
| `advertisements` | set<uint64> | Client-declared publish channels. |
| `queued_messages` | uint32 | Current backlog against `per_client_queue_depth`. |
| `state` | enum(`connected`,`closing`,`closed`) | Session lifecycle state. |

**Validation rules**:
- A client cannot exceed `max_clients` budget across all sessions.
- Queue overflow triggers explicit drop/backpressure handling and logging.

## Entity 3: ChannelDescriptor

**Purpose**: Server-side description of one ROS topic as advertised through Foxglove protocol.

| Field | Type | Notes |
|------|------|-------|
| `channel_id` | uint64 | Protocol-visible channel identifier. |
| `topic_name` | string | Fully qualified ROS topic name. |
| `topic_type` | string | ROS interface type name. |
| `schema_name` | string | Protocol schema/type identifier. |
| `encoding` | enum(`cdr`,`json`) | Derived from `BridgeConfig.ros_to_ws_encoding`. |
| `is_advertised` | bool | Whether the topic is currently exposed to clients. |

**Relationships**:
- One `ChannelDescriptor` may have many `ClientSubscriptionBinding` records.
- One topic maps to at most one active channel descriptor at a time.

## Entity 4: ClientSubscriptionBinding

**Purpose**: Join record between a client session and a channel descriptor.

| Field | Type | Notes |
|------|------|-------|
| `client_id` | uint32 | FK to `ClientSession`. |
| `channel_id` | uint64 | FK to `ChannelDescriptor`. |
| `subscribed_at` | timestamp | Subscription creation time. |
| `delivered_count` | uint64 | Number of outbound messages sent to this client for this channel. |

**Validation rules**:
- Duplicate subscribe requests for the same `(client_id, channel_id)` are idempotent.
- Unsubscribe on a missing binding is logged and handled without crashing.

## Entity 5: TopicBridgeBinding

**Purpose**: Runtime bridge object that connects one ROS topic to one advertised channel.

| Field | Type | Notes |
|------|------|-------|
| `topic_name` | string | Unique key. |
| `topic_type` | string | Required for generic subscription. |
| `subscription_handle` | `rclcpp::GenericSubscription::SharedPtr` | Active ROS subscription. |
| `subscriber_count` | uint32 | Number of WebSocket clients currently consuming this topic. |
| `last_message_at` | timestamp | Last forwarded ROS message timestamp. |

**State transitions**:
- `discovered` -> `advertised` when the topic is announced to clients.
- `advertised` -> `bridging` when at least one client subscribes.
- `bridging` -> `advertised` when subscriber count drops to zero.
- `advertised` -> `removed` when the topic disappears from the ROS graph.

## Entity 6: ClientPublicationBinding

**Purpose**: Runtime state for a client-advertised write path from WebSocket to ROS.

| Field | Type | Notes |
|------|------|-------|
| `client_id` | uint32 | Owning client. |
| `channel_id` | uint64 | Client-provided or protocol-assigned publish channel. |
| `topic_name` | string | ROS topic to publish to. |
| `topic_type` | string | Required to resolve type support and parser behavior. |
| `accepted_encoding` | enum(`json`,`cdr`) | Must match supported protocol/upstream behavior. |
| `publisher_handle` | `rclcpp::GenericPublisher::SharedPtr` | Active ROS publisher. |
| `state` | enum(`advertised`,`publishing`,`released`) | Publish lifecycle state. |

**Validation rules**:
- Invalid advertise metadata is rejected with protocol-consistent errors.
- Unsupported type/schema behavior follows the upstream compatibility contract.

## Entity 7: MessageSchemaCache

**Purpose**: Reusable cache for message definitions and conversion helpers.

| Field | Type | Notes |
|------|------|-------|
| `topic_type` | string | Cache key. |
| `schema_text` | string | Message definition text or equivalent schema payload. |
| `json_parser` | opaque handle | `rosx_introspection` parsing helper for inbound JSON. |
| `last_used_at` | timestamp | Supports diagnostics and future eviction policies. |

**Relationships**:
- Shared by `ChannelDescriptor` and `ClientPublicationBinding`.
- Owned by the bridge server runtime.

## Aggregate Relationships

- `BridgeConfig` configures the whole bridge server.
- `ClientSession` owns zero or more `ClientSubscriptionBinding` and `ClientPublicationBinding` records.
- `ChannelDescriptor` is backed by one `TopicBridgeBinding` when the topic is active.
- `MessageSchemaCache` is shared infrastructure for both ROS->WebSocket and WebSocket->ROS conversion flows.

## Lifecycle Overview

### ROS -> WebSocket path
1. Topic is discovered in the ROS graph.
2. A `ChannelDescriptor` is advertised.
3. Client subscribes, creating a `ClientSubscriptionBinding`.
4. `TopicBridgeBinding` forwards serialized ROS data through the configured outbound encoding.

### WebSocket -> ROS path
1. Client advertises a writable channel.
2. Bridge validates metadata and creates `ClientPublicationBinding`.
3. Incoming client payload is validated and converted with `MessageSchemaCache`.
4. Resulting serialized ROS message is published through the generic publisher.
5. Unadvertise or disconnect releases the binding.
