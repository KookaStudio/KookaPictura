## Why

Reopening a panel in the last clicked group discards deliberate organization. Issue #928 now prioritizes each workspace's saved placement and factory homes.

## What Changes

- Preserve closed tab and group positions, rail presentation and floating geometry.
- Give supported Essentials panels explicit homes and use active input only for unassigned panels.
- Preserve other presets, customized layouts, dedicated footer and anchored flyouts.

## Capabilities

### Modified Capabilities

- `ui/panel-column` changes the reopening priority and first-run groups.
- `ui/workspaces` changes Essentials factory grouping.

## Impact

Qt panel host, group and column lifecycle, additive workspace JSON, Qt Test and coverage trackers. No new dependencies.
