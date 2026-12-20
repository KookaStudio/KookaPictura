## Design

### Action steps and replay

`Cast Shadow (type)` is compiled into `ActionLibrary::default_set()` after
`Wood Frame - 50 pixel` (fourth action). Its nine steps are app-native command
steps with dialog replay off. The action targets a type layer on an RGB
document: it snapshots history, converts to RGB, rasterizes the current type
layer, duplicates it as "Shadow", transforms the copy, fills it gray while
preserving transparency, blurs it, sets Multiply, and sets 75% opacity.

New or extended app-native commands:

- `type.rasterize.type.layer` replays through `type_api::rasterize` on the
  current layer, refusing without a type layer.
- `layer.duplicate.layer` accepts a recorded `name` parameter and renames the
  created copy.
- `edit.transform.current` applies a recorded Free Transform to the current
  layer: `center` (`side` anchors on the bottom side, otherwise center),
  `heightPercent`/`widthPercent`, `distortX`/`distortY` percentages mapped to
  skew, and `translateInchesX`/`translateInchesY` converted with the document
  resolution, then commits one transform history state.
- `edit.fill` already reads `preserveTransparency`; its tree row renders
  `With Preserve Transparency` when set.
- `filter.blur.gaussian.blur` keeps its `kind`/`params` executor payload and
  records the `radius` display field.

### Tree labels

`actions_tree_params` gains labels for Duplicate current layer's
`Name: “…”`, Transform current layer's `Center: side`, `Translate: 0 Inches, 0
Inches`, `Height: -55.1%`, and `Distort: 0%, 0.3%`, Fill's `With Preserve
Transparency`, Gaussian Blur's `Radius: 2.8`, and Set current layer's `To:
layer`, `Mode: multiply`, and `Opacity: 75%`.

### Palette upgrade

The compiled-in default-actions revision advances to 6. Revision 6 inserts a
missing `Cast Shadow (type)` in default order (after Wood Frame and before
Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 6 is recorded.
