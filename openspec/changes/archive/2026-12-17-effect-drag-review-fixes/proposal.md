# Proposal

## Why

Review of #1889 found that the hover check and the drop could disagree, that
the drop outline could frame an effect row instead of the receiving layer, and
that the banner requirement did not allow for Wayland and macOS.

## What Changes

- A copy that would leave the target unchanged is refused while hovering too.
- The drop outline frames the owning layer's row.
- The banner requirement states where the banner is a window and where it is
  the drag image.

## Capabilities

### Modified Capabilities

- `ui/layers-panel`: Dragging layer effects between layers; Effect row drag feedback.

## Impact

`layer_style_drag.rs` and its tests, `panels/layers_panel_model.h`, the test
seams and `tst_layers_effect_drag`.
