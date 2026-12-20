## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has Vignette, Frame Channel, Wood Frame, Cast
Shadow, and Water Reflection, but the Photoshop-style `Custom RGB to Grayscale`
action is still missing, along with replay for its monochrome Channel Mixer
step and the grayscale-mode parameter label it needs.

## What Changes

- Add `Custom RGB to Grayscale` as the sixth action in the compiled-in
  `Default Actions` set.
- Represent its three steps as app-native commands with recorded parameters:
  Make snapshot, Channel Mixer (With Monochromatic, Output Black: is a mixture
  of, Red: 24, Green: 68, Blue: 8), and Convert Mode (To: grayscale mode).
- Add replay for `image.adjustments.channel.mixer` using the recorded
  monochrome flag and RGB weights, and show the new step parameter labels in
  the Actions tree, including `To: grayscale mode`.
- Bump the persisted default-actions upgrade revision to 8 so older palettes
  gain the new action once after Water Reflection.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Custom RGB to
  Grayscale` and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definition, tests),
`crates/pictura-app` (replay executor, Actions tree parameter display, Qt
replay/upgrade tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
