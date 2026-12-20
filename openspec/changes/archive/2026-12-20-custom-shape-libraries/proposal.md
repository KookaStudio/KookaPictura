## Why

Custom shapes can be imported in Preset Manager and drawn, but picker library actions and defining a shape from a selected path remain unavailable. Custom Shape also lacks proportional and defined-size geometry modes.

## What Changes

- Connect picker load, replace, save, and reset to the shared preset store, with errors preserving the current set.
- Define a named preset from the selected work path, saved path, or vector mask, retaining subpaths and design bounds.
- Add proportional geometry and defined-size geometry when the selected preset carries original dimensions.
- Preserve newly authored NonZero pen paths with a path-specific native PSD marker; other editors that ignore it see standard even-odd paths.
- Keep native `.kpset` export and best-effort Adobe `.csh` import; do not claim Adobe export parity.

## Capabilities

### New Capabilities
- `tools/custom-shape-libraries`: Custom Shape preset authoring, library operations, and geometry options.

### Modified Capabilities

## Impact

Shape tool and picker, preset store, path bridge, command dispatch, codec path records, Qt and Rust tests. Existing generated default shapes have no original pixel dimensions. Defined Size for them requires a separate product decision; Adobe category contents and assets remain a gap and are not invented or redistributed. Gradient and pattern appearance are handled separately by #1527.
