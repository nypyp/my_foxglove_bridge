# Tasks: Foxglove Bridge Demo Project

**Input**: Design documents from `/specs/001-foxglove-bridge-demo/`
**Prerequisites**: plan.md (required), spec.md (required for user stories), research.md, data-model.md, contracts/

**Tests**: Required by the specification and constitution; write failing tests before implementation in each user-story phase.

**Organization**: Tasks are grouped by user story to enable independent implementation and testing of each story.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies)
- **[Story]**: Which user story this task belongs to (e.g. `[US1]`, `[US2]`)
- Include exact file paths in descriptions

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Align the existing ROS 2 package with the planned structure, dependencies, and tutorial scaffolding.

- [X] T001 Update package metadata and dependency declarations in src/my_foxglove_bridge/package.xml
- [X] T002 Update build, install, compiler warning flags, lint, and test scaffolding in src/my_foxglove_bridge/CMakeLists.txt
- [X] T003 [P] Add code style rules in .clang-format
- [X] T004 [P] Add static analysis configuration in .clang-tidy and enable ament_cppcheck plus ament_cpplint in src/my_foxglove_bridge/CMakeLists.txt
- [X] T005 [P] Create the default bridge configuration file in src/my_foxglove_bridge/config/bridge_config.yaml
- [X] T006 [P] Create the launch entry point in src/my_foxglove_bridge/launch/bridge.launch.py
- [X] T007 [P] Create tutorial skeleton files in docs/tutorial/00_index.md, docs/tutorial/01_server_foundation.md, docs/tutorial/02_ros_to_websocket.md, docs/tutorial/03_message_encoding_and_config.md, docs/tutorial/04_websocket_to_ros.md, docs/tutorial/05_reference_client.md, and docs/tutorial/06_validation_and_troubleshooting.md
- [X] T008 [P] Add symbol visibility helpers in src/my_foxglove_bridge/include/my_foxglove_bridge/visibility_control.hpp

**Checkpoint**: The package layout, build system, warning flags, static analysis gates, and documentation skeleton match plan.md.

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Build the shared configuration, protocol, codec, and test infrastructure that every user story depends on.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

- [X] T009 [P] Add unit tests for configuration parsing and validation in src/my_foxglove_bridge/test/unit/test_bridge_config.cpp
- [X] T010 [P] Add unit tests for schema caching and type support lookup in src/my_foxglove_bridge/test/unit/test_ros_type_support_cache.cpp
- [X] T011 [P] Add contract tests for handshake capabilities, supported encodings, and an early upstream-parity smoke matrix in src/my_foxglove_bridge/test/contract/test_server_handshake.cpp
- [X] T012 [P] Add integration tests for invalid config paths and startup failures in src/my_foxglove_bridge/test/integration/test_bridge_startup.py
- [X] T013 Create validated configuration declarations in src/my_foxglove_bridge/include/my_foxglove_bridge/bridge_config.hpp
- [X] T014 Implement configuration loading and fatal validation errors in src/my_foxglove_bridge/src/bridge_config.cpp
- [X] T015 Create runtime type-support cache declarations in src/my_foxglove_bridge/include/my_foxglove_bridge/ros_type_support_cache.hpp
- [X] T016 Implement message definition and type-support caching in src/my_foxglove_bridge/src/ros_type_support_cache.cpp
- [X] T017 Create protocol adapter declarations for Foxglove control and data semantics in src/my_foxglove_bridge/include/my_foxglove_bridge/protocol_adapter.hpp
- [X] T018 Implement handshake metadata, error responses, and frame helpers in src/my_foxglove_bridge/src/protocol_adapter.cpp
- [X] T019 Create ROS message codec declarations in src/my_foxglove_bridge/include/my_foxglove_bridge/ros_message_codec.hpp
- [X] T020 Implement CDR and JSON conversion helpers in src/my_foxglove_bridge/src/ros_message_codec.cpp
- [X] T021 Add reusable protocol test client helpers in src/my_foxglove_bridge/test/contract/protocol_test_client.hpp
- [X] T021A [P] Add unit tests for public protocol adapter helpers and error-frame construction in src/my_foxglove_bridge/test/unit/test_protocol_adapter.cpp
- [X] T021B [P] Add unit tests for public ROS message codec encode, decode, and validation helpers in src/my_foxglove_bridge/test/unit/test_ros_message_codec.cpp

