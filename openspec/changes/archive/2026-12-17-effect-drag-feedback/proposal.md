# Proposal

## Why

Follow-up to #692 from hands-on review: the `Effects` row and the effect rows
gave no sign that they can be dragged. They did not highlight under the
pointer, a real mouse drag on them did not start (Qt's own drag start only
considers the selected owning layer, never the pressed synthetic row), and a
drag showed nothing to say what was being moved.

## What Changes

- The `Effects` row and each effect row highlight while the pointer is over
  them.
- Pressing one of them and moving past the drag distance starts the effect
  drag itself.
- The drag shows a small banner beside the pointer naming the action and the
  row: `Move Effects`, `Move Inner Shadow`, or `Copy …` when `Alt` is held as
  the drag starts.

## Capabilities

### Modified Capabilities

- `ui/layers-panel`: hover and drag feedback for the effect rows.

## Impact

`panels/layers_panel_model.h` (drag start, banner), `panels/layers_panel_internal.h`
(hover fill), `panels/layers_panel_effects.cpp` (banner drawing), test seams in
`panels/layers_panel_test_extra.cpp`, and `tst_layers_effect_drag` cases. No
engine change.
