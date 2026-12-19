# Design

## Codec: `.asl` export

`encode_asl(library)` writes `00 02 '8BSL' 00 03`, a 32-bit length and the
patterns block, a 32-bit style count, then one record per style. A record is a
32-bit length followed by two version-16 descriptors: an identity descriptor
(`null` class with `Nm  ` = name and `Idnt` = a deterministic UUID-format text
derived from the name and index) and a `Styl` descriptor holding
`documentMode` (`ClrS` = `RGBC`, `Dpth` = 8) and `Lefx`. Records are padded
with zeros to a multiple of four and the padding is counted in the length, as
Krita's writer does; the existing reader takes the length and ignores trailing
bytes, so it reads both padded and unpadded files.

Each style preset keeps its patterns as length-prefixed, four-byte-aligned
pattern records in `Preset::opaque` (the reader copies the whole block; the
author path writes only the referenced patterns). The writer splits each
style's records, keeps the first record per pattern id, and writes the union
as the patterns block. A non-style payload or malformed pattern bytes is a
diagnostic naming the entry, and nothing is written.

## App bridge (`cxxqt_object/layer_style/presets.rs`)

- `style_preset_apply(view, paths, data, append)` decodes a native style
  preset and applies it to every styleable selected layer inside one
  `batch_changed` history state labelled "Apply Style". Replace swaps the
  effect blocks (as the dialog's preset picker does). Append merges: each
  effect in the preset replaces the same effect (single or `*Multi` form) on
  the layer, and effects the preset does not carry stay. `Scl ` and
  `masterFXSwitch` stay as the layer has them.
- `style_preset_thumbnail(data, size)` composites a rounded light-grey square
  carrying the style over white into an RGBA8 buffer, with the style's
  patterns embedded in a scratch document. ponytail: the sample shape and
  colours are our choice, not CS6's swatch artwork.
- `style_preset_builtin(index)` / `style_builtin_count()` / `style_builtin_name`:
  the default set is built at runtime by setting effect fields on a scratch
  layer through `set_layer_style_value` and reading back the `lfx2`
  descriptor, so the built-ins are ordinary `Payload::Style` presets that
  apply, export and round-trip like imported ones.
- `preset_encode_set` gains the `Format::Asl` arm.

## Qt shell

`StylesPanel` (panels/styles_panel.*) mirrors `ToolPresetsPanel`: a
`QListWidget` over `PresetStore` Styles rows, in icon mode for the thumbnail
modes and list mode for the others. Thumbnails are cached by preset id. Footer
buttons: Clear Style, Create New Style, Delete Style. Clicking a row applies it
to the selected layers; `Shift` appends. A drag carries
`application/x-pictura-style-preset` with the preset's native bytes.

Drops: the Layers tree takes the MIME on a styleable row through a handler
set from `PanelHost` (no change to the full `layers_panel.cpp`).
`FileDropRouter` takes it on a canvas, targeting the topmost layer with pixels
under the pointer (`auto_select_layer`) as effect drags do.

The panel menu entries become implemented ids (`styles.*`) dispatched by
`PanelGroup::runPanelPreference`. Load, Save, Replace, Reset and the Preset
Manager use `openPresetManager(..., PresetType::Styles, action)`, like the
other preset panels, and the discovered libraries are listed at the bottom.
