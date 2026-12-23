## Context

The Info panel (`panels/info_panel.cpp`) has a 2×2 grid: two colour blocks, an
X/Y block, and a W/H block. The Ruler mode already swaps the top-right block
for A/L/D2 by deleting and rebuilding it, which also resets its colour mode to
CMYK. Tools draw their drag feedback on the canvas (`setDragSizeHint`), but that
is display text only, and `image_view.h` sits at the 1200-line cap.

## Goals / Non-Goals

- Goals: live gesture geometry for the tools issue #1971 lists, in the chosen
  measurement unit, cleared when the gesture ends.
- Non-goals: readouts while a Free Transform session is idle (only during a
  handle drag), Perspective Crop, the Path Selection tools, before/after
  adjustment readouts (#516's other criteria).

## Decisions

- **Push from the tool, through `ToolServices`.** A `GestureReadout` value
  (`gesture_readout.h`) carries a kind and the gesture's own geometry in
  document pixels: Box (size), Crop (size and angle), Line (start and delta),
  or Transform (no payload; the panel reads the session). Tools call
  `ctx.setGestureReadout()` where they already update their canvas feedback,
  so the readout is the gesture's real geometry (constrained, snapped, ratio
  fitted) rather than a raw pointer delta. The canvas header is at its cap, so
  the channel lives on the controller.
- **The controller owns clearing.** `ToolController` clears the readout after
  every release, on a tool change, and on a cancelled session, so no tool can
  leave a stale readout. It emits `gestureReadoutChanged` only when the value
  changes; the frame forwards it to the Info panel.
- **Transform values come from the session.** The panel reads
  `transform_width_pct`, `transform_height_pct`, `transform_angle_degrees`,
  and the skew getters, the same values the options bar shows, so the two never
  disagree.
- **One measure block, shown in place of the colour block.** The top-right cell
  holds the colour readout and a measure readout; Ruler mode and the Crop,
  Line, and Transform kinds show the measure readout with their keys, Box
  leaves the colour readout up. Rows are rebuilt only when the keys change, so
  a pointer move allocates nothing, and the colour readout keeps its mode.
- **Angle convention.** A is counter-clockwise positive from the +X axis on
  screen (`atan2(-ΔY, ΔX)`), as the Ruler's A reads. D is in pixels with one
  decimal, or the chosen unit, as the Ruler's L is.

## Risks / Trade-offs

- The Line, Pen, Gradient, and Move readouts restate geometry the tool already
  computes; a tool that changes its constraint must update its readout call.
  The suite drives each tool through the canvas to catch drift.
- `info_panel.cpp` is near the code cap, so the gesture formatting lives in
  `panels/info_panel_gesture.cpp`.
