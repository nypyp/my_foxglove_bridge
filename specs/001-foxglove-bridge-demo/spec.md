# Feature Specification: Foxglove Bridge Demo Project

**Feature Branch**: `001-foxglove-bridge-demo`  
**Created**: 2026-03-15  
**Status**: Draft  
**Input**: User description: "创建一个参考 foxglove_bridge 实现的一个demo项目：my_foxglove_bridge，要求：1. 建立为一个分阶段教程项目，在docs中记录每阶段教程 2. 最终项目功能：a. 实现一个服务端，服务端支持客户端发送任意 topic type 的 json 格式的 topic 消息，并桥接为 ros_topic b. 服务端支持将任意 ros topic 桥接为 cdr 格式 或 json 格式发送给客户端，具体编码格式是cdr还是json在启动时配置文件中定义 c. 实现一个客户端，使用websocketpp库实现，具体实现参考 foxglove_bridge中test有可行性方案，但要求客户端重头开始设计"

## Overview

This feature creates a tutorial-based demo project that implements a bidirectional bridge between ROS 2 topics and WebSocket clients, inspired by the foxglove_bridge project. The project serves as a learning resource with phased documentation, demonstrating how to build a production-ready ROS-WebSocket bridge with configurable message encoding while keeping protocol behavior and supported message types aligned with upstream foxglove_bridge in the same ROS environment.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - ROS to WebSocket Bridging (Priority: P1)

As a robotics developer, I want to visualize ROS topic data in external applications by bridging ROS messages to WebSocket clients, so that I can monitor robot state in real-time from web-based dashboards or custom clients.

**Why this priority**: This is the core server functionality that enables the primary use case. Without this, the bridge provides no value. It establishes the foundation for all other features.

**Independent Test**: Can be tested by running the server node, publishing ROS messages to any topic, and verifying they are received by a WebSocket client in the configured format (CDR or JSON).

**Acceptance Scenarios**:

1. **Given** the bridge server is running with encoding configured to CDR, **When** a ROS publisher sends messages to a monitored topic, **Then** connected WebSocket clients receive the messages in CDR binary format
2. **Given** the bridge server is running with encoding configured to JSON, **When** a ROS publisher sends messages to a monitored topic, **Then** connected WebSocket clients receive human-readable JSON representations of the messages
3. **Given** the bridge server is running, **When** multiple clients connect to the same topic, **Then** all connected clients receive broadcasted messages without data corruption

---

### User Story 2 - WebSocket to ROS Bridging (Priority: P1)

As a robotics developer, I want to send commands to my robot from external applications via WebSocket, so that I can control robot behavior from web interfaces or remote clients without direct ROS connectivity.

**Why this priority**: This bidirectional capability completes the bridge functionality, enabling full external control and data exchange. It is equally critical to Story 1 for a functional bridge.

**Independent Test**: Can be tested by connecting a WebSocket client, sending JSON-formatted messages for any topic type, and verifying ROS nodes receive the messages as native ROS messages.

**Acceptance Scenarios**:

1. **Given** a WebSocket client is connected to the bridge server, **When** the client sends a JSON message specifying topic type and payload, **Then** the message is converted and published to the corresponding ROS topic
2. **Given** a WebSocket client sends an invalid JSON message, **When** the server receives it, **Then** the error is logged and the connection remains stable (no crash)
3. **Given** multiple WebSocket clients are connected, **When** they send messages to different topics, **Then** each message is routed to the correct ROS topic without cross-contamination

---

### User Story 3 - Configurable WebSocket Client (Priority: P2)

As a developer integrating with the bridge, I want a reference WebSocket client implementation using websocketpp, so that I can understand the protocol and build my own custom clients.

**Why this priority**: While the server is functional without this, the client serves as critical documentation and enables end-to-end testing. It provides a complete example for users learning the system.

**Independent Test**: Can be tested independently by running the client against the server and verifying bidirectional message flow works as documented.

