# Implementation Plan: Foxglove Bridge Demo Project

**Branch**: `001-foxglove-bridge-demo` | **Date**: 2026-03-15 | **Spec**: [spec.md](./spec.md)
**Input**: Feature specification from `/specs/001-foxglove-bridge-demo/spec.md`

## Summary

Build a tutorial-driven ROS 2 package that demonstrates a bidirectional Foxglove-compatible bridge in the existing `src/my_foxglove_bridge` package. The implementation will expose a WebSocket server that bridges arbitrary ROS 2 topics to WebSocket clients using a startup-selected outbound encoding (`cdr` or `json`), accept client-published messages and convert them back into ROS messages, and ship a standalone websocketpp-based reference client. The workspace copy of upstream `src/foxglove_bridge` is the compatibility oracle, while the official Foxglove WebSocket protocol remains the normative protocol source.

## Technical Context

**Language/Version**: C++17, ROS 2 Humble or later  
**Primary Dependencies**: `rclcpp`, `rclcpp_components`, Foxglove C++ SDK 0.19.0, `rosx_introspection`, `yaml-cpp`, `websocketpp`, `ament_cmake_gtest`, `launch_testing`  
**Storage**: N/A (streaming bridge; configuration via YAML file only)  
**Testing**: `ament_cmake_gtest` for unit tests, `launch_testing` for integration tests, protocol/compatibility contract tests executed from `colcon test`, line-coverage reporting with an enforced >=80% gate, and automated benchmark regression checks for performance-sensitive paths  
**Target Platform**: Linux (Ubuntu 22.04+) in a ROS 2 Humble-or-later workspace  
**Project Type**: Single ROS 2 package with one reusable bridge library and two executables (`bridge_server`, `ws_client`)  
**Performance Goals**: <10 ms p95 ROS->WebSocket latency under normal local load, >=1000 messages/s per channel, >=50 concurrent WebSocket clients, stable one-hour run without leaks  
**Constraints**: Must use official Foxglove protocol semantics, must preserve upstream `foxglove_bridge` compatibility in the same runtime environment, must follow test-first development, must keep outbound encoding configurable at startup, must document each tutorial phase under `docs/tutorial/`  
**Scale/Scope**: Educational demo project for a single ROS 2 workspace, moderate topic counts (<100 active topics), one bridge server instance, one or more reference/manual clients

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

### Initial Gate Review

| Principle | Status | Plan Response |
|-----------|--------|---------------|
| I. Code Style Consistency | ✅ PASS | Plan uses `ament_clang_format`, `ament_clang_tidy`, 2-space indentation, and public API documentation requirements. |
| II. Testing Standards | ✅ PASS | Design assumes test-first sequencing, unit tests for every public method, `launch_testing` integration tests, and >=80% line coverage. |
| III. Consistent User Experience | ✅ PASS | Errors are explicit and logged with `RCLCPP_*`; config values have defaults only when omitted, not when invalid. |
| IV. Performance Requirements | ✅ PASS | Plan, spec, and tasks align on the constitution targets of `<10 ms` p95 latency, `>=1000 messages/s per channel`, and `>=50` concurrent clients. |

### Planning Gate Notes

- The specification and task artifacts have been synchronized to the constitution-aligned performance and quality-gate baseline.
- The current `tasks.md` reflects test-first sequencing, explicit coverage reporting, and automated performance-regression quality gates for implementation readiness.
- Edge-case handling, logging statistics, and tutorial validation expectations are now encoded as explicit requirements rather than open questions.

**Gate Result**: ✅ PASS FOR PLANNING  
**Implementation Readiness Condition**: Artifacts are aligned; implementation can proceed using the current `tasks.md`.

## Project Structure

### Documentation (this feature)

```text
specs/001-foxglove-bridge-demo/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── contracts/
│   ├── configuration-schema.md
│   └── websocket-protocol.md
└── tasks.md
```

