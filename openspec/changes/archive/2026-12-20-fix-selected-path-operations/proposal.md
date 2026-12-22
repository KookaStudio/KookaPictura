## Why

Selecting more than one shape layer suppresses its canvas outline. Path Selection's overlap actions only store the next drawing operation, so they leave existing components unchanged.

## What Changes

Show the outlines of the selected visible shape layers and let Path Selection apply its four overlap actions to components of the focused path.

## Capabilities

### Modified Capabilities

- `tools/path-selection-tool` gains multi-layer outline display and undoable overlap commands on existing geometry.

## Impact

Canvas overlay routing, path selection, the shared vector overlay engine, and Qt regression coverage.