**Acceptance Scenarios**:

1. **Given** the client executable is built, **When** it connects to a running bridge server, **Then** the connection establishes successfully and can subscribe to ROS topics
2. **Given** the client is connected and subscribed, **When** ROS messages are published, **Then** the client receives and displays them in the configured format
3. **Given** the client is connected, **When** the user sends a command via the client interface, **Then** the command is transmitted to the bridge and published to ROS

---

### User Story 4 - Phased Tutorial Documentation (Priority: P3)

As a learner studying ROS-WebSocket integration, I want step-by-step tutorials documenting each development phase, so that I can understand the architecture decisions and implementation details progressively.

**Why this priority**: Educational value is important but secondary to functional implementation. This story documents the learning process for future developers.

**Independent Test**: Can be validated by following each tutorial phase and verifying the described functionality works as documented.

**Acceptance Scenarios**:

1. **Given** a developer follows Phase 1 tutorial, **When** they complete the steps, **Then** they have a working WebSocket server that accepts connections
2. **Given** a developer follows Phase 2 tutorial, **When** they complete the steps, **Then** they can bridge ROS topics to WebSocket clients
3. **Given** a developer follows all phases sequentially, **When** they complete the final phase, **Then** they have a fully functional bidirectional bridge matching this specification

---

### Edge Case Expectations

- When a WebSocket client sends a message for an unsupported topic type, the server MUST reject that operation with a protocol-compliant error response, log the failure, and keep the connection alive.
- When handling very large ROS messages (for example point clouds or images), the system MUST use documented bounded-queue or backpressure behavior, preserve payload integrity for delivered messages, and surface dropped or rejected traffic in logs and statistics.
- When a connection drops mid-transmission, the server MUST release client-owned subscriptions, publishers, and channel bindings without leaking resources and allow the client to reconnect cleanly.
- During rapid client connect or disconnect cycles, the server MUST avoid duplicate registrations, stale session state, and unbounded resource growth.
- When the configuration file specifies an invalid encoding format or other invalid explicit value, startup MUST fail fast with a clear error instead of silently falling back.
- When ROS middleware initialization fails at startup, the server MUST exit with a clear fatal error; when topic discovery is temporarily unavailable after startup, the server MUST log the condition and continue retrying discovery without crashing.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The system MUST expose a WebSocket server that accepts client connections on a configurable port
- **FR-002**: The server MUST support dynamically exposing and subscribing clients to ROS topics at runtime for message types supported by upstream foxglove_bridge in the same ROS environment
- **FR-003**: The server MUST convert ROS messages to either CDR binary format or JSON format based on startup configuration
- **FR-004**: The server MUST accept protocol-compliant client publish messages encoded as JSON and convert them to ROS messages for all topic types supported by upstream foxglove_bridge in the same ROS environment; CDR-encoded inbound client publish payloads are not supported
- **FR-005**: The server MUST support simultaneous connections from multiple WebSocket clients
- **FR-006**: The server MUST read encoding configuration (CDR or JSON) from a configuration file at startup; all server parameters (port, encoding, log level, and any future options) MUST be sourced from this single YAML file — no secondary or implicit configuration sources are permitted
- **FR-007**: The client MUST use the websocketpp library for WebSocket communication
- **FR-008**: The client MUST support both receiving messages from and sending messages to the bridge server
- **FR-009**: The project MUST include phased tutorials in the `docs/` directory covering each development milestone
- **FR-010**: The server MUST gracefully handle malformed client messages without crashing
- **FR-011**: The system MUST log connection events, errors, and message statistics for debugging, including at minimum per-topic outbound counts, per-topic inbound counts, per-client sent and failed frame counts, reconnect or disconnect events, and backpressure drops or rejects
- **FR-012**: The WebSocket protocol implementation MUST fully align with the official Foxglove WebSocket protocol frame semantics, without introducing custom frame variants
- **FR-013**: Message type compatibility MUST match upstream foxglove_bridge capability in the same runtime environment (including schema and encoding handling behavior)

