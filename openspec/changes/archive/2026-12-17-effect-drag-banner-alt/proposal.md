# Proposal

## Why

Review of #692: while dragging an effect, pressing `Alt` switches the drop to a
copy, but the banner kept reading `Move <effect>`. It should follow `Alt` and
read `Copy <effect>`.

## What Changes

- The banner becomes part of the drag cursor: one cursor reads `Move <name>`,
  another `Copy <name>`, and Qt swaps them as the drop action changes, so
  `Alt` switches the banner live.
- On Wayland and macOS, where the compositor owns the drag cursor, the banner
  stays the drag pixmap and keeps the wording it started with.

## Capabilities

### Modified Capabilities

- `ui/layers-panel`: Effect row drag feedback follows `Alt` live.

## Impact

`panels/layers_panel_model.h` (drag setup), `panels/layers_panel_effects.cpp`
(`effectDragCursor`), a test seam and one `tst_layers_effect_drag` case.
