## Why

Icon rail flyouts only expose a width grip. Users cannot reveal more rows without undocking the panel.

## What Changes

- Allow dragging the bottom edge vertically and the lower canvas-facing corner diagonally.
- Preserve side resizing, panel controls and the existing opening size policy.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column` adds lower edge and corner gestures to flyouts.

## Impact

PanelFlyout, its layout and Qt Test coverage in PR #2020 (#953). No session changes or dependencies.
