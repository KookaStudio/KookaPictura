# Pictura Raw dialog parity and develop rendering

## Why

Opening a camera raw file in Pictura Raw showed a washed, low-contrast preview
next to Photoshop Camera Raw 9.7 for the same iPhone DNG and stored settings.
The dialog also opened at a small fixed size, exposed only eight of the ten
Camera Raw tabs, had no top tool strip, and its header did not name the
document and layer. Issue #1484 finishes those nits.

## What Changes

- Apply DNG `ProfileToneCurve` in linear ProPhoto and apply
  `BaselineExposure` before the colour clip; keep the shared Light tone-band
  weights clear of pure black so Shadows/Highlights do not wash the image.
- Open the dialog at about 90% of the main window height with a proportional
  width, centred and clamped to the screen, with a scrollable panel column.
- Title the dialog with the document filename and active layer name.
- Add the Camera Raw toolbar: working Zoom, Hand, White Balance and Color
  Sampler tools; disabled, documented parity gaps for Targeted Adjustment,
  Crop, Straighten, Rotate, Adjustment Brush, Graduated Filter, Radial Filter,
  Spot Removal and Red Eye.
- Add Presets and Snapshots tabs over the shared settings map, syncing every
  panel control when a preset or snapshot replaces the settings.

## Capabilities

### New Capabilities

- `ui/pictura-raw-dialog` covers the dialog header, startup geometry, toolbar
  tools, tabs, presets and snapshots.

### Modified Capabilities

- `codec/raw-develop` covers DNG profile tone curves and exposure before clip.
- `imaging/light-adjustment` covers the endpoint-preserving tone bands.

## Impact

The DNG reader and develop stage, the shared CPU/GPU Light tone kernel, the
ACR C++ controls and dialog, the raw-open and Filter entry paths, Qt Test
coverage, and the parity/roadmap trackers. No new dependencies.
