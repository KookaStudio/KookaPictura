## Why

Properties (#1672) needs to fit a narrow dock while preserving editing, target selection and undo. The supplied CC references group masks behind one header button and keep footer actions visible.

## What Changes

Use compact contextual pages for Document, Pixel Layer, adjustments and Masks. Keep unavailable actions disabled, provide accessible labels and follow Layers selections.

## Capabilities

### New Capabilities
- ui/compact-properties covers compact page layouts and Shape Path.

### Modified Capabilities
- ui/adjustment-properties-targets groups mask switches.
- ui/properties-panel-masks provides mask creation from the empty state.
- ui/properties-panel-pixel-layer uses the same header and opens Document for a background.

## Impact

Qt Properties and Layers, adjustment widgets, presentation tests and trackers. Existing editing APIs supply document changes.
