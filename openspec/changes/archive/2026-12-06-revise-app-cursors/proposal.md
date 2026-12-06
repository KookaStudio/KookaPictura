# Proposal

## Why

The app's current cursor SVGs are tied to individual cursor IDs, which makes the artwork hard to reuse and has left some tools with inconsistent cursor shapes. The completed Sol study provides 240 numbered glyphs that can serve as one library for existing and future cursor states.

## What Changes

- Import all 240 numbered Sol SVGs under their original filenames and bundle them through Qt resources. Use a 32×32 logical cursor canvas with the existing artwork scale and action points.
- Map all 89 current cursor IDs to library glyphs. Give each binding an optional artwork offset so two cursor IDs can share a glyph and align it independently. Catalog every glyph by filename, description, and search tags.
- Preserve the existing cursor IDs, tool and modifier behavior, and fallback cursors. Align Slice and Slice Select to their blade tips, Sponge to its pointer tip, and Gradient and Color Sampler to their target centers. Retire the individual legacy SVGs once their IDs resolve through the library.
- Record the cursor artwork provenance and MIT notice. Review the old and new artwork at 1× and 2× on light and dark backgrounds, with the click hotspot marked.

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui/svg-cursors` covers the bundled library, cursor bindings, per-binding artwork alignment, and the cursor style and review requirements.

## Impact

Issue [#1736](https://github.com/KookaStudio/KookaPictura/issues/1736) changes the cursor assets, their Qt resource entries, the cursor renderer, the cursor documentation, and the Qt test coverage. The tool catalogue and the active cursor selection paths retain their existing contract.
