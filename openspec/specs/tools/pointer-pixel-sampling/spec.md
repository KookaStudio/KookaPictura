# tools/pointer-pixel-sampling Specification

## Purpose
Which document pixel a sampling tool reads, and where source points and markers land, for a pointer position.

## Requirements

### Requirement: Sampling tools read the pixel under the pointer

At any zoom, a tool that samples a color from the canvas SHALL read the document pixel that contains the pointer, where pixel n covers positions from n up to but not including n + 1. This SHALL be the pixel the Info panel reports. It SHALL apply to the Eyedropper, temporary Eyedropper sampling from painting tools, the HUD color picker, Mixer Brush loading, and the canvas eyedroppers of the Color Picker, Color Range, Replace Color and Hue/Saturation, including the Hue/Saturation on-image adjustment. A sample averaged over an area SHALL be centered on that pixel.

#### Scenario: Eyedropper agrees with the Info panel [pps_eyedropper]

- **WHEN** the Eyedropper clicks or drags to positions before and past a pixel's middle, at 100% and 800%, with Point Sample and 3 by 3 Average
- **THEN** the foreground is the sample centered on the pixel that contains the pointer and equals the Info panel readout

#### Scenario: Last half pixel at the canvas edge [pps_edge]

- **WHEN** the Eyedropper clicks in the last half pixel at the right or bottom edge, and then just outside the canvas
- **THEN** the click inside samples the last pixel and the click outside leaves the foreground unchanged

#### Scenario: Alt sampling with painting tools [pps_alt]

- **WHEN** a painting tool with temporary Eyedropper sampling, or the Mixer Brush, is Alt-clicked past a pixel's middle
- **THEN** the color comes from the pixel under the pointer

#### Scenario: HUD color picker sampling [pps_hud]

- **WHEN** the HUD color picker is open and Alt is held with the pointer past the middle of the last pixel of a red area
- **THEN** the candidate color is red

#### Scenario: Dialog eyedroppers [pps_dialogs]

- **WHEN** the Color Picker, Color Range, Replace Color or Hue/Saturation samples the canvas past a pixel's middle, including in the last half pixel at an edge
- **THEN** the sample is the pixel under the pointer

### Requirement: Source points use the pixel under the pointer

Alt-click with the Clone Stamp or Healing Brush SHALL set the source to the pixel that contains the pointer. A stroke SHALL measure the source offset from the pixel that contains the pointer at its start, and the clone overlay SHALL use the same pixel.

#### Scenario: Source and stroke positions inside a pixel [pps_source]

- **WHEN** the source is set past a pixel's middle and a stroke starts anywhere inside another pixel
- **THEN** the offset is the distance between those two pixels, and the overlay does not shift while the pointer stays inside one pixel

### Requirement: Notes and Count marks keep the nearest corner

Notes and Count marks SHALL be placed on the pixel corner nearest the pointer.

#### Scenario: Note and Count mark past a pixel's middle [pps_note]

- **WHEN** the Note tool and the Count tool click past a pixel's middle
- **THEN** each mark is stored at the nearest corner
