# Proposal

## Why

On X11 the effect drag banner was drawn into the mouse cursor, which made the
cursor several times larger than a 64 by 64 pixel hardware cursor. X.Org then
falls back to its software cursor. During testing of #692 the X server crashed
in its cursor update code and took the desktop session with it. The large
cursor is the suspected trigger, not a proven one.

## What Changes

- The banner is its own small click-through window that follows the pointer.
- The drag uses the platform's normal drag cursors.
- The banner still switches between `Move` and `Copy` with `Alt`.
- Wayland and macOS keep the drag pixmap banner.

## Capabilities

### Modified Capabilities

- `ui/layers-panel`: Effect row drag feedback no longer uses the mouse cursor.

## Impact

`panels/layers_panel_model.h` (drag setup), `panels/layers_panel_effects.cpp`
(`showEffectDragBanner` replaces `effectDragCursor`), the test seam and
`tst_layers_effect_drag`.
