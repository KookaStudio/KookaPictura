## Why

Pasting red into a coated CMYK document shows a different colour after PSD reopen (#1968). File > Place already displays the destination profile's result immediately.

## What Changes

Map clipboard pixels through the destination CMYK profile during paste and retain the resulting plates for save. Preserve existing paste placement, masks, alpha and other document modes.

## Capabilities

### Modified Capabilities

- `document/placed-cmyk-gamut` extends the existing colour and save rules to pasted raster pixels.

## Impact

Only the render engine changes. Paste and CMYK support already appear in the trackers. Feature coverage stays the same.
