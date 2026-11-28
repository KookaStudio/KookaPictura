## Why

A selected editable path still leaves the raster Transform group and Ctrl+T in charge. With a locked Background underneath, that raster route refuses the operation even though the Work or saved path is an independent target.

## What Changes

- Present one contextual Edit > Transform group and route the canonical actions and shortcuts to its active target.
- Enable the existing path modes and repeat for their compatible selection, with raster-only operations disabled in path context.
- Let independent paths transform over a locked Background and retain existing edit checks for layer-attached geometry.

## Capabilities

### Modified Capabilities

- `tools/path-component-transform`: contextual Edit menu, keyboard entry and target admission.

## Impact

Qt Edit command presentation and dispatch, the tool controller's path selection input, and the existing Qt path transform suite. The underlying transformation math stays the same.
