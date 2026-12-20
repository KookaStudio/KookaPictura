## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set currently has only four simple actions, and the Actions
panel cannot replay the Photoshop-style Vignette (selection) workflow. Adding
the Vignette action first proves the multi-step replay path (history snapshot,
selection feather, layer copy, visibility isolation, new layer, fill, arrange)
against real document commands.

## What Changes

- Add `Vignette (selection)` as the first action in the compiled-in
  `Default Actions` set with a distinct button color.
- Represent its seven steps as app-native commands with recorded parameters:
  Make snapshot, Feather (5 px), Layer Via Copy, Show current layer (With Toggle
  Others), Make layer, Fill (white, 100%, Normal), and Move current layer (to
  previous layer).
- Add replay executors for the commands the action uses so playback works
  without dialogs: history snapshot, selection feather, Layer Via Copy, Show
  Layers with toggle-others, New Layer, Fill white, and Send Backward.
- Render the Vignette step parameters with the Photoshop-style labels shown in
  the action panel (From/Using, Radius, With Toggle Others, Using/Opacity/Mode,
  To).
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Vignette (selection)`
  and the new default action replays its steps out of the box.

## Impact

`crates/pictura-script` (compiled-in default set and its tests),
`crates/pictura-app` (replay executors and action parameter labels, plus Qt
replay tests). No PSD/PSB, `.atn` container, dependency, or documentation
changes.
