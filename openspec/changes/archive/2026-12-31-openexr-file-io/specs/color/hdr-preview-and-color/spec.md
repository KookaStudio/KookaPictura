## ADDED Requirements

### Requirement: Profiled 32-bit documents convert to the display in float

The canvas of a 32-bit RGB or Grayscale document that has a working profile
SHALL be converted from that profile to sRGB in floating point and rounded to
8 bits once.

#### Scenario: Linear shadows [hdr-display-precision]

- **WHEN** a document with a linear profile holds a smooth ramp in the deep shadows
- **THEN** the canvas SHALL show every sRGB level in the ramp's range instead of steps
