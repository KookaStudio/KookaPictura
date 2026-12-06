# Proposal

## Why

Issue #309: the Crop tool has no visible or adjustable pivot. The straighten
preview always rotates about the crop box centre, so a user cannot choose the
point the crop box and its content turn around. CS6 exposes a pivot marker that
can be dragged, with the nine box anchors as snap targets.

## What Changes

- Draw a pivot marker on every shown crop box, starting at the box centre.
- In the active crop state, press the marker and drag it anywhere; the pivot
  snaps to the nine crop-box anchors (four corners, four edge midpoints, the
  centre) within a screen-pixel threshold.
- Keep the pivot at its image position when the box is moved or resized, so
  repositioning the box leaves the content in place.
- Rotate the content (Classic: the box) about the pivot instead of the box
  centre, and use the pivot for the straighten commit.
- Changing the aspect ratio on the options bar scales the active box about the
  pivot instead of anchoring the opposite corner.
- Show a pivot cursor over the marker and record the pivot in the crop session,
  so tool Undo/Redo restores it.
- **BREAKING**: none.

## Capabilities

- Added `tools/crop-straighten`: Crop pivot marker and drag, Crop pivot
  snapping, Crop pivot rotation and aspect ratio.
- Modified `tools/crop-straighten`: Straighten model, Crop pointer cursors.
