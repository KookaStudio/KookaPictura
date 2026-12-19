## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has `Vignette (selection)`, `Frame Channel - 50
pixel`, and `Wood Frame - 50 pixel`, but the Photoshop-style `Cast Shadow
(type)` action is still missing, along with the type-rasterize replay, named
layer duplication, recorded transform, preserve-transparency fill, Gaussian
Blur label, and Set current layer blend/opacity replay it needs.

## What Changes

- Add `Cast Shadow (type)` as the fourth action in the compiled-in `Default
  Actions` set.
- Represent its nine steps as app-native commands with recorded parameters:
  Make snapshot, Convert Mode (RGB), Rasterize Type Layer, Duplicate current
  layer (Name: "Shadow"), Transform current layer (Center: side, Translate: 0
  Inches, 0 Inches, Height: -55.1%, Distort: 0%, 0.3%), Fill (gray, 100%,
  normal, With Preserve Transparency), Gaussian Blur (radius 2.8), and two Set
  current layer steps (To: layer, Mode: multiply; To: layer, Opacity: 75%).
- Add replay executors for `type.rasterize.type.layer`, named
  `layer.duplicate.layer`, and the recorded `edit.transform.current` step;
  extend `edit.fill` with the preserve-transparency label and Gaussian Blur
  with the Radius label.
- Show the new step parameter labels in the Actions tree, including Set
  current layer's `To: layer`, `Mode: multiply`, and `Opacity: 75%`.
- Bump the persisted default-actions upgrade revision to 6 so older palettes
  gain the new action once after Wood Frame.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Cast Shadow (type)`
  and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (replay executors, Actions tree parameter display, Qt
replay/upgrade tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
