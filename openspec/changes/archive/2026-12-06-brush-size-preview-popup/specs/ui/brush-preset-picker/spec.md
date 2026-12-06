## ADDED Requirements

### Requirement: Brush size preview while the picker is open

Opening the Brush Preset picker SHALL show the brush-size outline on the active
canvas at the last image-space pointer position seen inside the canvas, falling
back to the canvas centre when no such position has been recorded. While the
picker is open, changing Size or Hardness SHALL refresh the outline from that
position even when the pointer is on the picker, and moving the pointer from the
canvas onto the picker SHALL NOT clear it. Closing the picker SHALL clear the
outline. The outline's diameter SHALL be the current brush size and SHALL stay
scaled by the canvas zoom.

#### Scenario: Opening shows the ring at the last canvas pointer position

- **WHEN** the Brush has hovered at an image position and the Brush Preset
  picker is opened
- **THEN** the canvas shows the brush outline at that image position with the
  current brush diameter

#### Scenario: Opening without a known pointer uses the canvas centre

- **WHEN** the Brush Preset picker is opened before the pointer has been inside
  the canvas
- **THEN** the canvas shows the brush outline at the canvas centre

#### Scenario: Size changes update the ring live

- **WHEN** the picker is open and its Size control is changed
- **THEN** the canvas outline's diameter follows the new size without a pointer
  move over the canvas

#### Scenario: Hardness changes keep the ring live

- **WHEN** the picker is open and its Hardness control is changed
- **THEN** the canvas outline remains visible at the retained position with the
  current size

#### Scenario: Moving onto the picker keeps the ring

- **WHEN** the picker is open, the ring is showing, and the pointer leaves the
  canvas for the picker
- **THEN** the ring stays visible at the retained position

#### Scenario: Closing clears the ring

- **WHEN** the picker closes
- **THEN** the canvas brush outline is cleared
