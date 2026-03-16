# Tasks: Complete Tutorial Suite

**Input**: Design documents from `/specs/002-complete-tutorial-suite/`
**Prerequisites**: plan.md (required), spec.md (required for user stories), research.md, data-model.md, contracts/, quickstart.md

**Tests**: Tests are optional for this documentation feature. Validation is executed through walkthrough evidence, checklist verification, and cross-link consistency checks.

**Organization**: Tasks are grouped by user story to enable independent implementation and validation of each story.

## Format: `[ID] [P?] [Story] Description`

- **[P]**: Can run in parallel (different files, no dependencies)
- **[Story]**: Which user story this task belongs to (e.g., US1, US2, US3)
- Include exact file paths in descriptions

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Prepare shared documentation scaffolding and review baselines before story work.

- [X] T001 Create tutorial implementation checklist scaffold in `specs/002-complete-tutorial-suite/checklists/tutorial-implementation.md`
- [X] T002 Inventory canonical and legacy tutorial files with current status in `specs/002-complete-tutorial-suite/research.md`
- [X] T003 [P] Capture canonical chapter contract template snippet for reuse in `specs/002-complete-tutorial-suite/contracts/tutorial-path-contract.md`

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Establish navigation and consistency foundations required by all user stories.

**⚠️ CRITICAL**: No user story work can begin until this phase is complete.

- [X] T004 Update canonical tutorial overview and ordering notes in `docs/tutorial/v2/00_index.md`
- [X] T005 Add canonical tutorial entry section and audience guidance in `src/my_foxglove_bridge/README.md`
- [X] T006 Define canonical-to-legacy mapping table in `docs/tutorial/v2/00_index.md`
- [X] T007 [P] Add chapter completeness validation checklist criteria in `docs/tutorial/v2/06_validation_and_troubleshooting.md`

**Checkpoint**: Canonical path discovery and cross-file navigation baseline are in place.

---

## Phase 3: User Story 1 - Finish Core Tutorial Chapters (Priority: P1) 🎯 MVP

**Goal**: Deliver complete, actionable canonical chapters (`01`–`06`) with consistent structure and observable outcomes.

**Independent Test**: A first-time learner follows `docs/tutorial/v2/00_index.md` through `docs/tutorial/v2/06_validation_and_troubleshooting.md` and can execute all documented chapter outcomes without needing external notes.

### Implementation for User Story 1

- [X] T008 [US1] Rewrite chapter content with full structure in `docs/tutorial/v2/01_server_foundation.md`
- [X] T009 [US1] Rewrite chapter content with runtime-aligned flow in `docs/tutorial/v2/02_ros_to_websocket.md`
- [X] T010 [US1] Rewrite chapter content for configuration and encoding decisions in `docs/tutorial/v2/03_message_encoding_and_config.md`
- [X] T011 [P] [US1] Expand chapter verification and prerequisites sections in `docs/tutorial/v2/04_websocket_to_ros.md`
- [X] T012 [P] [US1] Expand chapter verification and scripted command flow in `docs/tutorial/v2/05_reference_client.md`
- [X] T013 [US1] Rewrite validation chapter skeleton into full chapter structure in `docs/tutorial/v2/06_validation_and_troubleshooting.md`
- [X] T014 [US1] Add next-step navigation links across canonical chapters in `docs/tutorial/v2/01_server_foundation.md`
- [X] T015 [US1] Add next-step navigation links across canonical chapters in `docs/tutorial/v2/02_ros_to_websocket.md`
- [X] T016 [US1] Add next-step navigation links across canonical chapters in `docs/tutorial/v2/03_message_encoding_and_config.md`
- [X] T017 [US1] Verify chapter-level checkpoints are observable and non-placeholder in `docs/tutorial/v2/01_server_foundation.md`

**Checkpoint**: Canonical chapters are complete and independently usable as an MVP documentation flow.

---

## Phase 4: User Story 2 - Validate Reproducibility Evidence (Priority: P2)

**Goal**: Provide objective, reviewer-verifiable evidence of tutorial reproducibility with timing and troubleshooting coverage.

**Independent Test**: A maintainer can inspect validation records and confirm at least three walkthrough attempts with outcomes, timing, and recovery details.

### Implementation for User Story 2

- [X] T018 [US2] Add validation run record schema section in `docs/tutorial/v2/06_validation_and_troubleshooting.md`
- [X] T019 [US2] Document walkthrough run record #1 with environment, evidence, and timing in `docs/tutorial/v2/06_validation_and_troubleshooting.md`
- [X] T020 [US2] Document walkthrough run record #2 with environment, evidence, and timing in `docs/tutorial/v2/06_validation_and_troubleshooting.md`
- [X] T021 [US2] Document walkthrough run record #3 with environment, evidence, and timing in `docs/tutorial/v2/06_validation_and_troubleshooting.md`
- [X] T022 [US2] Add troubleshooting matrix covering required failure classes in `docs/tutorial/v2/06_validation_and_troubleshooting.md`
- [X] T023 [P] [US2] Align reproducibility acceptance criteria and checklist with run-record format in `specs/002-complete-tutorial-suite/quickstart.md`
- [X] T024 [US2] Add tutorial timing summary and chapter-time expectations in `docs/tutorial/v2/06_validation_and_troubleshooting.md`

