# Proposal

## Why

The Styles panel ships over the shared Styles preset list (#512), and
`style_preset_apply` applies a preset to existing layers. CS6 also puts a style
picker on the Shape tools' and the Pen tool's options bar in Shape mode so the
user can choose a style before drawing and have every new shape layer carry it
(docs/05-layers/layer-styles.md, UI surface: "Options bar (Shape/Pen in shape
mode) | Pop-up style picker"). This is the remaining Shape/Pen picker follow-up
from #512 (#1910).

## What Changes

- Add a pop-up style picker to the Shape tools' options bar and to the Pen and
  Freeform Pen options bars in Shape mode, listing No Style followed by the
  shared Styles presets with rendered thumbnails and names.
- Keep the chosen preset as a tool option for the Shape tools and for the Pen
  tools, persisted in the session store and restored with the other options-bar
  settings.
- Apply the chosen style preset (effects and carried patterns) to each newly
  created shape layer from the Shape tools and from the Pen/Freeform Pen in
  Shape mode, as part of the same history state that creates the layer.
- Not in scope: applying the selected style to an existing shape layer edited
  by a path operation, and Blending Options in style presets (#1911).

## Capabilities

### New Capabilities

- `ui/shape-pen-style-picker`: the options-bar style picker on the Shape and
  Pen tools, its No Style entry, mode visibility, tool-option persistence, and
  applying the chosen preset to newly drawn shape layers.

## Impact

`crates/pictura-app/cpp` (options bar, tool options, shape and pen handlers,
options persistence, tests) and `crates/pictura-app/src/cxxqt_object` (shape
creation applies the preset through the existing style-preset helper), plus
the roadmap/parity trackers and parity-gap register. No new dependency.
