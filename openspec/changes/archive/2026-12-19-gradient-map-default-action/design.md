## Design

### Action definition

`Gradient Map` is compiled into `ActionLibrary::default_set()` after `Save as
Photoshop PDF` (eleventh action, before Duplicate Layer). It has four enabled
app-native command steps with dialog replay off:

- `panel.history.newSnapshot` (From: Current History State, Using: full
  document).
- `image.mode.rgb.color` with `mode: "rgb"`.
- `layer.new.adjustment` with `using: "adjustment layer"`, `opacity: 179`
  (70%), `kind: "gradient-map"`, `with: "gradient"`, `gradientName: "Blue, Red,
  Yellow"`, `form: "custom stops"`, `interpolation: 4096`, `colors: "color stop
  list"`, `stops: "0:0700b2 2048:ff0000 4096:fffc00"`, `transparency:
  "transparency stop list"`, and `opacityStops: "0:100 4096:100"`. The stops
  are the HSB-recorded Blue, Red, Yellow colors converted to RGB (`#0700b2`,
  `#ff0000`, `#fffc00`) at locations 0, 2048, and 4096.
- `layer.blend.mode` with `to: "layer"` and `blend: "over"`.

The action uses the blue palette color.

### Adjustment-layer replay

`layer.new.adjustment` already builds a recorded adjustment block for
Hue/Saturation. `adjustmentLayerBlock` gains a `gradient-map` branch: when the
step carries `stops`, it builds the block through `gradient_map_block` with
smoothness 0 and the optional `reverse`/`dither` flags, and the executor creates
the adjustment layer with the recorded opacity and options. A gradient-map
step without stops keeps the black-to-white layer default.

### Tree labels

`actions_tree_params` labels `layer.new.adjustment`'s `using` (`Using:
adjustment layer`), `opacity` (`Opacity: 70%`), gradient-map `kind` (`Type:
gradient map`), `with` (`With: gradient`), `gradientName` (`Name: “Blue, Red,
Yellow”`), `form` (`Form: custom stops`), `interpolation` (`Interpolation:
4096`), `colors` (`Colors: color stop list`), and `transparency`
(`Transparency: transparency stop list`). `actions_tree_model` expands `stops`
into one `color stop: Location: …, Midpoint: 50, Color: #…` row per stop and
`opacityStops` into one `transparency stop: Opacity: …%, Location: …,
Midpoint: 50` row per stop.

### Palette upgrade and tests

The default-actions revision advances to 13. Revision 13 inserts a missing
`Gradient Map` in default order (after Save as Photoshop PDF and before
Duplicate Layer) once; a deliberately deleted action is not re-added after
revision 13 is recorded. Rust tests cover the default set, upgrade path, and
step params. The Qt suite `tst_actions_gradient_map` covers the tree labels,
palette upgrade, and replay of the gradient-map adjustment layer and Overlay
blend mode.
