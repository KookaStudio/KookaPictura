# Pictura Raw remaining tools

## Why

The first #1484 pass still left the Camera Raw toolbar's Targeted Adjustment,
Crop, Straighten, Rotate, Adjustment Brush, Graduated Filter, Radial Filter,
Spot Removal and Red Eye disabled and had no Transform tab or Before/After
preview. This follow-up makes those tools real working features, backed by the
existing Rust render, paint/healing and document-geometry primitives where
practical, with documented approximations where Adobe's algorithms are closed.

## What Changes

- Add a persisted `RawTools` state (`PkOp` / `crs:PicturaTools`): rotation,
  crop/straighten geometry, spot removal, red-eye regions and local
  adjustments (brush strokes, graduated filters, radial filters with effect
  controls).
- Implement pixel tools and geometry in `pictura-adjust` and apply geometry in
  the raw develop and document apply paths; previews and final output agree.
- Enable all toolbar tools in the dialog, add contextual local options, add
  the Transform tab, and add a Preview (before/after) toggle.
- Update tests, OpenSpec specs, public docs, parity and roadmap.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/pictura-raw-dialog`: all toolbar tools work, Transform tab, local
  options, Preview toggle and persisted tool state.
- `codec/pictura-raw`: the settings codec carries `PkOp`/`crs:PicturaTools`.

## Impact

Rust core settings/codec, `pictura-adjust` pixel tools and geometry,
`pictura-render` document apply, the Qt dialog/preview/panels, tests and docs.
No new external dependencies.
