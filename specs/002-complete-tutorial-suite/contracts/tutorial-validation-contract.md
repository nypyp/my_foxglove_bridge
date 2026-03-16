# Interface Contract: Tutorial Validation Evidence

**Date**: 2026-03-16  
**Feature**: `002-complete-tutorial-suite`

## Purpose

Define required evidence format and acceptance rules for tutorial reproducibility and troubleshooting quality.

## Validation Run Requirements

1. At least three clean walkthrough runs MUST be documented.
2. Each run MUST include:
   - environment summary
   - commands executed (or direct reference to exact command set)
   - per-chapter pass/fail results
   - total duration
   - final run status
3. The combined evidence MUST demonstrate a 3/3 successful completion outcome.

## Timing Requirements

- Each run MUST record total completion time.
- Validation docs MUST include chapter-level estimated durations.
- End-to-end target window is 2-4 hours for clean walkthroughs.

## Troubleshooting Matrix Requirements

Validation/troubleshooting chapter MUST contain a matrix with at least:

- `Symptom`
- `Likely Cause`
- `Detection Check`
- `Recovery Action`
- `Affected Chapter(s)`

The matrix MUST cover, at minimum:

1. Startup/configuration failures
2. Command-output mismatches
3. ROS-to-WebSocket flow verification failures
4. WebSocket-to-ROS flow verification failures
5. Reference-client script/command misuse

## Evidence Quality Rules

- Claims without observable evidence are non-compliant.
- Evidence must be understandable by maintainers who did not author the docs.
- Contradictions between quickstart and tutorial chapter outcomes are contract violations.

## Acceptance Checks

- Reviewer can trace each validation claim to a documented run record.
- Reviewer can use troubleshooting matrix to recover from representative failures.
- Tutorial validation section remains consistent with current quickstart guidance.
