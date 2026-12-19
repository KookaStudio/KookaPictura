## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has `Vignette (selection)`, but the Photoshop-style
`Frame Channel - 50 pixel` action is still missing, along with the channel
editing, selection-from-channel, and transform replay commands it needs.

## What Changes

- Add `Frame Channel - 50 pixel` as the second action in the compiled-in
  `Default Actions` set with its own button color.
- Represent its 27 steps as app-native commands with recorded parameters:
  snapshot, Stop (Allow Continue), RGB convert mode, Reset Swatches, Set
  Selection (all / channel), Duplicate Selection, Canvas Size 200% centered,
  Select channel, Duplicate current channel, Transform current layer, Make
  channel, Add/Subtract channel, Fill white, and Select RGB channel.
- Add replay executors and bridges for channel selection, channel creation with
  display options, channel duplication, channel translation, channel fill,
  selection from channels, duplicate selection, percent Canvas Size, Reset
  Swatches, and a no-op RGB conversion when already RGB.
- Show the new step parameter labels in the Actions tree, including Stop's
  message and `With Continue`.
- Bump the persisted default-actions upgrade revision so older palettes gain
  the new action once after Vignette.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Frame Channel - 50
  pixel` and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the Stop message/Continue rows and the
  new default action's parameter labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (channel bridges, fill/transform replay, Actions tree
parameter display, Qt replay tests). No PSD/PSB, `.atn` container, dependency,
or documentation changes.