**Checkpoint**: Configuration loading, protocol primitives, schema caching, and conversion helpers are test-backed and reusable.

---

## Phase 3: User Story 1 - ROS to WebSocket Bridging (Priority: P1) 🎯 MVP

**Goal**: Deliver the bridge server path that discovers ROS topics, advertises protocol channels, and forwards messages to WebSocket clients in the configured outbound encoding.

**Independent Test**: Start bridge_server, publish ROS messages to a topic, and verify subscribed WebSocket clients receive CDR or JSON payloads without corruption.

### Tests for User Story 1

> **NOTE**: Write these tests first, confirm they fail, then implement the story.

- [X] T022 [P] [US1] Add contract tests for topic advertisement and subscribe or unsubscribe flows in src/my_foxglove_bridge/test/contract/test_server_subscription.cpp
- [X] T023 [P] [US1] Add integration tests for ROS to WebSocket delivery in src/my_foxglove_bridge/test/integration/test_ros_to_websocket.py
- [X] T024 [P] [US1] Add unit tests for channel registration, client session bookkeeping, and fan-out in src/my_foxglove_bridge/test/unit/test_bridge_server_ros_to_ws.cpp

### Implementation for User Story 1

- [X] T025 [US1] Create bridge server declarations in src/my_foxglove_bridge/include/my_foxglove_bridge/bridge_server.hpp
- [X] T026 [US1] Implement server construction, SDK setup, and topic discovery polling in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T027 [US1] Implement channel advertisement and schema registration in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T028 [US1] Implement subscribe and unsubscribe lifecycle handling in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T029 [US1] Implement ROS message fan-out, outbound encoding selection, per-topic outbound counts, and per-client sent or failed frame statistics in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T030 [US1] Implement connection lifecycle logging, max-client enforcement, and disconnect cleanup in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T031 [US1] Implement the bridge server executable and CLI config loading in src/my_foxglove_bridge/src/bridge_server_main.cpp
- [X] T032 [US1] Register the bridge_server target, libraries, and install rules in src/my_foxglove_bridge/CMakeLists.txt
- [X] T033 [US1] Wire launch-time parameters for the server in src/my_foxglove_bridge/launch/bridge.launch.py
- [X] T034 [US1] Document the server-facing default configuration fields in src/my_foxglove_bridge/config/bridge_config.yaml

**Checkpoint**: User Story 1 is fully functional and independently testable.

---

## Phase 4: User Story 2 - WebSocket to ROS Bridging (Priority: P1)

**Goal**: Let WebSocket clients advertise writable channels and publish payloads that become native ROS messages with upstream-compatible behavior.

**Independent Test**: Connect a WebSocket client, advertise a writable topic, publish a JSON payload, and verify a ROS node receives the expected native message while malformed payloads fail gracefully.

### Tests for User Story 2

> **NOTE**: Write these tests first, confirm they fail, then implement the story.

- [X] T035 [P] [US2] Add contract tests for advertise, publish, and unadvertise flows in src/my_foxglove_bridge/test/contract/test_client_publish.cpp
- [X] T036 [P] [US2] Add integration tests for WebSocket to ROS message publication in src/my_foxglove_bridge/test/integration/test_websocket_to_ros.py
- [X] T037 [P] [US2] Add unit tests for JSON inbound decoding, publisher lifecycle, and error routing in src/my_foxglove_bridge/test/unit/test_bridge_server_ws_to_ros.cpp

### Implementation for User Story 2

- [X] T038 [US2] Extend publish-side server declarations in src/my_foxglove_bridge/include/my_foxglove_bridge/bridge_server.hpp
- [X] T039 [US2] Implement client advertisement validation and publisher binding creation in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T040 [US2] Implement JSON payload conversion and generic ROS publish flow in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T041 [US2] Implement unadvertise handling and disconnect-time publisher cleanup in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T042 [US2] Implement malformed payload, unsupported type, and invalid schema error handling in src/my_foxglove_bridge/src/bridge_server.cpp
- [X] T043 [US2] Extend inbound JSON publish support in src/my_foxglove_bridge/src/ros_message_codec.cpp
- [X] T044 [US2] Extend protocol-level publish error responses in src/my_foxglove_bridge/src/protocol_adapter.cpp
- [X] T045 [US2] Extend CLI startup reporting for publish-side capabilities in src/my_foxglove_bridge/src/bridge_server_main.cpp
- [X] T046 [US2] Record inbound per-topic counts, rejected publish statistics, and routing isolation safeguards in src/my_foxglove_bridge/src/bridge_server.cpp

