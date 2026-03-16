# Data Model: Complete Tutorial Suite

**Date**: 2026-03-16  
**Feature**: `002-complete-tutorial-suite`

## Entity 1: TutorialChapter

**Purpose**: Represents one chapter in the canonical tutorial sequence.

| Field | Type | Required | Notes |
|------|------|----------|-------|
| `chapter_id` | string | Yes | Stable identifier such as `00`, `01`, `02`...`06`. |
| `title` | string | Yes | Reader-facing chapter title. |
| `path` | string | Yes | Repository path under `docs/tutorial/`. |
| `sequence_order` | integer | Yes | Canonical order in tutorial progression. |
| `goal` | string | Yes | Chapter-level learner outcome. |
| `prerequisites` | list<string> | Yes | Required setup before execution. |
| `estimated_minutes` | integer | Yes | Planned completion duration for chapter. |
| `verification_checkpoints` | list<string> | Yes | Observable checks used to validate completion. |
| `status` | enum(`draft`,`complete`,`validated`) | Yes | Lifecycle state for documentation readiness. |

**Validation rules**:
- Chapter path must be unique in canonical set.
- Sequence order must be contiguous for official path.
- `complete` requires non-empty goal, steps, expected outcomes, and troubleshooting guidance.

## Entity 2: TutorialPathMap

**Purpose**: Defines canonical navigation and legacy mappings.

| Field | Type | Required | Notes |
|------|------|----------|-------|
| `canonical_index_path` | string | Yes | Path to tutorial index document. |
| `canonical_chapters` | list<string> | Yes | Ordered list of canonical chapter paths. |
| `legacy_to_canonical_map` | map<string,string> | Yes | Mapping from legacy file paths to canonical targets. |
| `readme_entry_points` | list<string> | Yes | README paths/anchors that expose tutorial start points. |

**Validation rules**:
- Every legacy tutorial file must either map to a canonical chapter or be explicitly marked informational-only.
- Canonical index links must match canonical chapter list exactly.

## Entity 3: ValidationRunRecord

**Purpose**: Evidence record for one clean tutorial walkthrough attempt.

| Field | Type | Required | Notes |
|------|------|----------|-------|
| `run_id` | string | Yes | Unique run label (e.g., `run-1`, `run-2`, `run-3`). |
| `environment_summary` | string | Yes | OS, ROS distro, and key setup context. |
| `started_at` | timestamp | Yes | Run start time. |
| `completed_at` | timestamp | Yes | Run end time. |
| `total_duration_minutes` | integer | Yes | End-to-end elapsed time. |
| `chapter_results` | list<ChapterRunResult> | Yes | Per-chapter pass/fail/timing data. |
| `overall_status` | enum(`pass`,`fail`) | Yes | Run-level final result. |
| `issues_found` | list<string> | No | Observed issues requiring doc updates. |
| `fixes_applied` | list<string> | No | Corrections made after the run. |

## Entity 4: ChapterRunResult

**Purpose**: Per-chapter execution outcome inside a validation run.

| Field | Type | Required | Notes |
|------|------|----------|-------|
| `chapter_id` | string | Yes | FK to `TutorialChapter.chapter_id`. |
| `duration_minutes` | integer | Yes | Observed chapter completion time. |
| `status` | enum(`pass`,`fail`) | Yes | Chapter outcome in this run. |
| `evidence` | list<string> | Yes | Key command outputs or observations proving status. |
| `notes` | string | No | Clarifications or caveats. |

## Entity 5: TroubleshootingEntry

**Purpose**: Standardized issue-resolution item used in validation/troubleshooting chapter.

| Field | Type | Required | Notes |
|------|------|----------|-------|
| `symptom` | string | Yes | User-visible failure or confusing behavior. |
| `likely_cause` | string | Yes | Most probable root cause. |
| `detection_check` | string | Yes | Concrete way to verify cause. |
| `recovery_action` | string | Yes | Exact remediation steps. |
| `prevention_note` | string | No | Guidance to avoid recurrence. |
| `affected_chapters` | list<string> | Yes | Chapter IDs impacted by this issue. |

## Aggregate Relationships

- `TutorialPathMap` governs the ordering and mapping of all `TutorialChapter` records.
- `ValidationRunRecord` contains many `ChapterRunResult` records.
- `ChapterRunResult.chapter_id` references `TutorialChapter.chapter_id`.
- `TroubleshootingEntry` links to one or more `TutorialChapter` records via `affected_chapters`.

## Lifecycle Overview

1. Define canonical path (`TutorialPathMap`) and chapter contract (`TutorialChapter`).
2. Complete chapter content until status reaches `complete`.
3. Execute clean walkthroughs and store evidence as `ValidationRunRecord` entries.
4. Promote chapter status to `validated` when run records consistently pass.
5. Update `TroubleshootingEntry` matrix from observed failures and resolutions.
