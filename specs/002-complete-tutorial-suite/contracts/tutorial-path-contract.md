# Interface Contract: Tutorial Path and Navigation

**Date**: 2026-03-16  
**Feature**: `002-complete-tutorial-suite`

## Purpose

Define the user-facing navigation contract for tutorial discovery, canonical ordering, and legacy-file handling.

## Canonical Entry Points

- Primary entry: `docs/tutorial/00_index.md`
- Secondary entry: `src/my_foxglove_bridge/README.md` tutorial section

## Canonical Chapter Set

The official sequence MUST include exactly:

1. `docs/tutorial/01_server_foundation.md`
2. `docs/tutorial/02_ros_to_websocket.md`
3. `docs/tutorial/03_message_encoding_and_config.md`
4. `docs/tutorial/04_websocket_to_ros.md`
5. `docs/tutorial/05_reference_client.md`
6. `docs/tutorial/06_validation_and_troubleshooting.md`

## Navigation Rules

1. `00_index.md` MUST list all canonical chapters in execution order.
2. Each canonical chapter MUST include a next-step link (except final chapter).
3. README MUST link to `00_index.md` as the official start.
4. Legacy tutorial files MUST contain an explicit canonical redirect notice or explicit “legacy reference” marker.

## Compatibility Rules for Legacy Files

- Existing legacy files may remain in repository.
- Legacy files must not present themselves as the default official path.
- Legacy-to-canonical mapping must be documented in the validation chapter or index notes.

## Acceptance Checks

- A new reader can reach canonical index from README in one step.
- A reader opening any legacy file can identify canonical path in one step.
- Broken chapter links in canonical path are considered contract failures.
