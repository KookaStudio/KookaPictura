## MODIFIED Requirements

### Requirement: Refine an HDR merge in a full-screen preview

The HDR preview SHALL use a full-screen dialog with the image on the left, controls and confirmation on the right, and a horizontally scrollable strip of source thumbnails below. Advanced lighting controls and the editable luminance curve SHALL have separate tabs.

#### Scenario: Toggle HDR source inclusion

- **WHEN** at least three source files have been accepted and the preview opens
- **THEN** all sources SHALL initially be included and represented by checked thumbnails
- **AND** excluding a source SHALL hide its temporary layer and recompute the preview from the remaining sources
- **AND** with two included sources the checked boxes SHALL be disabled while excluded sources remain available to restore
- **AND** accepting SHALL merge the included sources only and canceling SHALL discard the temporary stack

#### Scenario: Edit the HDR tone curve

- **WHEN** the Curve tab opens
- **THEN** the graph SHALL show the input luminance histogram and start at identity
- **AND** users SHALL be able to insert and move points, enter the selected point's input and output percentages, mark the selected interior point as a corner so the curve is angular there while the other points stay smooth, and reset the curve
- **AND** the curve SHALL map native float luminance continuously through display white and preserve highlight headroom
- **AND** loading a legacy scalar-curve preset SHALL reproduce its prior tone adjustment and Reset SHALL clear it

#### Scenario: Tone presets keep per-point corners [merge_corner_presets]

- **WHEN** a preset with per-point `toneCorners` flags is loaded, and an older
  preset with three tone points and `toneCorner: true` is loaded
- **THEN** the first restores each point's flag and the second marks every
  interior point a corner
- **AND** saving a preset SHALL write the per-point `toneCorners` flags and
  also the whole-curve `toneCorner` flag, true when any point is a corner, so
  an older build still opens it
