## Why

Selected shape outlines did not respect Target Path while a path selection tool edited the focused shape. The outline regression bypassed normal Layers panel notifications.

## What Changes

- Honor Target Path for passive outlines while the focused editing overlay continues to follow Extras.
- Verify the overlay through real Layers panel selection, then exercise the visibility and saved path controls.

## Capabilities

### Modified Capabilities

- `tools/path-selection-tool`

## Impact

Canvas overlay presentation and the Path Selection Qt regression.
