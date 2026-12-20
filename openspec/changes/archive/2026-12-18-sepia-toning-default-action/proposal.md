## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has Vignette, Frame Channel, Wood Frame, Cast Shadow,
Water Reflection, Custom RGB to Grayscale, and Molten Lead, but the
Photoshop-style `Sepia Toning (layer)` action is still missing, along with
replay for Desaturate, Merge Visible with Duplicate, and a colorized
Hue/Saturation adjustment layer.

## What Changes

- Add `Sepia Toning (layer)` as the eighth action in the compiled-in
  `Default Actions` set, before Duplicate Layer.
- Represent its five steps as app-native commands with recorded parameters:
  Make snapshot, Make layer, Merge Visible (With Duplicate), Desaturate, and
  Make (adjustment layer, With Clipping Mask, Type hue/saturation, With
  Colorize, Hue 30, Saturation 25, Lightness 0).
- Add replay for `image.adjustments.desaturate`, `layer.merge.visible` with
  the recorded `duplicate` flag, and a colorized Hue/Saturation adjustment
  layer through `layer.new.adjustment`.
- Show the new step parameter labels in the Actions tree, including `With
  Duplicate`, `New: adjustment layer`, `With Clipping Mask`, `Type:
  hue/saturation`, `With Colorize`, and the Hue/Saturation adjustment rows.
- Bump the persisted default-actions upgrade revision to 10 so older palettes
  gain the new action once after Molten Lead.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Sepia Toning (layer)`
  and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (replay executors, adjustment-layer block creation,
Actions tree parameter display, Qt replay/upgrade tests). No PSD/PSB, `.atn`
container, dependency, or documentation changes.
