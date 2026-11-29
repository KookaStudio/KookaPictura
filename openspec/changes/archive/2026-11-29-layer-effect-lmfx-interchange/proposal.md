## Why

#695 lets a style hold up to ten Stroke, Inner Shadow, Color Overlay, Gradient Overlay and Drop Shadow instances, but stores the extra ones in Pictura-only lists inside `lfx2`, so Photoshop shows only the first instance of each, and a Photoshop CC file's `lmfx` multi-effect block is kept opaque: not rendered and not editable. Issue #693 asks for Photoshop CC's repeatable effects, which means its `lmfx` encoding.

## What Changes

- Save a style with a repeated type as Photoshop CC's `lmfx`, each repeatable type present as its `*Multi` list, and a style without one as `lfx2`, byte-for-byte as before. Never write both.
- Read, render and edit an imported `lmfx` like an authored style; `lmfx` wins over a stale `lfx2` beside it.
- Keep reading the Pictura instance lists that #695 wrote inside `lfx2`; the next edit rewrites them as `lmfx`.
- Carry `lmfx` through copy, paste and clear style, rasterize, Create Layers, the shape stroke, the cache key, the effect-presence checks and Styles presets.
- Legacy-only `lrFX` styles and effects blocks that do not parse stay unavailable for repeat authoring and are preserved byte-for-byte.

## Capabilities

### Modified Capabilities

- `ui/layer-style-dialog`: the repeatable-effect requirement now reads, renders, edits and writes Photoshop CC's `lmfx` instead of treating it as opaque.
