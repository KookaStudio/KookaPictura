# Design

## Tool options

`ShapeOptions` and `PenOptions` gain `QByteArray stylePreset`, empty for No
Style. It holds the preset's native bytes rather than a row id, so the choice
survives preset-list edits and restarts and applies without looking up the
store. Both are persisted by adding one `stylePreset` field to the existing
`fields(...)` visitors in `tool_options_json.cpp`.

The Shape tools share one `ShapeOptions`; Pen and Freeform Pen share one
`PenOptions`. The choice is a pre-draw tool setting and is not overwritten when
an existing shape layer is read back into the options bar.

## Picker widget

`StylePresetButton` (`cpp/panels/style_preset_button.*`) is a `QToolButton`
with an instant popup `QMenu` holding an icon grid (`QListWidget`). Row 0 is
No Style (a slashed swatch, empty bytes); the remaining rows mirror
`PresetStore::current().rows(PresetType::Styles)` in stored order with 48 px
thumbnails from `style_preset_thumbnail`, names as tooltips, and native bytes
in the item data. Choosing a row writes the bytes through a callback and
closes the popup; the button icon and tooltip follow the chosen style. The
widget listens for `PresetStore::changed` on Styles and rebuilds the grid.

The picker is added as `optionsShapeStyle` on every Shape tool page and as
`optionsPenStyle` on the Pen and Freeform Pen pages. It is visible only while
the tool's mode is Shape (0) and hidden in Path and Pixels modes.

## Applying the style

`shape_add_layer` already receives a `ShapeSpec`; a new `style_preset: Vec<u8>`
field carries the selected preset bytes from `ShapeOptions` into the Rust
bridge. `shape_add_work_path_layer` gains a `style: &[u8]` parameter filled from
`PenOptions` for both the Pen and Freeform Pen Shape-mode landing paths.

After the new layer's fill and stroke are set, the Rust side applies the preset
with the existing `StylePreset::apply` helper (exposed to the shapes module as
`apply_style_preset_to_layer`) before `record(...)`, so the layer and its style
are one history state. Empty bytes leave the layer unstyled. When a style was
applied, the shape's damage reach falls back to a full refresh because effects
such as Drop Shadow extend beyond the outline and stroke bounds.