### Assumptions

- Target platform is ROS 2 (Humble or later)
- WebSocket communication uses standard WebSocket protocol (ws://)
- WebSocket frame semantics strictly follow the official Foxglove WebSocket protocol
- JSON message format follows ROS message structure conventions
- CDR encoding uses standard ROS 2 serialization
- Message type support scope is defined as parity with upstream foxglove_bridge, not broader than upstream behavior
- Tutorial readers have basic ROS 2 and C++ knowledge

### Key Entities

- **Bridge Server**: The ROS 2 node that manages WebSocket connections and performs message conversion
  - Attributes: port, encoding mode (CDR/JSON), active subscriptions, connected clients
   - Relationships: Communicates with the ROS graph and middleware, manages multiple Client Connections
- **WebSocket Client**: External application connecting to the bridge via WebSocket
  - Attributes: connection ID, subscribed topics, last activity timestamp
  - Relationships: Connects to Bridge Server
- **Topic Subscription**: Mapping between a ROS topic and connected WebSocket clients
  - Attributes: topic name, message type, subscriber count
  - Relationships: Belongs to Bridge Server, referenced by multiple Clients
- **Configuration File**: YAML file specifying server parameters
  - Attributes: encoding format, port number, log level
  - Relationships: Read by Bridge Server at startup

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In three documented clean-environment tutorial walkthroughs captured in `docs/tutorial/06_validation_and_troubleshooting.md`, users can complete the entire tutorial series in under 4 hours, with each phase taking 20-40 minutes
- **SC-002**: In representative local validation, the bridge transmits ROS messages to WebSocket clients with end-to-end latency under 10 ms at p95
- **SC-003**: In representative local validation, the server supports at least 50 simultaneous WebSocket connections while maintaining correct message delivery and stable connections
- **SC-004**: In a clean Ubuntu 22.04 + ROS 2 Humble environment, 3/3 reproducible setup-and-run validation attempts succeed by following quickstart only (no manual fixes)
- **SC-005**: On the compatibility test matrix, my_foxglove_bridge and upstream foxglove_bridge produce identical pass/fail outcomes for supported message types in both ROS->WebSocket and WebSocket->ROS directions
- **SC-006**: In representative local benchmarking, the bridge sustains at least 1000 messages per second per active channel without message corruption or forced message loss outside documented backpressure behavior
- **SC-007**: The system completes a continuous 1-hour representative local validation run without crashes, forced restarts, or unbounded memory growth
- **SC-008**: Protocol conformance validation for handshake, subscribe/unsubscribe, advertise/unadvertise, and data frames completes with 0 semantic mismatches against the official Foxglove WebSocket protocol

## Tutorial Phases Outline

The documentation will be structured as progressive tutorials:

1. **Phase 1: Project Setup & WebSocket Server Foundation**
   - ROS 2 package structure
   - Foxglove SDK-based WebSocket server foundation
   - Client connection handling

2. **Phase 2: ROS Integration & Topic Subscription**
   - ROS 2 node integration
   - Subscribing to ROS topics
   - Broadcasting to connected clients

3. **Phase 3: Message Conversion & Configuration**
   - CDR serialization/deserialization
   - JSON format handling
   - YAML configuration file support

4. **Phase 4: Bidirectional Communication**
   - Client-to-server message handling
   - ROS message publishing from WebSocket
   - Topic type resolution

5. **Phase 5: Reference Client Implementation**
   - Standalone websocketpp client
   - Command-line interface
   - Message display and transmission

6. **Phase 6: Testing & Validation**
   - Integration testing approach
   - Performance benchmarking
   - Debugging techniques

---

**Specification Version**: 1.0.0  
**Last Updated**: 2026-03-15
