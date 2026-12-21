# Design

## Codec payload

`Payload::Style` becomes a struct with `effects: Option<ActionDescriptor>` and
`blend_options: Option<ActionDescriptor>`. Both are the exact Action Manager
descriptors: `Lefx` effects and the sibling `blendOptions` object. Keeping the
raw `blendOptions` descriptor preserves unknown keys and item order across an
`.asl` → native → `.asl` round trip.

`StyleBlendOptions` is the typed view used for applying and authoring. Its
defaults are the CS6 layer defaults: Normal, 100% opacity and fill, knockout
None, Blend Clipped on, Blend Interior off, Transparency Shapes on, mask hides
effects off, every Blend If range full, no restricted channels.

The `.asl` reader accepts a `Styl` descriptor with `Lefx`, `blendOptions`, or
both. The writer emits `documentMode`, then `Lefx` when present, then
`blendOptions` when present. A style with neither is rejected.

Native style presets write a `Styl` wrapper descriptor holding optional `Lefx`
and `blendOptions` items under the existing style payload tag. Reading a
descriptor whose class is not `Styl` treats it as the legacy effects-only
`Lefx` payload.

## Blending Options descriptor mapping

The `blendOptions` object maps to the layer record and `BlendIf` as published
for Photoshop styles files:

- `Md  ` (`BlnM` enum) → layer blend mode.
- `Opct` and `fillOpacity` (`#Prc` unit doubles) → layer opacity/fill percent.
- `knockout` (`None` / `shallow` / `deep`) → `Knockout`.
- `blendClipped`, `blendInterior`, `transparencyShapesLayer`,
  `layerMaskAsGlobalMask`, `vectorMaskAsGlobalMask` → the matching layer flags.
- `Blnd` list → composite or per-channel Blend If ranges. Each range's
  `SrcB`/`Srcl`/`SrcW`/`Srcm` and `DstB`/`Dstl`/`DstW`/`Dstt` bytes pack into
  the two `u16` slider pairs already used by `BlendIf`.
- `channelRestrictions` list → the layer's excluded channel numbers (Red = 0,
  Green = 1, Blue = 2).

Parsing is tolerant of missing fields and unknown keys; authoring writes the
complete non-default state in deterministic order.

## Apply and clear

`StylePreset::apply` keeps the existing pattern embedding and effect merge.
When the preset carries effects, replace swaps the effect blocks and append
merges effect families. When it carries no effects, replace removes the effect
blocks and append leaves the layer's effects alone. Only a non-append apply
with `blendOptions` replaces the layer's Blending Options: every field resets
to default, then the parsed options are written. A preset without
`blendOptions` leaves the target's Blending Options untouched. Append never
changes Blending Options.

`clear_layer_style` removes the effect blocks and resets every Blending Options
field to its default, clearing raw `blending_ranges` and restricted channels;
it reports a change only when the layer actually differs.

## New Style dialog

A shared `NewStyleDialog` holds Name, Include Layer Effects and Include Layer
Blending Options. Both boxes default on. Include Layer Effects is unchecked and
disabled when the layer has no effects; Include Layer Blending Options stays
available. OK requires a non-empty name and at least one checked box. The
Styles panel and the Layer Style dialog both open it and call
`layer_style_make_preset(view, path, name, include_effects, include_blend)`.
Create New Style is enabled when the active layer has effects or customized
Blending Options; Clear Style is enabled on the same condition.

## UI behavior

The Styles panel, drag-drop apply, and Layer Style dialog Styles page all use
the same preset apply path, so they all apply Blending Options. The New Style
dialog lives in `crates/pictura-app/cpp/new_style_dialog.{h,cpp}` and is
registered in `cmake/sources/dialogs.cmake`.
