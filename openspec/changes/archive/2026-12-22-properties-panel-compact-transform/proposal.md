## Why

The Properties panel's pixel-layer page spread its fields across the panel: X/Y
sat far from W/H, Align and Distribute stacked, and the Canvas section's four
fields stretched to the panel's width. Rotating from the panel turned the layer
about its top-left corner, which could swing it off the canvas. The Angle field
read 0 after every commit, and W/H/X/Y read the layer's stored buffer, which
keeps transparent padding after a rotation, so a typed size scaled by the wrong
ratio. Issue #1945 asks for a compact, aligned panel with a circular angle
picker that shows the layer's actual rotation.

## What Changes

- Pack the Transform section into W/H, X/Y, and an angle column holding a
  circular angle picker over an unlabelled angle box; the flips sit under H.
- Put Align and Distribute on one row, Align To below them, and the Canvas
  section's Mode and depth beside its W/H. Each section gets a full-width
  header band and muted captions.
- Rotate about the layer's centre. Read W/H/X/Y from the box a Free Transform
  session on the layer starts from, and move by a typed X/Y's difference from
  the shown box.
- Show the layer's rotation after commit: the panel remembers the angle against
  the history step its commit made, so a typed angle is absolute and undo,
  redo, a replaced branch, or an edit elsewhere read correctly.

## Capabilities

### Modified Capabilities

- `ui/properties-panel-pixel-layer`: Transform section geometry, angle picker,
  rotation about the centre, the angle readout, and the compact section layout.