### Source Code (repository root)

```text
docs/
└── tutorial/
    ├── 00_index.md
    ├── 01_server_foundation.md
    ├── 02_ros_to_websocket.md
    ├── 03_message_encoding_and_config.md
    ├── 04_websocket_to_ros.md
    ├── 05_reference_client.md
    └── 06_validation_and_troubleshooting.md

src/my_foxglove_bridge/
├── README.md
├── CMakeLists.txt
├── package.xml
├── config/
│   └── bridge_config.yaml
├── include/my_foxglove_bridge/
│   ├── bridge_config.hpp
│   ├── bridge_server.hpp
│   ├── protocol_adapter.hpp
│   ├── ros_message_codec.hpp
│   ├── ros_type_support_cache.hpp
│   └── client/
│       └── ws_client.hpp
├── launch/
│   └── bridge.launch.py
├── src/
│   ├── bridge_config.cpp
│   ├── bridge_server.cpp
│   ├── bridge_server_main.cpp
│   ├── protocol_adapter.cpp
│   ├── ros_message_codec.cpp
│   ├── ros_type_support_cache.cpp
│   └── client/
│       ├── ws_client.cpp
│       └── ws_client_main.cpp
└── test/
    ├── contract/
    ├── integration/
    └── unit/
```

**Structure Decision**: Keep implementation inside the existing `src/my_foxglove_bridge` ROS 2 package, because that package already exists in the workspace and is the correct place to replace the current placeholder component. Keep tutorial documentation in the repository-level `docs/tutorial/` directory to match the feature requirement and avoid mixing learning material with package installation artifacts.

## Phase 0: Research Outcomes

See [research.md](./research.md) for detailed decisions. The main outcomes are:

1. Use the official Foxglove WebSocket protocol as the normative protocol source and workspace `src/foxglove_bridge` (package version 3.2.4, SDK 0.19.0) as the compatibility oracle.
2. Use `rclcpp::GenericSubscription` / `rclcpp::GenericPublisher` with `rosx_introspection` for arbitrary-type bridging.
3. Limit v1 outbound encoding selection to a startup-wide `cdr`/`json` mode to stay aligned with the spec while keeping inbound compatibility behavior protocol-compliant.
4. Treat invalid explicit configuration values as startup errors instead of silently clamping or falling back.
5. Design tests and benchmarks before implementation work, not afterward.

## Phase 1: Design Artifacts

### Data Model

See [data-model.md](./data-model.md) for the runtime entities, validation rules, and lifecycle transitions.

### Contracts

See [contracts/](./contracts/) for:

- WebSocket protocol conformance profile and compatibility contract
- YAML configuration schema and validation/failure behavior

### Quickstart

See [quickstart.md](./quickstart.md) for:

- Dependency installation and build steps
- Local smoke-test flow for ROS->WebSocket and WebSocket->ROS
- Test and validation commands

## Post-Design Constitution Re-Check

| Principle | Status | Evidence |
|-----------|--------|----------|
| I. Code Style Consistency | ✅ PASS | File layout and build tooling reserve space for `ament_clang_format`, `ament_clang_tidy`, and doxygen-documented public headers. |
| II. Testing Standards | ✅ PASS | Design includes unit, integration, contract, benchmark, leak-test, and line-coverage enforcement surfaces, and the current tasks enforce test-first sequencing. |
| III. Consistent User Experience | ✅ PASS | Config contract defines explicit validation failures, predictable logging levels, and stable documented CLI/config surfaces. |
| IV. Performance Requirements | ✅ PASS | Design includes queue limits, benchmark targets, compatibility checks, a 50-client / <10 ms acceptance baseline, and automated regression tracking for benchmarked paths. |

**Post-Design Gate Result**: ✅ PASS

## Complexity Tracking

No constitution violations require justification in this plan. The planning artifacts are synchronized on protocol compliance, performance targets, and explicit quality gates.
