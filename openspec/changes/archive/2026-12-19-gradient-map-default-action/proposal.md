## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now ships the Photoshop-style image actions, but it still
lacks the `Gradient Map` action: a four-step action that creates a Blue, Red,
Yellow gradient-map adjustment layer at 70% opacity and sets its blend mode to
Overlay.

## What Changes

- Add `Gradient Map` as the eleventh action in the compiled-in `Default
  Actions` set, after Save as Photoshop PDF and before Duplicate Layer.
- Represent its four steps as app-native commands with recorded parameters:
  Make snapshot (current history state, full document), Convert Mode (RGB),
  Make adjustment layer (gradient map, Blue, Red, Yellow custom gradient stops,
  opacity 70%, layer blend mode Overlay), and Set current layer (Mode:
  overlay).
- Add replay for `layer.new.adjustment` of kind `gradient-map` carrying gradient
  stops, so playback creates the adjustment layer with the recorded custom
  gradient block and layer options.
- Show the new step parameter labels in the Actions tree, including the
  gradient name, form, interpolation, color stop rows, and transparency stop
  rows.
- Bump the persisted default-actions upgrade revision to 13 so older palettes
  gain the new action once after Save as Photoshop PDF.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Gradient Map`, the
  action replays its gradient-map adjustment layer out of the box, and older
  palettes gain it at revision 13.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels and expanded gradient stops.

## Impact

`crates/pictura-script` (compiled-in default set and tests),
`crates/pictura-app` (gradient-map adjustment-layer block replay, Actions tree
parameter display, Qt tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
