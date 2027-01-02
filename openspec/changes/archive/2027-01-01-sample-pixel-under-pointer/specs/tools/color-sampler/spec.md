## ADDED Requirements

### Requirement: Samplers sit on the pixel under the pointer

Placing or dragging a sampler SHALL put it on the pixel that contains the pointer, including the last half pixel at the right and bottom edges. The canvas SHALL draw its crosshair at the middle of that pixel and SHALL measure the area that grabs the sampler from there.

#### Scenario: A sampler lands on the clicked pixel [pps_marker]

- **WHEN** a sampler is placed past a pixel's middle with the Color Sampler or Shift-click with the Eyedropper, clicked again beside its crosshair, and dragged into the last half pixel of the canvas
- **THEN** it is stored on the clicked pixel, the second click adds no sampler, and the drag leaves it on the last pixel

#### Scenario: The crosshair marks the middle of the pixel [pps_crosshair]

- **WHEN** a sampler is placed near a pixel's corner at 1600%
- **THEN** its crosshair crosses at the middle of that pixel
