## Why

The Info panel's geometry blocks show the cursor position and the committed
selection's size, and nothing else outside the Ruler tool. CS6 fills them with
the live geometry of the gesture in progress: a marquee's size, the crop box
and its rotation, a line's start, offset, angle, and length, and a Free
Transform's scale, rotation, and skew (`docs/02-ui-ux/panels/info-panel.md`,
readout grid and criterion 3). Issue #1971 (child of #516) asks for these.

## What Changes

- Tools publish a structured gesture readout (Box, Crop, Line, or Transform)
  through the tool services while a drag is in progress; the controller clears
  it when the drag ends, the tool changes, or the session is cancelled.
- Marquee and Zoom marquee drags show the marquee's W/H.
- Crop drags show the crop box's W/H and its angle of rotation.
- Line, Pen handle, Gradient, Move, and selection-move drags show the start
  X/Y, ΔX/ΔY, angle (A), and distance (D).
- Free Transform handle drags show W/H as percentages, the angle (A), and the
  horizontal (H) and vertical (V) skew, the same values as the options bar.
- Lengths follow the panel's measurement unit and the system numeric locale.
  When no gesture is in progress the panel returns to the cursor X/Y, the
  selection W/H, and the colour readout it showed before.
- The top-right colour readout keeps its chosen colour mode and depth across
  Ruler mode and gesture readouts, instead of resetting to CMYK.

## Capabilities

### New Capabilities

- `ui/info-gesture-readouts`: live gesture geometry in the Info panel.

### Modified Capabilities

- `ui/info-histogram-panel`: leaving Ruler mode restores the top-right colour
  readout as it was, not always CMYK.
