## Design

### Action steps and replay

`Molten Lead` is compiled into `ActionLibrary::default_set()` after
`Custom RGB to Grayscale` (seventh action, before Duplicate Layer). Its twelve
steps are app-native command steps with dialog replay off: Make snapshot,
Convert Mode (RGB), Reset Swatches, Make layer, Fill (gray, 100%, normal),
Clouds, Find Edges, Levels, Curves, Invert, Plaster, and Unsharp Mask.

New or extended app-native commands:

- `image.adjustments.levels` is added as an app-native command and replays by
  building a default Levels block, setting the recorded composite (or named
  channel) input fields (`inputBlack` 223, `inputWhite` 255) and committing one
  Levels history state. It is excluded from generic auto-recording because its
  dialog does not report edited parameters yet.
- `image.adjustments.curves` is added as an app-native command and replays by
  building a default Curves block, setting the recorded channel's points
  (`0,0 173,233 255,255` in the composite channel) and committing one Curves
  history state. It is likewise excluded from generic auto-recording until its
  dialog reports edited parameters.
- `image.adjustments.invert` is added as an app-native command and replays
  through the existing direct Invert adjustment, committing one Invert history
  state.
- `filter.render.clouds`, `filter.stylize.find.edges`,
  `filter.sketch.plaster`, and `filter.sharpen.unsharp.mask` replay through the
  existing generic filter executor using the recorded `kind` and `params`
  slots. Plaster records `[8, 8, 2, 0, 0, 0, 255, 255, 255]` (Image Balance 8,
  Smoothness 8, Left light, black foreground, white background); Unsharp Mask
  records `[450, 1, 21]` (Amount 450, Radius 1, Threshold 21); Clouds records
  the default black-to-white, non-starker, seed-1 slots; Find Edges has no
  slots.

### Tree labels

`actions_tree_params` gains labels for Levels'
`Adjustment: levels adjustment list`, `levels adjustment`,
`Channel: composite channel`, and `Input: 223, 255`; Curves'
`Adjustment: curves adjustment list`, `curves adjustment`,
`Channel: composite channel`, `Curve: point list`, and one `point: x, y` row
per recorded point; Plaster's `Image Balance: 8`, `Smoothness: 8`, and
`Light Direction: Left`; and Unsharp Mask's `Radius: 1`, `Amount: 450`, and
`Threshold: 21`. Clouds, Find Edges, Invert, Reset Swatches, and Make layer
show no parameter rows.

### Palette upgrade and color

The compiled-in default-actions revision advances to 9. Revision 9 inserts a
missing `Molten Lead` in default order (after Custom RGB to Grayscale and
before Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 9 is recorded.
Photoshop's action color palette has eight values and the earlier default
actions already cover all of them, so Molten Lead reuses Orange.
