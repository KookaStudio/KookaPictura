# Proposal

## Why

The Background Eraser leaves sampled background colour in partially erased edge pixels and does not expose the documented size and tolerance tablet controls. Issue #549 also reports missing Magic Eraser Background conversion, but the current application already performs it and needs explicit regression coverage.

## What Changes

- Extract an estimated sampled background contribution from partially erased edge pixels, using a deterministic approximation of Adobe's closed algorithm.
- Expose independent Off, Pen Pressure and Stylus Wheel controls for Background Eraser size and tolerance and apply live tablet input throughout the stroke.
- Cover Magic Eraser Background conversion, atomic history, cancellation and no-op behavior on both execution paths, preserving existing lock behavior.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/background-eraser-tool`: edge colour extraction and tablet controls.
- `tools/magic-eraser-tool`: specify and cover compound Background conversion and no-op semantics.

## Impact

Paint engine, tablet input and eraser options bridge and Qt UI, plus engine and Qt tests. No new dependency or PSD format is needed.
