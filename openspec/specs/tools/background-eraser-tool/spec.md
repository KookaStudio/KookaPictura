# tools/background-eraser-tool Specification

## Purpose
The Background Eraser tool: erase to transparency by sampling a background
colour.

## Requirements

### Requirement: Background Eraser tool

The Background Eraser SHALL erase to transparency, at each dab, the pixels
within the tip that match a reference colour within the Tolerance, recording
exactly one "Background Eraser" history state per stroke that changed pixels.
Sampling SHALL take the reference from under the crosshair at every dab
(Continuous, skipping an already cleared pixel), from the first dab (Once), or
from the background colour (Background Swatch). Limits SHALL erase every match
in the tip (Discontiguous), only matches connected to the crosshair
(Contiguous), or connected matches not across a strong edge (Find Edges). With
Protect Foreground Color, pixels matching the foreground colour SHALL be kept.
It SHALL override Lock Transparency, SHALL turn the Background into a layer,
and SHALL refuse a layer whose pixels are locked.

#### Scenario: Cutting a subject out of its background

- **WHEN** the `background_eraser_tool` self-test drags down the sky of an opened image 4 px from a yellow subject
- **THEN** one "Background Eraser" state is recorded, the sky under the tip is transparent, and the subject and the far sky are kept

#### Scenario: Protecting the foreground colour

- **WHEN** a dab samples the background swatch while that colour is also the protected foreground
- **THEN** nothing is erased

### Requirement: Background Eraser edge colour extraction

The Background Eraser SHALL use the sampled background colour to remove an estimated background contribution from eligible partially erased edge pixels, reducing coloured fringes. The extraction SHALL be deterministic and bounded; it is an approximation of the closed Adobe algorithm. It SHALL respect the selection, brush footprint, limits and foreground protection, and SHALL NOT alter fully protected or untouched pixels.

#### Scenario: Extracting a mixed edge [eraser_edge]
- **WHEN** a background-coloured dab partially erases a pixel containing a mixture of the sampled background and a distinct foreground
- **THEN** the remaining pixel contains less sampled background colour, with valid channels and reduced alpha

#### Scenario: Protected and untouched pixels [eraser_edge_protect]
- **WHEN** a dab encounters protected foreground and pixels outside its selection or footprint
- **THEN** those pixels retain their original colour and alpha

### Requirement: Background Eraser tablet controls

The Background Eraser brush options SHALL provide independent Size and Tolerance controls with Off, Pen Pressure and Stylus Wheel choices, defaulting to Off. Per dab, the chosen normalized input SHALL scale the configured size or tolerance, clamped to its valid range. Off and input without the relevant tablet value SHALL use the configured value. Changing input during a stroke SHALL update subsequent dabs. The airbrush wheel SHALL use the supported Qt tablet tangential-pressure input, distinguishing an available zero from an unavailable value.

#### Scenario: Independent size control [eraser_size_pose]
- **WHEN** Size is controlled by pressure or stylus wheel and that input changes between dabs
- **THEN** the footprint changes with the selected input while tolerance remains governed by its own control

#### Scenario: Independent tolerance control [eraser_tolerance_pose]
- **WHEN** Tolerance is controlled by pressure or stylus wheel and that input changes between dabs
- **THEN** the colour range changes with the selected input while size remains governed by its own control

#### Scenario: Off and mouse input [eraser_pose_default]
- **WHEN** either control is Off or its input is unavailable
- **THEN** its configured value is used and existing mouse behavior is preserved

#### Scenario: Options round trip [eraser_pose_options]
- **WHEN** each control is changed in the brush options and the tool is revisited
- **THEN** its selected choice is shown and used independently

#### Scenario: Tablet wheel event reaches the dab [eraser_wheel_event]
- **WHEN** tablet events report supported zero and nonzero tangential pressure, followed by an event without that capability
- **THEN** successive dabs use the actual supported values and neutral fallback only for unavailable input

#### Scenario: Physical tablet controls [eraser_tablet_hardware]
- **WHEN** a pressure-capable stylus and a compatible airbrush wheel control Background Eraser size or tolerance during real strokes
- **THEN** the selected controls respond to the physical input and mouse input retains its configured values