**Checkpoint**: User Stories 1 and 2 work together as a bidirectional bridge and remain independently testable.

---

## Phase 5: User Story 3 - Configurable WebSocket Client (Priority: P2)

**Goal**: Deliver a websocketpp-based reference client that can connect, subscribe, display messages, and publish commands to the bridge server.

**Independent Test**: Run ws_client against bridge_server, subscribe to a ROS topic, receive data, publish a command payload, and verify the ROS side receives it.

### Tests for User Story 3

> **NOTE**: Write these tests first, confirm they fail, then implement the story.

- [X] T047 [P] [US3] Add contract tests for reference-client handshake and subscription behavior in src/my_foxglove_bridge/test/contract/test_ws_client_protocol.cpp
- [X] T048 [P] [US3] Add integration tests for end-to-end client usage in src/my_foxglove_bridge/test/integration/test_reference_client.py
- [X] T049 [P] [US3] Add unit tests for client CLI parsing and session state transitions in src/my_foxglove_bridge/test/unit/test_ws_client.cpp

### Implementation for User Story 3

- [X] T050 [US3] Create websocketpp client declarations in src/my_foxglove_bridge/include/my_foxglove_bridge/client/ws_client.hpp
- [X] T051 [US3] Implement WebSocket session handling and protocol callbacks in src/my_foxglove_bridge/src/client/ws_client.cpp
- [X] T052 [US3] Implement subscribe and unsubscribe commands in src/my_foxglove_bridge/src/client/ws_client.cpp
- [X] T053 [US3] Implement advertise and publish commands in src/my_foxglove_bridge/src/client/ws_client.cpp
- [X] T054 [US3] Implement message rendering, connection lifecycle logging, and receive handlers in src/my_foxglove_bridge/src/client/ws_client.cpp
- [X] T055 [US3] Implement the client CLI entry point in src/my_foxglove_bridge/src/client/ws_client_main.cpp
- [X] T056 [US3] Register the ws_client target and dependency wiring in src/my_foxglove_bridge/CMakeLists.txt
- [X] T057 [US3] Implement scriptable stdin command parsing for demos and tests in src/my_foxglove_bridge/src/client/ws_client.cpp
- [X] T058 [US3] Implement client-side validation for server URI and unsupported commands in src/my_foxglove_bridge/src/client/ws_client_main.cpp

**Checkpoint**: User Story 3 is independently functional and can drive both read and write flows against the bridge.

---

## Phase 6: User Story 4 - Phased Tutorial Documentation (Priority: P3)

**Goal**: Publish a step-by-step tutorial sequence that mirrors the implementation phases and lets a reader reproduce the bridge incrementally.

**Independent Test**: Follow the tutorial files in order and verify each phase's documented commands and outcomes match the implemented bridge behavior.

### Implementation for User Story 4

- [ ] T059 [P] [US4] Write the tutorial index and reading order in docs/tutorial/00_index.md
- [ ] T060 [P] [US4] Write the server foundation tutorial in docs/tutorial/01_server_foundation.md
- [ ] T061 [P] [US4] Write the ROS to WebSocket tutorial in docs/tutorial/02_ros_to_websocket.md
- [ ] T062 [P] [US4] Write the message encoding and configuration tutorial in docs/tutorial/03_message_encoding_and_config.md
- [X] T063 [P] [US4] Write the WebSocket to ROS tutorial in docs/tutorial/04_websocket_to_ros.md
- [X] T064 [P] [US4] Write the reference client tutorial in docs/tutorial/05_reference_client.md
- [ ] T065 [US4] Write the validation, troubleshooting, and timing walkthrough in docs/tutorial/06_validation_and_troubleshooting.md
- [X] T066 [US4] Write package-level usage and tutorial links in src/my_foxglove_bridge/README.md
- [ ] T067 [US4] Run three clean-environment quickstart validation attempts, capture the exact flow, and record the 3/3 outcome in specs/001-foxglove-bridge-demo/quickstart.md
- [ ] T068 [US4] Add the tutorial validation checklist, per-phase timing capture method, and evidence for three documented walkthrough runs in docs/tutorial/06_validation_and_troubleshooting.md

**Checkpoint**: The tutorial set is complete, validated, and can be followed as a staged learning path.

---

## Phase 7: Polish & Cross-Cutting Concerns

