## Why

#953 needs deterministic coverage for panels. A tab move currently depends on
realizing a widget, pumping events and reading state back from a tab bar.

## What Changes

- Give the shell a plain layout model and exercise it with an applicationless Qt Test suite.
- Retire duplicate panel checks from the shell and reduce its budget.

## Capabilities

### New Capabilities
- `ui/panel-layout-model` governs layout, drop decisions and session data.

### Modified Capabilities

None.

## Impact

PanelHost, PanelColumn and PanelGroup consume the model. Widget styling,
content lifetimes and persisted keys stay unchanged.
