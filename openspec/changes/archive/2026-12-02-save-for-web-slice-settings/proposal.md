# Proposal

## Why

Save for Web currently exports all slices with one format and optimization.
Users need to optimize and save individual slices, reuse output settings,
and include the names and link metadata stored in a PSD or PSB.

## What Changes

- Select slices in Save for Web, apply independent optimization settings, and
  offer All Slices or Selected Slices in Save Optimized As. GIF and PNG-8
  slices can link or unlink their palette and dither.
- Provide saveable and loadable output settings that affect HTML/CSS layout,
  markup and image filenames and placement.
- Carry slice names, URLs and alt text through PSD/PSB and emit them in web
  output. Canvas authoring and structural slice operations remain tracked by
  #543.
- Add Web Snap to indexed optimization and load and save ACO palettes using
  the existing swatch codec.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interop/save-for-web` defines slice optimization, Web Snap and ACO support.
- `interop/web-slice-export` defines scope, metadata and reusable output settings.

## Impact

Save for Web and Save Optimized As, the slice record and image-resource
codec, and the HTML/CSS and indexed palette encoders. Existing Qt settings
and swatch codecs remain the persistence and interchange seams.
