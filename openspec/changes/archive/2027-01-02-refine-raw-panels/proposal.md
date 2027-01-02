## Why

#473 follow-up addresses reference differences in control layout, zoom behavior and editing feedback across Pictura Raw.

## What Changes

- Align panel surfaces, clipping controls, icons, slider tracks and Lens layout with the supplied references.
- Use three draggable region boundaries for parametric curves and editable point coordinates.
- Integrate preview resolution, zoom and pan with the existing navigation conventions and use icon-based preview actions.

## Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog` updates controls and preview interactions.
- `codec/pictura-raw` relocates clipping toggles from the bottom bar to the histogram.

## Impact

Raw dialog, preview path, original icon assets, Qt tests and feature trackers.