**Purpose**: Finish parity, resilience, performance, and reproducibility work that affects multiple stories.

- [ ] T069 [P] Add upstream compatibility regression tests against src/foxglove_bridge in src/my_foxglove_bridge/test/contract/test_upstream_parity.cpp
- [ ] T070 [P] Add binary frame semantics regression tests in src/my_foxglove_bridge/test/contract/test_binary_frame_semantics.cpp
- [ ] T071 [P] Add connection-drop and rapid-reconnect integration tests in src/my_foxglove_bridge/test/integration/test_connection_resilience.py
- [ ] T072 [P] Add large-message, backpressure, and discovery-retry integration tests in src/my_foxglove_bridge/test/integration/test_large_message_flow.py and src/my_foxglove_bridge/test/integration/test_bridge_startup.py
- [X] T073 [P] Add throughput, 50-client load, and sub-10 ms p95 latency benchmark coverage including the 1000 messages per second per channel target in src/my_foxglove_bridge/test/integration/test_performance_matrix.py; also verify correct callback group configuration (mutually exclusive vs reentrant) and include a CPU-profile capture (e.g. perf or gprof) to confirm no single thread bottleneck under max-client load
- [ ] T074 [P] Add one-hour memory-safety coverage with explicit Valgrind or ASan leak checks in src/my_foxglove_bridge/test/integration/test_memory_stability.py and src/my_foxglove_bridge/CMakeLists.txt
- [ ] T075 Implement graceful shutdown, queue limits, backpressure drop or reject accounting, and resilience cleanups in src/my_foxglove_bridge/src/bridge_server.cpp
- [ ] T076 Optimize schema and codec reuse for repeated message types in src/my_foxglove_bridge/src/ros_message_codec.cpp
- [ ] T077 Add doxygen comments to public APIs in src/my_foxglove_bridge/include/my_foxglove_bridge/bridge_config.hpp, src/my_foxglove_bridge/include/my_foxglove_bridge/bridge_server.hpp, src/my_foxglove_bridge/include/my_foxglove_bridge/protocol_adapter.hpp, src/my_foxglove_bridge/include/my_foxglove_bridge/ros_message_codec.hpp, src/my_foxglove_bridge/include/my_foxglove_bridge/ros_type_support_cache.hpp, and src/my_foxglove_bridge/include/my_foxglove_bridge/client/ws_client.hpp
- [X] T078 [P] Add line-coverage report generation and an enforced >=80% gate to src/my_foxglove_bridge/CMakeLists.txt and .github/workflows/bridge_quality_gates.yml; also add CI jobs in .github/workflows/bridge_quality_gates.yml for ament_clang_format, ament_clang_tidy, ament_cppcheck, and ament_cpplint so style and static-analysis gates are enforced in CI, not just locally
- [X] T079 [P] Add automated performance-regression tracking for benchmark results in .github/workflows/bridge_quality_gates.yml and document the failure thresholds in specs/001-foxglove-bridge-demo/quickstart.md

**Checkpoint**: Protocol parity, performance, reproducibility, and documentation quality gates all pass.

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies; start immediately.
- **Foundational (Phase 2)**: Depends on Setup; blocks all user stories.
- **User Story 1 (Phase 3)**: Depends on Foundational.
- **User Story 2 (Phase 4)**: Depends on User Story 1 because it extends the same server runtime and publish path.
- **User Story 3 (Phase 5)**: Depends on User Story 1 for a working server target; can proceed in parallel with later User Story 2 refinement once the basic server contract is available.
- **User Story 4 (Phase 6)**: Depends on User Stories 1 through 3 so the tutorials describe real behavior.
- **Polish (Phase 7)**: Depends on all desired user stories being complete.

### User Story Dependencies

- **US1 (P1)**: First MVP slice; establishes the server runtime and outbound bridge.
- **US2 (P1)**: Builds on the US1 server to add inbound publish semantics.
- **US3 (P2)**: Needs the US1 server contract and benefits from US2 for full bidirectional demos.
- **US4 (P3)**: Documents the final staged system.

### Within Each User Story

- Tests MUST be written and observed failing before implementation tasks begin.
- Header and interface declarations precede source implementation.
- Runtime behavior lands before CLI, launch, or documentation glue.
- Each story reaches its checkpoint before moving to the next priority phase.

### Parallel Opportunities

