## Design

### Action steps and replay

`Sepia Toning (layer)` is compiled into `ActionLibrary::default_set()` after
`Molten Lead` (eighth action, before Duplicate Layer). Its five steps are
app-native command steps with dialog replay off:

- `panel.history.newSnapshot` (From: Current History State, Using: full
  document).
- `layer.new.layer` with no parameters.
- `layer.merge.visible` with `duplicate: true`, shown as `With Duplicate`. The
  replay executor composites the visible layers into a new layer above the
  current layer while leaving the originals intact, and records a `Merge
  Visible` history state.
- `image.adjustments.desaturate` with no parameters. The new replay executor
  applies the direct Desaturate adjustment and records its normal history
  state.
- `layer.new.adjustment` with `new: "adjustment layer"`, `clipping: true`,
  `kind: "hue-saturation"`, `colorize: true`, the Hue/Saturation adjustment
  list/item labels, and `hue: 30`, `saturation: 25`, `lightness: 0`. The
  replay executor builds the Hue/Saturation adjustment block with colorize on
  and the recorded colorize hue/saturation/lightness values, and creates the
  clipped adjustment layer in one history state.

`add_adjustment_layer` gains a `block` argument so a newly created adjustment
layer can start with a configured block instead of the kind's default block.
An empty block keeps the default behavior for existing callers.

### Tree labels

`actions_tree_params` gains labels for `layer.merge.visible`'s `duplicate`
(`With Duplicate`) and `layer.new.adjustment`'s `new` (`New: adjustment
layer`), `clipping` (`With Clipping Mask`), `kind` (`Type: hue/saturation`),
`colorize` (`With Colorize` / `Without Colorize`), and the shared Hue/Saturation
adjustment list/item, Hue, Saturation, and Lightness rows. The destructive
Hue/Saturation command's true colorize label also reads `With Colorize`.

### Palette upgrade and color

The compiled-in default-actions revision advances to 10. Revision 10 inserts a
missing `Sepia Toning (layer)` in default order (after Molten Lead and before
Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 10 is recorded.
Sepia Toning reuses the yellow action color.
