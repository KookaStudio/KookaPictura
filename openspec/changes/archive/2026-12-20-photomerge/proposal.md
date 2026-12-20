# Proposal

## Why

Photomerge is part of the ordinary File > Automate workflow tracked in #619.
Photographers need a panorama they can continue to edit, with separate
source layers and seam masks.

## What Changes

- Add File > Automate > Photomerge with explicit files or a folder, the six
  documented layouts, and controls for blend, vignette and geometric correction.
- Match overlapping images and create a new unsaved panorama with one named
  raster layer per source and editable masks when blending is enabled.
- Reuse the Auto-Align matching and transform code and Auto-Blend panorama seam
  code. Surface failed matches, skipped corrections, cancellation, and explicit
  work and output limits.
- Document the approximations in layout selection, focal length, matching and
  blending. The first release handles ordinary local raster inputs and partial
  panoramas, with transparent uncovered areas.

## Capabilities

### New Capabilities

- `document/photomerge` covers panorama sources, layout selection, layered
  output, optional corrections, and bounded cancellation.

### Modified Capabilities

None.

## Impact

The File > Automate menu, Qt dialog and worker bridge use the existing document
initialization and image-opening paths. The render crate hosts the panorama
planner and shares primitives with Auto-Align and Auto-Blend. Coverage uses
generated raster fixtures and offscreen Qt Test. No new dependencies are planned.
