## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has Vignette, Frame Channel, Wood Frame, Cast
Shadow, Water Reflection, and Custom RGB to Grayscale, but the Photoshop-style
`Molten Lead` action is still missing, along with replay for its Levels,
Curves, Invert, Clouds, Find Edges, Plaster, and Unsharp Mask steps.

## What Changes

- Add `Molten Lead` as the seventh action in the compiled-in `Default Actions`
  set, before Duplicate Layer.
- Represent its twelve steps as app-native commands with recorded parameters:
  Make snapshot, Convert Mode (RGB), Reset Swatches, Make layer, Fill (gray,
  100%, normal), Clouds, Find Edges, Levels (composite channel, input 223,
  255), Curves (composite channel, points 0,0 / 173,233 / 255,255), Invert,
  Plaster (Image Balance 8, Smoothness 8, Light Direction Left), and Unsharp
  Mask (Radius 1, Amount 450, Threshold 21).
- Add replay executors for `image.adjustments.levels`,
  `image.adjustments.curves`, and `image.adjustments.invert`, and command
  definitions for them. The existing generic filter executor replays Clouds,
  Find Edges, Plaster, and Unsharp Mask from their recorded kind and slots.
- Show the new step parameter labels in the Actions tree, including the
  Levels and Curves adjustment rows and point rows, Plaster's Light Direction,
  and Unsharp Mask's Radius/Amount/Threshold rows.
- Bump the persisted default-actions upgrade revision to 9 so older palettes
  gain the new action once after Custom RGB to Grayscale.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Molten Lead` and the
  new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (replay executors, Actions tree parameter display, Qt
replay/upgrade tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
