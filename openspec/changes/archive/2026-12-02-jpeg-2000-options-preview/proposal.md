# JPEG 2000 options preview

## Why

JPEG 2000 Save As currently exposes only a small profile or metadata-loss prompt, so the user has no image preview or coherent options surface after selecting the destination.

## What Changes

- Present a resizable, application-window-sized JPEG 2000 options dialog after the path picker for JP2 and J2K, with a large bounded image preview, zoom and a compact settings rail in Pictura's style.
- Integrate the existing JP2 profile choice into that dialog without changing its default or producing a second profile prompt. Integrate the applicable J2K metadata-loss notice and its accept/cancel decision into the same dialog.
- Do not add quality, codec or metadata controls that the existing encoder does not support.

## Capabilities

### New Capabilities

- None.

### Modified Capabilities

- `interop/jpeg-2000-file-io`: add the options-preview behavior to the existing save workflow.

## Impact

The Qt save coordinator, a new dialog and Qt Test cases change. The existing encoder, save routing and retained launcher stay unchanged. Preview sampling uses the existing bounded streaming display preview and painting uses the viewport without allocating a zoom-sized raster.
