## Design

### Action steps and replay

`Water Reflection (type)` is compiled into `ActionLibrary::default_set()` after
`Cast Shadow (type)` (fifth action). Its eight steps are app-native command
steps with dialog replay off. The action targets a type layer on an RGB
document: it snapshots history, converts to RGB while rasterizing the current
type layer, duplicates the layer as "reflection", flips and shrinks the copy
from its bottom side, ripples and motion-blurs it, desaturates it slightly,
and sets 65% opacity.

New or extended app-native commands:

- `image.mode.rgb.color` accepts a recorded `rasterizeTypeLayer` flag. When
  set, the executor rasterizes the current type layer (also when the document
  is already RGB) and refuses replay without a type layer.
- `filter.distort.ripple` replays through the existing generic filter executor
  using the recorded `kind` (`ripple`) and `params` (`[351, 0]`, amount 351
  and Small size); the step also records the display fields `amount` and
  `size`.
- `image.adjustments.huesaturation` is added as an app-native command and
  replays by building a default Hue/Saturation block, setting `colorize`,
  `hue`, `saturation`, and `lightness`, and committing one Hue/Saturation
  history state. It is excluded from generic auto-recording because its
  dialog does not report edited parameters yet.

### Tree labels

`actions_tree_params` gains labels for Convert Mode's `Rasterize Type Layer`,
Ripple's `Amount: 351` and `Size: Small`, and Hue/Saturation's `Without
Colorize`, `Adjustment: hue/saturation adjustment list`, `hue/saturation
adjustment`, `Hue: 0`, `Saturation: -20`, and `Lightness: 0` rows.

### Palette upgrade and color

The compiled-in default-actions revision advances to 7. Revision 7 inserts a
missing `Water Reflection (type)` in default order (after Cast Shadow and
before Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 7 is recorded.
Photoshop's action color palette has eight values and the first eight default
actions already cover all of them, so Water Reflection reuses Blue.
