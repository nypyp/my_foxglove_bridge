<!--
================================================================================
SYNC IMPACT REPORT
================================================================================
Version Change: 0.0.0 → 1.0.0
Type: MAJOR (New constitution created with core principles)

Modified Principles:
- N/A (Initial creation)

Added Sections:
- I. Code Style Consistency
- II. Testing Standards (NON-NEGOTIABLE)
- III. Consistent User Experience
- IV. Performance Requirements
- Development Workflow
- Governance

Removed Sections:
- N/A (Initial creation)

Templates Requiring Updates:
✅ .specify/templates/plan-template.md (aligned - Constitution Check section present)
✅ .specify/templates/spec-template.md (aligned - testing requirements present)
✅ .specify/templates/tasks-template.md (aligned - testing tasks present)
✅ .specify/templates/checklist-template.md (aligned - quality gates implied)
⚠ .opencode/command/*.md (no constitution-specific references to update)

Follow-up TODOs:
- TODO(RATIFICATION_DATE): Set to actual project adoption date when determined
- Monitor template compliance during first implementation cycle
================================================================================
-->

# My Foxglove Bridge Constitution

## Core Principles

### I. Code Style Consistency (NON-NEGOTIABLE)

All code MUST follow consistent style guidelines enforced by automated tools:

- **C++ Code**: Use `ament_clang_format` and `ament_clang_tidy` configurations.
  - Indentation: 2 spaces (no tabs)
  - Line length: 100 characters maximum
  - Brace style: Attach to opening statement
  - Namespace formatting: Compact with comment closing
- **Naming Conventions**:
  - Classes/Structs: `PascalCase` (e.g., `MyBridge`, `ChannelManager`)
  - Methods/Functions: `camelCase` (e.g., `subscribe()`, `rosMessageHandler()`)
  - Private members: `_camelCase` with leading underscore (e.g., `_subscriptions`)
  - Constants: `kPascalCase` or `UPPER_SNAKE_CASE`
  - Namespaces: `snake_case` matching package name
- **Header Organization**: Include guards use `PACKAGE_FILE_HPP_` pattern
- **Comments**: Use `//` for inline, `/* */` for multi-line documentation
- **Rationale**: Consistent style reduces cognitive load, enables automated review,
  and ensures any team member can navigate the codebase efficiently. Style violations
  MUST be fixed before PR approval.

### II. Testing Standards (NON-NEGOTIABLE)

No code is complete without corresponding tests. Testing is not optional:

- **Unit Tests**: Every public method MUST have unit tests using `ament_cmake_gtest`
- **Integration Tests**: ROS 2 node interactions MUST be tested with
  `launch_testing` frameworks
- **Test Coverage**: Minimum 80% line coverage for production code
- **Test-First Development**: Write failing test → implement → verify test passes
- **Test Naming**: `Test<ClassName>.<MethodName><Scenario>` pattern
- **CI Enforcement**: All tests MUST pass before merge; coverage reports generated
- **Test Isolation**: Each test MUST be independent; no shared state between tests
- **Mock External Dependencies**: Use ROS 2 testing utilities for isolation
- **Rationale**: Testing ensures reliability, enables refactoring, documents expected
  behavior, and catches regressions. Untested code is technical debt and will not
  be merged.

### III. Consistent User Experience

All interactions with the bridge MUST follow predictable patterns:

- **Logging**: Use ROS 2 `RCLCPP_*` macros consistently with appropriate levels
  - `INFO`: Major lifecycle events (initialization, connections)
  - `WARN`: Recoverable issues (QoS mismatches, timeouts)
  - `ERROR`: Failures requiring attention (connection failures, invalid messages)
  - `DEBUG`: Detailed diagnostics (message counts, timing)
- **Error Handling**: All errors MUST be logged and propagated appropriately;
  silent failures are prohibited
- **Configuration**: Parameters MUST have sensible defaults; all configurable
  options documented
- **API Stability**: Public interfaces (topics, services, parameters) follow
  semantic versioning; breaking changes require MAJOR version bump
- **Documentation**: Every public class and method MUST have doxygen comments
- **Rationale**: Consistency reduces surprise, improves debugging, and creates
  trust. Users should be able to predict system behavior from documented patterns.

### IV. Performance Requirements

The bridge MUST meet performance criteria for real-time ROS 2 applications:

- **Latency**: Message latency from ROS topic to WebSocket client MUST be <10ms
  (p95) under normal load
- **Throughput**: Support at least 1000 messages/second per channel without
  degradation
- **Memory Usage**: Stable memory footprint; no memory leaks detected by
  valgrind/ASan
- **Connection Handling**: Support minimum 50 concurrent WebSocket clients
- **CPU Efficiency**: Efficient callback groups; minimize thread contention
- **Profiling**: Performance-critical paths MUST be benchmarked; regressions
  tracked in CI
- **Resource Cleanup**: All resources (subscriptions, publishers, channels) MUST
  be properly released on destruction
- **Rationale**: The bridge is a real-time data pipeline. Performance issues
  directly impact robot control and visualization. Efficiency is a feature.

## Development Workflow

### Quality Gates (ALL must pass)

1. **Style Check**: `ament_clang_format` and `ament_clang_tidy` pass with zero warnings
2. **Build**: Clean build with `-Wall -Wextra -Wpedantic` without errors
3. **Tests**: All unit and integration tests pass; coverage ≥80%
4. **Static Analysis**: `ament_cppcheck` and `ament_cpplint` pass
5. **Memory Safety**: Valgrind/ASan runs show no leaks or errors
6. **Documentation**: All public APIs documented; README updated if user-facing

### Code Review Requirements

- All changes require PR review by at least one maintainer
- Reviewer MUST verify constitution compliance (automated + manual)
- Complex changes require design review before implementation
- Performance-sensitive changes require benchmarks

### Branch Strategy

- `main`: Production-ready code; protected branch
- Feature branches: `feature/<issue-id>-brief-description`
- PRs squash-merge to main with descriptive commit messages

## Governance

### Authority

This constitution supersedes all other development practices. When in conflict,
constitution principles take precedence.

### Amendment Process

1. Propose amendment via issue with rationale
2. Community discussion period (minimum 3 days)
3. Maintainer vote (simple majority)
4. Update version and date
5. Sync dependent templates

### Versioning

Versions follow semantic versioning:
- **MAJOR**: Principle removal or backward-incompatible redefinition
- **MINOR**: New principle added or materially expanded guidance
- **PATCH**: Clarifications, wording improvements, typo fixes

### Compliance Review

- Quarterly review of constitution compliance across codebase
- Template alignment verified with each constitution update
- Violations tracked as technical debt with remediation plans

---

**Version**: 1.0.0 | **Ratified**: TODO(RATIFICATION_DATE): Set to project adoption date | **Last Amended**: 2026-03-15
