## Why

Layer Style already edits individual effects, but artists cannot layer multiple effects of the same kind, compare the original while editing, or save the result from the dialog.

## What Changes

- Add a Styles page, New Style, a live Preview toggle, and an effects menu shared with the effect rows.
- Put Contour and Texture beneath Bevel & Emboss, with a rendered built-in pattern texture.
- Allow multiple Stroke, Inner Shadow, Color Overlay, Gradient Overlay, and Drop Shadow instances and same-type movement and removal on supported styles. Preserve legacy-only and opaque imported multi-effect data without conversion.
- Preserve Pictura-authored repeats through Pictura PSD/PSB round trips and include them in the compatibility composite; Adobe multi-effect interchange is outside this change.

## Capabilities

### Modified Capabilities

- `ui/layer-style-dialog`: add style workflows and instance authoring while updating preview and contour requirements.
- `ui/advanced-blending-controls`: make preview behavior conditional on the dialog's Preview toggle.
