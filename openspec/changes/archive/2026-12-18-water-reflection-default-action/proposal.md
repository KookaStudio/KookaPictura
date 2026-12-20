## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now has Vignette, Frame Channel, Wood Frame, and Cast
Shadow, but the Photoshop-style `Water Reflection (type)` action is still
missing, along with the type-rasterizing RGB conversion, Ripple filter, and
Hue/Saturation replay it needs.

## What Changes

- Add `Water Reflection (type)` as the fifth action in the compiled-in
  `Default Actions` set.
- Represent its eight steps as app-native commands with recorded parameters:
  Make snapshot, Convert Mode (RGB, rasterize type layer), Duplicate current
  layer (Name: "reflection"), Transform current layer (Center: side, Translate:
  0 Inches, 0 Inches, Height: -59.1%, Distort: 0%, 0.2%), Ripple (Amount: 351,
  Size: Small), Motion Blur (Angle: 0, Distance: 15), Hue/Saturation (Without
  Colorize, Hue: 0, Saturation: -20, Lightness: 0), and Set current layer (To:
  layer, Opacity: 65%).
- Extend `image.mode.rgb.color` replay to rasterize the current type layer when
  the recorded `rasterizeTypeLayer` flag is set, and add replay for
  `image.adjustments.huesaturation` using the recorded colorize, hue,
  saturation, and lightness values.
- Show the new step parameter labels in the Actions tree, including Convert
  Mode's `Rasterize Type Layer`, Ripple's `Amount`/`Size`, and the
  Hue/Saturation rows.
- Bump the persisted default-actions upgrade revision to 7 so older palettes
  gain the new action once after Cast Shadow.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Water Reflection
  (type)` and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (replay executors, Actions tree parameter display, Qt
replay/upgrade tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
