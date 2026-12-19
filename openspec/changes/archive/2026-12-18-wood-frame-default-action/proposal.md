## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has `Vignette (selection)` and
`Frame Channel - 50 pixel`, but the Photoshop-style `Wood Frame - 50 pixel`
action is still missing, along with the foreground-colour, layer-style, filter,
channel-delete, layer-navigation, crop-to-selection, and selection-clear replay
steps it needs.

## What Changes

- Add `Wood Frame - 50 pixel` as the third action in the compiled-in
  `Default Actions` set with its own button color.
- Represent its 22 steps as app-native commands with recorded parameters,
  including the nested Play of `Frame Channel - 50 pixel`, Make layer, Set
  Foreground Color (CMYK), Fill (foreground and gray), Add Noise, Motion Blur,
  Set Layer Styles (Bevel & Emboss and Inner Shadow), Set Selection (channel
  and none), Select forward layer, Layer Via Copy, Add channel, Crop, and
  Delete channel steps.
- Add replay executors for foreground colour, layer style presets, channel
  deletion, forward layer selection, crop-to-selection, and Set Selection none.
- Show the new step parameter labels in the Actions tree, including the CMYK
  fields, filter parameters, and layer-style rows.
- Bump the persisted default-actions upgrade revision so older palettes gain
  the new action once after Frame Channel.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Wood Frame - 50
  pixel` and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (replay executors, Actions tree parameter display, Qt
replay/upgrade tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