- Setup tasks marked [P] can run in parallel after T001 and T002 establish the package baseline.
- Foundational test tasks T009 through T012 can run in parallel.
- Within US1, T022 through T024 can run in parallel before server implementation starts.
- Within US2, T035 through T037 can run in parallel before publish-path implementation starts.
- Within US3, T047 through T049 can run in parallel before client implementation starts.
- US4 tutorial files T059 through T064 can be written in parallel once feature behavior is stable.
- Polish tests T069 through T074 can run in parallel across separate files, while T078 and T079 can proceed in parallel as automation work.

---

## Parallel Example: User Story 1

```bash
# Write failing tests for User Story 1 in parallel:
Task: "T022 [US1] Contract tests in src/my_foxglove_bridge/test/contract/test_server_subscription.cpp"
Task: "T023 [US1] Integration tests in src/my_foxglove_bridge/test/integration/test_ros_to_websocket.py"
Task: "T024 [US1] Unit tests in src/my_foxglove_bridge/test/unit/test_bridge_server_ros_to_ws.cpp"

# After T025 creates the interface, continue the implementation sequence:
Task: "T026 [US1] Implement discovery and SDK setup in src/my_foxglove_bridge/src/bridge_server.cpp"
Task: "T027 [US1] Implement subscription lifecycle in src/my_foxglove_bridge/src/bridge_server.cpp"
```

---

## Parallel Example: User Story 2

```bash
# Write failing tests for User Story 2 in parallel:
Task: "T035 [US2] Contract tests in src/my_foxglove_bridge/test/contract/test_client_publish.cpp"
Task: "T036 [US2] Integration tests in src/my_foxglove_bridge/test/integration/test_websocket_to_ros.py"
Task: "T037 [US2] Unit tests in src/my_foxglove_bridge/test/unit/test_bridge_server_ws_to_ros.cpp"

# Then implement the publish path in sequence:
Task: "T039 [US2] Implement advertisement validation in src/my_foxglove_bridge/src/bridge_server.cpp"
Task: "T040 [US2] Implement publish flow in src/my_foxglove_bridge/src/bridge_server.cpp"
```

---

## Parallel Example: User Story 3

```bash
# Write failing tests for User Story 3 in parallel:
Task: "T047 [US3] Contract tests in src/my_foxglove_bridge/test/contract/test_ws_client_protocol.cpp"
Task: "T048 [US3] Integration tests in src/my_foxglove_bridge/test/integration/test_reference_client.py"
Task: "T049 [US3] Unit tests in src/my_foxglove_bridge/test/unit/test_ws_client.cpp"

# After the interface exists, split client work across receive and publish paths:
Task: "T052 [US3] Implement subscribe or unsubscribe commands in src/my_foxglove_bridge/src/client/ws_client.cpp"
Task: "T053 [US3] Implement advertise or publish commands in src/my_foxglove_bridge/src/client/ws_client.cpp"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Complete Phase 1: Setup.
2. Complete Phase 2: Foundational.
3. Complete Phase 3: User Story 1.
4. **STOP and VALIDATE**: Run the US1 contract, unit, and integration tests.
5. Demo the outbound bridge before expanding scope.

### Incremental Delivery

1. Setup + Foundational -> reusable bridge infrastructure ready.
2. US1 -> outbound ROS to WebSocket MVP.
3. US2 -> full bidirectional bridge.
4. US3 -> reference client for demos and repeatable validation.
5. US4 -> tutorial deliverable for learners.
6. Polish -> parity, performance, and reproducibility gates.

### Suggested MVP Scope

- **MVP**: Phase 1 + Phase 2 + Phase 3 (User Story 1 only)
- **Why**: This is the smallest slice that proves protocol-compliant ROS to WebSocket bridging with configurable outbound encoding.

---

## Notes

- Every task follows the required checklist format: checkbox, Task ID, optional [P], optional story label, and exact file path.
- Tests are intentionally included because both the specification and constitution require them.
- spec.md, plan.md, and this task list are aligned on the constitution performance baseline and implementation quality gates.
- Compiler warning flags, ament_cppcheck, ament_cpplint, throughput benchmarks, and explicit leak tooling are called out directly in task text so constitution quality gates are traceable.
- Coverage reporting/enforcement and CI-based performance regression tracking are called out directly in task text so constitution quality gates are traceable.

- Tests must be written and observed failing before implementation.
- Shared data structures should be added before behavior built on top of them.
- Protocol handling should precede edge-case cleanup work.
- Story validation should happen before moving to the next delivery increment.
