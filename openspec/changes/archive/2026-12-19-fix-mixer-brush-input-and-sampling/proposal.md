## Why

Mixer Brush Size Control updates the options but leaves the dab diameter fixed. Alt-click samples the full bounding square, so opaque pixels beyond the brush tip can replace the loaded paint.

## What Changes

- Apply Pen Pressure and Stylus Wheel to Mixer Brush dab diameter.
- Sample the visible composite through the current tip coverage and bound temporary sampling storage.

## Capabilities

- Modified: `tools/mixer-brush-tool`

## Impact

Mixer Brush stroke dispatch, the Alt-click bridge, and the engine and Qt regression fixtures.
