## Design

### Action steps and replay

`Quadrant Colors` is compiled into `ActionLibrary::default_set()` after
`Sepia Toning (layer)` (ninth action, before Duplicate Layer). Its fifteen
steps are app-native command steps with dialog replay off:

- `panel.history.newSnapshot` (From: Current History State, Using: full
  document).
- `image.mode.rgb.color` with `mode: "rgb"`.
- `layer.duplicate.layer` with no parameters.
- `image.adjustments.desaturate` with no parameters.
- `image.adjustments.levels` with the Levels adjustment list/item labels,
  `channel: "composite"`, and `gamma: 1.1`.
- `image.adjustments.curves` with the Curves adjustment list/item labels,
  `channel: "composite"`, `curve: "point list"`, and
  `points: "0,0 37,30 223,230 255,255"`.
- Four `select.set` steps with `to: "rectangle"` and `top`, `left`, `bottom`,
  `right` percentages for the top-left (0, 0, 50.2, 50.1), top-right
  (0, 50.1, 50.2, 100), bottom-left (50.2, 0, 100, 50.1), and bottom-right
  (50.2, 50.1, 100, 100) quadrants.
- Four `image.adjustments.color.balance` steps, one per quadrant, with
  `shadowLevels`, `midtoneLevels`, and `highlightLevels` arrays and
  `preserveLuminosity: true`. The midtone arrays are `[35, -35, -35]`,
  `[-30, 20, -30]`, `[-35, 0, 20]`, and `[3, 0, -65]`; the shadow and
  highlight arrays are all zero.
- A final `select.set` with `to: "none"`.

`select.set` gains a `rectangle` target: it converts each percentage to a
pixel boundary with the document dimensions, clamps to the document, and calls
`select_rect` in `new` mode. Adjacent quadrants share the same boundary
formula, so they tile without gaps or overlaps.

`image.adjustments.color.balance` gains a replay executor and an app-native
command definition. It builds the default `color-balance` adjustment block,
writes `shadows.*`, `midtones.*`, and `highlights.*` cyan-red /
magenta-green / yellow-blue parameters plus `preserveLuminosity`, and applies
it destructively to the active layer. The command is excluded from automatic
dispatch recording like the other dialog-only adjustments.

### Tree labels

`actions_tree_params` gains labels for the Levels `gamma` parameter (`Gamma:
1.1`), the `select.set` rectangle target (`To: rectangle`) and its
`Top/Left/Bottom/Right: …%` rows, and the Color Balance `shadowLevels`,
`midtoneLevels`, `highlightLevels` (`Shadow/Midtone/Highlight Levels: a, b,
c`) and `preserveLuminosity` (`With Preserve Luminosity`) rows. Parameter
ordering puts each step's rows in Photoshop's displayed order.

### Palette upgrade and color

The compiled-in default-actions revision advances to 11. Revision 11 inserts a
missing `Quadrant Colors` in default order (after Sepia Toning and before
Duplicate Layer) once; existing actions and order stay intact, and a
deliberately deleted action is not re-added after revision 11 is recorded.
Quadrant Colors uses the violet action color.
