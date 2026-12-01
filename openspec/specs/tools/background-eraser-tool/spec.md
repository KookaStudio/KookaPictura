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

### Requirement: Background Eraser brush popup

With Background Eraser active, the brush-tip control and a canvas right-click SHALL open the same native brush picker. It SHALL expose Size, Hardness, Spacing, Angle, Roundness and the existing independent Size and Tolerance control menus, using shared brush and eraser options. Edits SHALL affect the next stroke, respect existing ranges and survive reopening or switching tools. Other tools SHALL retain their existing picker and context-menu behavior.

#### Scenario: Canvas and bar open the same picker [bg_popup_routes]
- **WHEN** the user opens brush settings from the Background Eraser options bar and from a canvas right-click
- **THEN** both entry points show the same current options and preserve normal popup dismissal

#### Scenario: Brush geometry remains shared [bg_popup_geometry]
- **WHEN** Size, Hardness, Spacing, Angle or Roundness changes in the picker or through shared brush options
- **THEN** both surfaces show the current values and a subsequent Background Eraser stroke uses the updated tip

#### Scenario: Other tools retain their picker [bg_popup_scope]
- **WHEN** a different brush tool is selected or a different canvas context menu is requested
- **THEN** its existing controls and context-menu behavior remain available without Background Eraser-only controls

### Requirement: Background Eraser sampling buttons

The options bar SHALL provide three distinct, palette-tinted, keyboard-accessible and labelled icon buttons for Continuous, Once and Background Swatch. Exactly one SHALL be selected, reflecting the current sampling option, and activating a button SHALL use that corresponding existing sampling mode for subsequent strokes. Changes from restored or external options SHALL be reflected by the controls.

#### Scenario: Selecting the sampling mode [bg_sampling_buttons]
- **WHEN** each sampling icon is activated by mouse or keyboard
- **THEN** exactly that icon is selected and the next stroke uses its corresponding mode

#### Scenario: Restoring the sampling mode [bg_sampling_sync]
- **WHEN** the sampling option changes externally, is restored, or the tool is revisited
- **THEN** the selected icon reflects the model without changing its value

### Requirement: Background Eraser size pressure override

The options bar SHALL expose an accessible Size pressure icon synchronized with the picker's Size control. Enabling it SHALL force Pen Pressure for Size and remember the previous non-pressure Size mode; disabling it SHALL restore that mode. Selecting a Size mode in the picker SHALL update the icon. The Tolerance control and other tools' forced-pressure setting SHALL remain independent; missing tablet input SHALL retain the existing neutral fallback.

#### Scenario: Pressure toggle preserves prior size mode [bg_pressure_restore]
- **WHEN** Size is Off or Stylus Wheel and the pressure icon is enabled and then disabled
- **THEN** Pen Pressure is used while enabled and the previously selected mode is restored afterward

#### Scenario: Picker and pressure icon stay synchronized [bg_pressure_sync]
- **WHEN** Size control changes through the picker, an external update or restored settings
- **THEN** the icon reflects Pen Pressure exactly and Tolerance and the shared Brush pressure override remain unchanged

#### Scenario: Serialized dynamics remain complete [bg_options_persist]
- **WHEN** tool options containing distinct Size and Tolerance control values are serialized and restored
- **THEN** both fields round-trip independently and the exhaustive persistence table includes them

### Requirement: Background Eraser sampling hotspot

While Background Eraser displays its brush outline, it SHALL draw a small contrasting hotspot centred on the image position sampled by the tool. The marker SHALL track canvas zoom, offset, rotation and device scale and remain visible for small tips. It SHALL disappear when the brush outline is hidden or another tool is active without altering other tools' cursor behavior.

#### Scenario: Marker identifies the sampled point [bg_hotspot_position]
- **WHEN** the pointer moves with Background Eraser active on a zoomed, translated or rotated canvas, including a small tip
- **THEN** the marker is visible at the image coordinate used for the next sample and the outline retains the brush diameter

#### Scenario: Marker follows cursor ownership [bg_hotspot_scope]
- **WHEN** the tool changes, the pointer leaves, panning starts or the brush outline is otherwise suppressed
- **THEN** the Background Eraser marker disappears and unrelated tools retain their existing cursors
