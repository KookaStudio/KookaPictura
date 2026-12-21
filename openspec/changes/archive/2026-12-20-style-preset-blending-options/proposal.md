# Proposal

## Why

A style preset currently stores only its effects (`Lefx`). CS6's New Style
dialog can also include the layer's Blending Options, and an `.asl` style can
carry a sibling `blendOptions` object (opacity, fill opacity, blend mode,
knockout, Blend If ranges, channel restrictions and advanced-blending flags).
This is the follow-up to #512 tracked as issue #1911.

## What Changes

- `pictura-codec`: read and write a style's `blendOptions` object in `.asl`,
  preserve it verbatim (including unknown keys), and carry it in native style
  presets while still reading effects-only native presets.
- `pictura-render`: Clear Layer Style / Clear Style removes the effects and
  resets every Blending Options field to its default.
- `pictura-app`: applying a style preset replaces the target's Blending Options
  when the preset carries them, leaves them untouched when it does not, and
  Shift-append keeps the target's Blending Options while merging effects.
- Qt shell: one New Style dialog with Name, Include Layer Effects and Include
  Layer Blending Options, shared by the Styles panel and the Layer Style
  dialog. Both checkboxes default on, at least one is required, and Create New
  Style is available for a layer with only customized Blending Options.
- The Layer Style dialog's Styles page uses the same apply path as the Styles
  panel.

## Capabilities

### Modified Capabilities

- `codec/preset-libraries`: style payloads carry `blendOptions` in `.asl` and
  native sets, with legacy native compatibility.
- `compositing/layer-style-authoring`: Clear Layer Style resets Blending
  Options.
- `ui/styles-panel`: apply/drag Blending Options, New Style checkboxes and
  blend-only creation/clear behavior.
- `ui/layer-style-dialog`: New Style checkboxes and Styles-page Blending
  Options application.

## Impact

`crates/pictura-codec` (preset library style payload), `crates/pictura-render`
(clear reset and typed blend-options application), `crates/pictura-app` (bridge,
preset apply/authoring, verb manifest) and the Qt shell (New Style dialog, panel
and layer style dialog), plus tests, `PARITY.md` and `ROADMAP.md`. No new
dependency.
