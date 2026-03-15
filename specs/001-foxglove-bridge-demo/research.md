# Research: Foxglove Bridge Demo Project

**Date**: 2026-03-15  
**Feature**: `001-foxglove-bridge-demo`

## Decision 1: Keep the implementation inside the existing `src/my_foxglove_bridge` ROS 2 package

**Decision**: Rework the existing `src/my_foxglove_bridge` package instead of creating a new package or moving code into `docs/` or another subtree.

**Rationale**:
- The package already exists in the workspace and is the natural implementation target.
- Reusing it keeps `colcon build --packages-select my_foxglove_bridge` simple and matches the current repository layout.
- It avoids duplicating package metadata and reduces churn in the workspace.

**Alternatives considered**:
- Create a second package dedicated to the tutorial: rejected because the feature is about a concrete bridge package, not an abstract tutorial scaffold.
- Put all artifacts under repository root only: rejected because ROS 2 build metadata belongs with the package.

## Decision 2: Treat the official Foxglove WebSocket protocol as normative and the workspace upstream bridge as the compatibility oracle

**Decision**: Use the official Foxglove WebSocket protocol as the normative interface contract, and use `src/foxglove_bridge` in this workspace (package version `3.2.4`) together with SDK version `0.19.0` as the behavioral reference for parity checks.

**Rationale**:
- The spec requires official protocol semantics and compatibility with upstream `foxglove_bridge`.
- The workspace already contains a concrete upstream implementation, which is a stable local oracle for contract and regression tests.
- Using a local oracle avoids ambiguous interpretation of “supported topic types” during later task generation.

**Alternatives considered**:
- Define a custom simplified protocol for the demo: rejected because the spec forbids custom frame variants.
- Use only the written feature spec as protocol guidance: rejected because protocol semantics must come from the official protocol, not a paraphrase.

## Decision 3: Use generic ROS 2 pub/sub plus `rosx_introspection` for arbitrary message handling

**Decision**: Use `rclcpp::GenericSubscription` and `rclcpp::GenericPublisher` for transport, with `rosx_introspection` for schema-aware JSON/CDR conversion.

**Rationale**:
- The server must handle arbitrary topic types at runtime.
- Generic pub/sub is the ROS 2 mechanism intended for type-agnostic message transport.
- `rosx_introspection` is already used by upstream `foxglove_bridge`, improving parity chances.

**Alternatives considered**:
- Generate code per known message type: rejected because it would not satisfy arbitrary-topic support.
- Use only serialized CDR without introspection: rejected because JSON client publish is a required scenario.

## Decision 4: Keep outbound encoding selection global for v1

**Decision**: Support one startup-selected outbound encoding mode (`cdr` or `json`) for ROS->WebSocket data in v1, while keeping WebSocket->ROS handling compatible with protocol/upstream expectations.

**Rationale**:
- The spec says the concrete encoding is defined in the startup configuration file.
- A global mode keeps the tutorial easier to follow and reduces branching in early implementation phases.
- It still satisfies the core requirement and leaves room for future per-topic overrides if the spec expands later.

**Alternatives considered**:
- Per-topic encoding overrides in v1: rejected because they add complexity not required by the spec.
- CDR-only transport: rejected because JSON output is a stated feature.

## Decision 5: Fail fast on invalid explicit configuration

**Decision**: Omitted optional configuration fields use defaults, but invalid explicit values (bad encoding, invalid port, malformed YAML) are fatal startup errors.

**Rationale**:
- The constitution forbids silent failures and requires predictable error handling.
- Failing fast on invalid explicit input is safer than silently clamping or mutating user intent.
- This also creates crisp acceptance tests for configuration edge cases.

**Alternatives considered**:
- Clamp values into valid ranges: rejected because it can hide mistakes and make debugging harder.
- Ignore invalid fields and continue: rejected because it violates explicit-error expectations.

## Decision 6: Use polling-based topic discovery with bounded cadence

**Decision**: Discover ROS topics by periodically polling the graph and reconciling bridge channels.

**Rationale**:
- Dynamic arbitrary-topic support requires a runtime discovery mechanism.
- Polling is deterministic and easy to explain in a tutorial.
- A bounded interval keeps implementation simple while allowing later optimization.

**Alternatives considered**:
- Manual topic registration only: rejected because it conflicts with dynamic subscription support.
- Complex event-driven graph monitoring: rejected for v1 because it increases design complexity without a clear learning benefit.

## Decision 7: Make testing part of the architecture, not a polish step

**Decision**: Regenerated tasks must create failing unit/contract/integration tests before implementation for each public surface and each protocol flow.

**Rationale**:
- The constitution requires test-first development and tests for every public method.
- Protocol conformance and upstream parity are central product requirements, so they cannot be deferred to “polish”.
- Early tests reduce the risk of late architectural rework.

**Alternatives considered**:
- Add tests after implementation: rejected because it conflicts with the constitution.
- Test only end-to-end: rejected because it would leave conversion and validation behavior under-specified.

## Decision 8: Keep tutorials at repository level and align them to deliverable phases

**Decision**: Put tutorial chapters under `docs/tutorial/` at repository root and align them to six implementation phases plus an index.

**Rationale**:
- The feature explicitly requires docs under `docs/`.
- Repository-level docs are visible without installing the package and are easier to browse as a learning resource.
- Separating docs from package install artifacts keeps the ROS package focused on buildable code.

**Alternatives considered**:
- Store tutorials under the package directory only: rejected because it drifts from the stated requirement.
- Generate tutorials only after implementation: rejected because the project itself is a staged tutorial deliverable.

## Decision 9: Plan against constitution performance targets, not weaker draft values

**Decision**: Use `<10 ms` p95 ROS->WebSocket latency and `>=50` concurrent clients as design targets, even though the draft spec success criteria currently say `<50 ms` and `10` clients.

**Rationale**:
- The constitution is the non-negotiable authority.
- Planning to weaker targets would create invalid tasks and misleading acceptance criteria.
- Regenerating tasks from constitution-aligned targets is less risky than relaxing performance during implementation.

**Alternatives considered**:
- Preserve weaker draft spec values in the plan: rejected because that would institutionalize a constitution violation.
- Amend the constitution inside planning: rejected because constitution changes are out of scope for this command.

## Unresolved Questions

None. All previously ambiguous technical choices needed for Phase 1 artifacts are resolved for planning purposes.
