# Proposal: selection-transform-box

## Why

Issue #1778 (reported during review): with a selection active, the Move tool's
`Show Transform Controls` box is hidden (`reaching-selection-transform-box`
only kept it for a feathered selection reaching the whole layer). Photoshop
CS6 shows the box with any selection, round what a transform would act on.

## What Changes

- With a selection, the box hugs the selected pixels the layer shows (what a
  handle gesture lifts), or the layer's content for a reaching selection.
- No box when no shown pixel is selected, or while a layer mask is the edit
  target under a selection.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/move-transform-controls`: "Transform controls box on the active
  layer" boxes the selected pixels.

## Impact

- `pictura-render`: `selected_content_bounds`.
- `pictura-app`: `controls_box_extents`, `session::lift_box`,
  `tool_transform.cpp`.
- Tests whose setup relied on the hidden box: `tst_transform_commands`
  (an undo may leave the idle box) and `tst_move_drag_documents` (a 4 × 4
  square's box puts a handle under every press, so that test turns the box off).
- No new dependencies.
