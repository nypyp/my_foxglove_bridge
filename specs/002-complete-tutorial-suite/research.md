# Research: Complete Tutorial Suite

**Date**: 2026-03-16  
**Feature**: `002-complete-tutorial-suite`

## Decision 1: Keep one canonical tutorial path (`00` through `06`) and mark legacy files as non-canonical

**Decision**: Treat `docs/tutorial/00_index.md` and chapters `01_server_foundation.md` through `06_validation_and_troubleshooting.md` as the only official path; keep legacy chapter files as references with explicit redirect guidance.

**Rationale**:
- The feature spec requires a single consistent path and reduced learner confusion.
- Repository analysis found two parallel tutorial tracks with overlapping numbering and divergent depth.
- Canonical-path-first navigation allows incremental cleanup without deleting historical content.

**Alternatives considered**:
- Delete all legacy tutorials immediately: rejected because legacy files still contain useful deep-dive material and may be externally linked.
- Keep both tracks equally official: rejected because it violates the requirement for one canonical sequence.

## Decision 2: Standardize chapter structure around learner outcomes and verification checkpoints

**Decision**: Use a consistent chapter contract: goal, prerequisites, estimated time, step-by-step commands, expected outcomes, troubleshooting section, and chapter-level verification checklist.

**Rationale**:
- Existing complete chapters in repository use a repeatable staged format with explicit acceptance checks.
- External tutorial-writing guidance emphasizes progressive disclosure and task-oriented sections.
- A fixed structure makes quality review and future maintenance faster.

**Alternatives considered**:
- Free-form chapter writing: rejected due to uneven quality and difficult validation.
- Pure narrative docs without command checkpoints: rejected because feature success criteria require reproducible walkthroughs.

## Decision 3: Record reproducibility evidence as explicit run records rather than prose claims

**Decision**: Document three clean walkthrough attempts with environment summary, commands executed, outcomes, timing, and observed issues.

**Rationale**:
- The feature requires a 3/3 reproducibility outcome.
- Structured run records enable objective review and simplify troubleshooting updates.
- Existing quickstart style in `specs/001-foxglove-bridge-demo/quickstart.md` already models command-first verification.

**Alternatives considered**:
- State “verified” without run details: rejected because unverifiable and weak for maintainers.
- Keep logs only in CI artifacts: rejected because user-facing tutorial evidence must be discoverable in docs.

## Decision 4: Use a troubleshooting matrix format in validation chapter

**Decision**: Add a matrix with columns: symptom, likely cause, detection check, recovery action, and prevention note.

**Rationale**:
- Existing docs include troubleshooting, but not in a unified searchable format.
- Matrix presentation supports fast diagnosis for first-time users.
- It maps directly to spec edge cases (startup failures, command/output drift, data-flow verification gaps).

**Alternatives considered**:
- Long narrative troubleshooting paragraphs: rejected due to low scanability.
- Split troubleshooting across all chapters only: rejected because validation phase needs a consolidated reference.

## Decision 5: Define tutorial timing metrics at chapter and full-run levels

**Decision**: Track estimated per-chapter duration and actual measured total duration per walkthrough run, targeting 2-4 hours end-to-end.

**Rationale**:
- Success criteria include measurable completion-time outcomes.
- Timing visibility helps maintain realistic expectations and quickly detect tutorial regressions.

**Alternatives considered**:
- No timing targets: rejected because success criteria would be non-measurable.
- Only total duration without per-chapter estimates: rejected because bottlenecks cannot be localized.

## Decision 6: Keep planning artifacts documentation-first; runtime behavior remains source of truth

**Decision**: Contracts and quickstart for this feature define documentation interface quality (chapter contract, run record schema, navigation contract), while runtime protocol/config contracts from Feature 001 remain normative for bridge behavior.

**Rationale**:
- This feature’s scope is tutorial completion and usability.
- Reusing established runtime contracts prevents duplicate or conflicting protocol definitions.

**Alternatives considered**:
- Re-specify runtime protocol details in Feature 002 contracts: rejected due to scope creep and drift risk.

## Unresolved Questions

None. All Technical Context unknowns are resolved for planning.
