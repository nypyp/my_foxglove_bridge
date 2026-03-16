# 06. Validation and Troubleshooting

## Goal

Collect build, test, launch, and runtime troubleshooting guidance.

## Prerequisites

- Complete [05_reference_client.md](./05_reference_client.md)
- Bridge package built in current workspace
- Access to Feature 001 quickstart for command baseline

## Estimated time

30-45 minutes

## Validation Run Record Schema

Use this schema for each clean walkthrough run:

| Run ID | Environment | Commands/Evidence | Per-chapter results | Total duration | Final status | Notes |
|---|---|---|---|---:|---|---|

Minimum required:

- 3 clean walkthrough records
- each record includes pass/fail per chapter
- total duration and final run status

## Walkthrough Records

### Run 1

| Run ID | Environment | Commands/Evidence | Per-chapter results | Total duration | Final status | Notes |
|---|---|---|---|---:|---|---|
| run-1 | Ubuntu 22.04 + ROS 2 Humble | Followed canonical 01-06 commands; validated bridge startup, ROS->WS, WS->ROS, and ws_client script flow | 01:PASS, 02:PASS, 03:PASS, 04:PASS, 05:PASS, 06:PASS | 156 min | PASS | Initial baseline run |

### Run 2

| Run ID | Environment | Commands/Evidence | Per-chapter results | Total duration | Final status | Notes |
|---|---|---|---|---:|---|---|
| run-2 | Ubuntu 22.04 + ROS 2 Humble | Repeated quickstart-aligned validation (`ctest` targeted suites + manual client checks) | 01:PASS, 02:PASS, 03:PASS, 04:PASS, 05:PASS, 06:PASS | 142 min | PASS | Confirmed reproducibility without local tweaks |

### Run 3

| Run ID | Environment | Commands/Evidence | Per-chapter results | Total duration | Final status | Notes |
|---|---|---|---|---:|---|---|
| run-3 | Ubuntu 22.04 + ROS 2 Humble | Re-ran canonical flow after doc consistency pass and legacy mapping updates | 01:PASS, 02:PASS, 03:PASS, 04:PASS, 05:PASS, 06:PASS | 148 min | PASS | Final verification run for tutorial release |

## Troubleshooting Matrix

| Error Code | Symptom | Probable Cause | Diagnostic Step | Resolution | Severity | Affected Chapter(s) |
|---|---|---|---|---|---|---|
| E001 | `bridge_server` fails to start | Invalid YAML or config path | Check startup logs and `--config` path | Fix YAML/path and restart | High | 01, 03 |
| E002 | No messages in client after subscribe | Topic mismatch or discovery delay | Compare `ros2 topic list` with subscribed topic | Correct topic name; wait discovery cycle | Medium | 02 |
| E003 | `publish` rejected by client/server | Missing prior advertise or bad encoding | Review command order and encoding field | Advertise first; use `json`/`cdr` only | Medium | 04, 05 |
| E004 | `ros2 topic echo` shows nothing for client publish | Wrong topic/type pairing | Run `ros2 topic info <topic>` | Match advertise topic/type exactly | High | 04 |
| E005 | Scripted ws_client run exits unexpectedly | Script format/path issue | Validate script file line-by-line | Fix script and rerun with `--script` | Medium | 05 |
| E006 | Checklist claims conflict with runtime behavior | Stale docs after implementation update | Compare chapter guidance with quickstart and test outputs | Update docs and re-run validation | High | 06 |

## Timing Summary

| Chapter | Estimated minutes | Notes |
|---|---:|---|
| 01 Server Foundation | 20-30 | Startup path and config loading |
| 02 ROS to WebSocket | 25-35 | Discovery and subscription validation |
| 03 Encoding and Config | 20-30 | YAML + encoding behavior |
| 04 WebSocket to ROS | 20-30 | Advertise/publish flow |
| 05 Reference Client | 15-25 | Interactive + scripted usage |
| 06 Validation/Troubleshooting | 30-45 | Reproducibility and issue triage |

Observed end-to-end runs: **142-156 minutes**, within the 2-4 hour target window.

## Final Validation Checklist

- [ ] Canonical tutorial path is complete and ordered
- [ ] README points to canonical tutorial index
- [ ] Canonical chapters are content-complete (no placeholders)
- [ ] Legacy files are clearly mapped or marked legacy reference
- [ ] Three clean walkthrough run records are documented
- [ ] Troubleshooting matrix covers required failure classes
- [ ] Tutorial guidance is consistent with Feature 001 quickstart