**Checkpoint**: Reproducibility evidence and troubleshooting matrix satisfy the validation contract.

---

## Phase 5: User Story 3 - Harmonize Legacy and Official Tutorial Tracks (Priority: P3)

**Goal**: Ensure users entering from legacy tutorial files are redirected clearly to the canonical sequence.

**Independent Test**: A reader opening any legacy tutorial file can identify canonical status and jump to the official chapter path in one step.

### Implementation for User Story 3

- [X] T025 [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/01_project_setup.md`
- [X] T026 [P] [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/02_websocket_server.md`
- [X] T027 [P] [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/03_topic_subscription.md`
- [X] T028 [P] [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/04_topic_publishing.md`
- [X] T029 [P] [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/05_dynamic_discovery.md`
- [X] T030 [P] [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/06_service_support.md`
- [X] T031 [P] [US3] Add legacy reference banner and canonical mapping note in `docs/tutorial/v1/07_parameters_advanced.md`
- [X] T032 [US3] Add consolidated legacy-to-canonical mapping appendix in `docs/tutorial/v2/00_index.md`
- [X] T033 [US3] Add README pointer for legacy readers and canonical path clarification in `src/my_foxglove_bridge/README.md`

**Checkpoint**: Legacy and canonical tracks are harmonized with explicit, low-friction navigation.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: Final consistency, acceptance validation, and documentation quality pass across all stories.

- [X] T034 [P] Run full tutorial cross-link consistency pass across `docs/tutorial/v2/00_index.md`
- [X] T035 [P] Validate canonical chapter contract compliance across `docs/tutorial/v2/01_server_foundation.md`
- [X] T036 Validate feature quickstart checklist against updated tutorial docs in `specs/002-complete-tutorial-suite/quickstart.md`
- [X] T037 Validate feature requirements checklist and update completion state in `specs/002-complete-tutorial-suite/checklists/requirements.md`
- [X] T038 Record final completion summary and MVP scope confirmation in `specs/002-complete-tutorial-suite/plan.md`

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies — can start immediately.
- **Foundational (Phase 2)**: Depends on Setup completion — blocks all user stories.
- **User Stories (Phase 3-5)**: Depend on Foundational completion.
  - Preferred sequence: US1 (P1) → US2 (P2) → US3 (P3)
  - US2 and US3 can overlap after US1 core chapter structures stabilize.
- **Polish (Phase 6)**: Depends on completion of all targeted user stories.

### User Story Dependencies

- **US1 (P1)**: Independent after foundational tasks; provides MVP value.
- **US2 (P2)**: Depends on US1 chapter completion because reproducibility evidence references canonical chapters.
- **US3 (P3)**: Depends on foundational canonical mapping; can proceed in parallel with late US2 updates if mappings are stable.

### Within Each User Story

- Complete core content updates before navigation/checkpoint refinements.
- Add evidence records before final troubleshooting/timing summary.
- Apply legacy banners to files in parallel, then finalize consolidated mapping.

### Parallel Opportunities

- Phase 1: `T003` parallel with `T001/T002`.
- Phase 2: `T007` can run in parallel with `T004-T006`.
- US1: `T011` and `T012` parallel; `T014-T016` follow content rewrites.
- US2: `T023` parallel with run-record authoring tasks.
- US3: `T026-T031` are parallelizable across distinct legacy files.
- Polish: `T034` and `T035` parallel.

---

## Parallel Example: User Story 3

```bash
# Execute legacy banner updates in parallel across independent files:
Task: "T026 Add mapping banner in docs/tutorial/v1/02_websocket_server.md"
Task: "T027 Add mapping banner in docs/tutorial/v1/03_topic_subscription.md"
Task: "T028 Add mapping banner in docs/tutorial/v1/04_topic_publishing.md"
Task: "T029 Add mapping banner in docs/tutorial/v1/05_dynamic_discovery.md"
Task: "T030 Add mapping banner in docs/tutorial/v1/06_service_support.md"
Task: "T031 Add mapping banner in docs/tutorial/v1/07_parameters_advanced.md"
```

---

## Implementation Strategy

### MVP First (User Story 1 Only)

1. Complete Phase 1: Setup
2. Complete Phase 2: Foundational
3. Complete Phase 3: User Story 1
4. Validate independent test for US1 from canonical index through chapter 06
5. Demo/share MVP tutorial path

### Incremental Delivery

1. Deliver US1 (complete canonical chapters)
2. Deliver US2 (reproducibility evidence + troubleshooting matrix)
3. Deliver US3 (legacy/canonical harmonization)
4. Execute Phase 6 polish and final checklist closure

### Parallel Team Strategy

1. Contributor A: canonical chapter rewrites (US1)
2. Contributor B: reproducibility evidence and validation matrix (US2)
3. Contributor C: legacy banner/mapping harmonization (US3)
4. Joint polish pass for links/checklists/final summary

---

## Notes

- Every task uses strict checklist format with task ID and explicit file path.
- `[P]` markers are only applied to tasks that can proceed independently in separate files.
- US1 is the recommended MVP scope.
- Run-record evidence in US2 must satisfy 3/3 success requirement from spec success criteria.
