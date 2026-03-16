# my_foxglove_bridge

Tutorial-driven ROS 2 package for a Foxglove-compatible bridge demo.

## Current status

This baseline rebuild replaces the original placeholder `MyBridge` component with the planned
package layout:

- shared bridge library scaffolding
- `bridge_server` executable and launch entry point
- `ws_client` CLI scaffolding
- YAML configuration loading and validation
- tutorial, config, and test directory scaffolding

Current runtime coverage includes:

- ROS -> WebSocket channel discovery, subscribe/unsubscribe, and outbound frame fan-out
- WebSocket -> ROS advertise/publish/unadvertise flow with cdr/json payload handling
- reference `ws_client` command flow for subscribe, advertise, publish, and scripted demos

## Tutorials

Start with the official tutorial index:

- [`docs/tutorial/v2/00_index.md`](../../docs/tutorial/v2/00_index.md)

Intended audience:

- ROS 2 developers who want to understand and operate this bridge end-to-end
- Maintainers validating documentation reproducibility and troubleshooting coverage
