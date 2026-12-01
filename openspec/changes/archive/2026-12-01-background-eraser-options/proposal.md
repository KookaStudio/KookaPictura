# Proposal

## Why

The Background Eraser's right-click currently does not open its brush options, its sampling mode is a text menu, and the brush outline does not identify the sampled hotspot. These gaps make the existing eraser controls and sampling behavior hard to discover and use.

## What Changes

- Route a canvas right-click to the existing shared brush picker, with Background Eraser controls for Size, Hardness, Spacing, Angle, Roundness, Size control and Tolerance control.
- Replace the Background Eraser's Sampling menu with three accessible, exclusive, palette-tinted icon buttons for Continuous, Once and Background Swatch.
- Add a Size pressure toggle synchronized with the picker while retaining the previous non-pressure Size mode and independent Tolerance control.
- Draw a small hotspot on the Background Eraser brush outline at the actual sample location.
- Extend the exhaustive tool-options persistence fixture for both existing dynamics fields and provide opt-in screenshot capture for later visual verification.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/background-eraser-tool`: picker and canvas access, sampling buttons, pressure control synchronization, and hotspot cursor.

## Impact

Qt shell options, shared brush picker, eraser handler, cursor overlay and Qt Test suites. Use the existing shared options and icon system; add no dependency and preserve the existing tested launcher until a later authorized build.
