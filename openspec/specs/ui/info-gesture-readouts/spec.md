# ui/info-gesture-readouts Specification

## Purpose
Live geometry of the drag in progress in the Info panel: marquee, zoom, and crop size and angle, the start, offset, angle, and distance of line-like drags, and Free Transform scale, angle, and skew.

## Requirements

### Requirement: Info marquee and zoom readouts

While a Rectangular or Elliptical Marquee drag or a Zoom tool marquee drag is
in progress, the Info panel's W/H block SHALL show the width and height of the
marquee the drag will produce, after its constraints, in the panel's
measurement unit. The X/Y block SHALL keep following the pointer and the
top-right block SHALL stay the colour readout.

#### Scenario: A marquee drag shows its size [igr_marquee]

- **WHEN** a Rectangular Marquee drag runs from (10, 20) to (70, 50) on a
  document measured in pixels
- **THEN** during the drag the W/H block reads 60 × 30 and the X/Y block reads
  70, 50

#### Scenario: A zoom marquee shows its size [igr_zoom_marquee]

- **WHEN** a Zoom tool drag runs from (10, 20) to (90, 60)
- **THEN** during the drag the W/H block reads 80 × 40

### Requirement: Info crop readouts

While a Crop box is being drawn, resized, moved, or rotated, the Info panel's
W/H block SHALL show the crop box's width and height in the panel's measurement
unit, and the top-right block SHALL show the box's angle of rotation (A) in
degrees with one decimal, as the canvas angle readout reports it.

#### Scenario: Resizing a crop box [igr_crop]

- **WHEN** a Crop drag on a 200 × 160 document moves the box's right edge from
  x 200 to x 120
- **THEN** during the drag the W/H block reads 120 × 160 and the top-right block
  reads A `0.0°`

#### Scenario: Rotating a crop box [igr_crop_rotate]

- **WHEN** a drag outside a crop box's corner rotates the box
- **THEN** the top-right block's A matches the angle the canvas readout shows

### Requirement: Info line and move readouts

While a Line tool drag, a Pen tool handle drag, a Gradient drag, a Move tool
drag, or a selection-move drag is in progress, the Info panel SHALL show the
drag's start point in the X/Y block, the change in X and Y in the bottom-right
block under the keys ΔX and ΔY, and the angle (A) and distance (D) in the
top-right block. A SHALL be measured counter-clockwise from the positive X axis
on screen, in degrees with one decimal. D SHALL be the straight-line length
from start to end, with one decimal in pixels or in the panel's measurement
unit otherwise. The start point SHALL be measured from the ruler origin.

#### Scenario: A line drag [igr_line]

- **WHEN** a Line tool drag runs from (10, 10) to (40, 50) on a document
  measured in pixels
- **THEN** during the drag X/Y reads 10, 10, ΔX/ΔY reads 30 × 40, and the
  top-right block reads A `-53.1°` and D `50.0`

#### Scenario: A gradient drag [igr_gradient]

- **WHEN** a Gradient drag runs from (10, 10) to (40, 50)
- **THEN** during the drag X/Y reads 10, 10, ΔX/ΔY reads 30 × 40, and the
  top-right block reads A `-53.1°` and D `50.0`

#### Scenario: A pen handle drag [igr_pen]

- **WHEN** a Pen tool press at (10, 10) drags its handle out to (40, 10)
- **THEN** during the drag X/Y reads 10, 10, ΔX/ΔY reads 30 × 0, and the
  top-right block reads A `0.0°` and D `30.0`

#### Scenario: A Move tool drag [igr_move]

- **WHEN** a Move tool drag of a layer runs from (150, 140) to (186, 158)
- **THEN** during the drag X/Y reads 150, 140, ΔX/ΔY reads 36 × 18, and the
  top-right block reads A `-26.6°` and D `40.2`

#### Scenario: Moving a selection outline [igr_selection_move]

- **WHEN** a marquee tool drag starts inside a selection at (30, 30) and runs
  to (60, 30)
- **THEN** during the drag X/Y reads 30, 30, ΔX/ΔY reads 30 × 0, and the
  top-right block reads A `0.0°` and D `30.0`

#### Scenario: Readouts follow the measurement unit [igr_units]

- **WHEN** the panel measures in inches on a 72 ppi document and a Line drag
  runs from (0, 0) to (72, 0)
- **THEN** X/Y reads 0.00, 0.00, ΔX reads 1.00, and D reads 1.00

#### Scenario: Readouts use the numeric locale [igr_locale]

- **WHEN** a Line drag runs from (10, 10) to (40, 50) under a comma-decimal
  numeric locale
- **THEN** the top-right block reads D `50,0`

### Requirement: Info Free Transform readouts

While a Free Transform handle drag is in progress, the Info panel's
bottom-right block SHALL show the transform's width and height as percentages
with one decimal, and the top-right block SHALL show its angle (A), horizontal
skew (H), and vertical skew (V) in degrees with one decimal. The values SHALL be
the ones the Free Transform options bar shows.

#### Scenario: Scaling in Free Transform [igr_transform]

- **WHEN** a Free Transform handle drag doubles a layer's width
- **THEN** during the drag W/H reads `200.0%` × `100.0%` and the top-right block
  reads A `0.0°`, H `0.0°`, V `0.0°`, matching the options bar

#### Scenario: Skew in Free Transform [igr_transform_skew]

- **WHEN** a Free Transform session has a 10° horizontal skew and a handle drag
  is in progress
- **THEN** the top-right block reads H `10.0°`

### Requirement: Info gesture readouts clear when the gesture ends

When the drag ends, the active tool changes, or the tool session is cancelled,
the Info panel SHALL leave the gesture readouts: the X/Y block SHALL follow the
pointer, the bottom-right block SHALL read W/H from the selection, and the
top-right block SHALL return to the colour readout with the colour mode and
depth it had before the gesture.

#### Scenario: Release restores the idle readouts [igr_idle]

- **WHEN** the top-right block reads Lab, a Line drag runs and is released, and
  a 40 × 30 selection exists
- **THEN** the top-right block reads Lab, the bottom-right block reads W/H
  40 × 30, and X/Y follows the pointer

#### Scenario: Changing tool mid-drag clears the readouts [igr_tool_change]

- **WHEN** the active tool changes while a Line drag is in progress
- **THEN** the top-right block is the colour readout and the bottom-right block
  reads W/H
