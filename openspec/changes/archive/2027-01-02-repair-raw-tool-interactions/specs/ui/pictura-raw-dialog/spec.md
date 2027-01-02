## ADDED Requirements

### Requirement: Sampling and targeted adjustments
The Raw preview SHALL map color samples to the rendered image, keep sample identities consistent and apply targeted edits to the requested control.

#### Scenario: White balance direction [raw_wb_casts]
- **WHEN** neutral, red, blue and green casts are sampled
- **THEN** neutral leaves settings unchanged and signed temperature or tint corrections stay within the slider limits

#### Scenario: Sampler lifecycle [raw_sampler_lifecycle]
- **WHEN** nine samples are placed, another is attempted, a sample is moved and the image is edited
- **THEN** pins and readouts number from one, no tenth pin appears, values follow current pixels and samples can be removed or cleared

#### Scenario: Targeted drag [raw_targeted_drag]
- **WHEN** a horizontal or vertical drag targets a tone with custom splits or a color in HSL or grayscale
- **THEN** right and up increase the matching control and opposite drags decrease it, using the edited splits and pre-grayscale hue

### Requirement: Editing local corrections
The Raw tools SHALL let the user revisit individual corrections and update only the selected correction. Preview and final processing MUST use the same local parameters.

#### Scenario: Correction selection [raw_pin_selection]
- **WHEN** a neutral stroke is selected, given exposure, moved and deleted among other corrections
- **THEN** the same pin is edited in place, the result updates and unrelated corrections survive deletion

#### Scenario: Contextual options [raw_tool_context]
- **WHEN** the user switches between red eye, spot, brush, graduated and radial tools
- **THEN** eye controls only appear for red eye, relevant feather controls are editable and unrelated hidden settings do not leak across tools

#### Scenario: Brush mask [raw_brush_mask]
- **WHEN** a stroke longer than 512 samples is painted, extended and partially erased
- **THEN** the endpoint survives, additive and erase strokes affect one selected mask and the overlay can be hidden without changing output

#### Scenario: Brush strength [raw_brush_strength]
- **WHEN** flow, density and Auto Mask are applied to a stroke crossing a color edge
- **THEN** flow controls buildup, density limits coverage and Auto Mask reduces spill across the edge

#### Scenario: Graduated end weights [raw_gradient_direction]
- **WHEN** a new graduated filter is dragged across a uniform image and reopened
- **THEN** the press end receives full effect and the release end is clear, with the same orientation after reload

#### Scenario: Filter refinement [raw_filter_refinement]
- **WHEN** a gradient is repositioned and a radial ellipse is resized, rotated and inverted, then brushed
- **THEN** the revised boundaries and brush refinements affect only the intended regions

#### Scenario: Spot source [raw_spot_source]
- **WHEN** a brushed spot or circle is edited in Heal and Clone modes and the sample source is repositioned
- **THEN** the selected source, feather and opacity affect the result and visualizing spots only changes the display

#### Scenario: Eye controls [raw_eye_controls]
- **WHEN** a user edits human pupil size and darkness and places a pet eye catchlight
- **THEN** the selected region reflects its eye type and settings without changing neighboring pixels

#### Scenario: Range filters [raw_range_filters]
- **WHEN** the user limits a local mask by color or luminance and the source has no valid depth data
- **THEN** only matching colors or luminance receive the effect and depth selection is unavailable

### Requirement: Comparison and tool shortcuts
The preview SHALL offer directly selectable comparison layouts alongside the stacked-first cycle and support shortcuts without intercepting text edits.

#### Scenario: Comparison menu [raw_compare_menu]
- **WHEN** the user holds the comparison button, chooses either split orientation, zooms and pans
- **THEN** the menu offers single, both paired and both split layouts, with complementary views aligned at the divider and the 3200% manual limit preserved

#### Scenario: Navigation bindings [raw_navigation_keys]
- **WHEN** the user cycles with Q and Y, reverses with Shift+Q and toggles P, U, O and fullscreen
- **THEN** the existing stacked-first cycle, preview, clipping warnings and fullscreen follow the commands while focused editors retain their text input

#### Scenario: Tool bindings [raw_tool_keys]
- **WHEN** the user activates Zoom, Hand, white balance, sampler, targeted, crop, straighten, spot, red eye, brush and both filters by keyboard
- **THEN** the active tool and options agree, rotation keys turn the image, bracket keys resize an active brush and Delete removes only the selected pin

### Requirement: Raw source specific tools
The dialog SHALL reserve crop, straighten and rotation for Raw sources and expose sample formats and local effects in both modes.

#### Scenario: Geometry in Raw open [raw_open_geometry]
- **WHEN** a Raw source opens and the user chooses a constrained crop, flips and rotates
- **THEN** the geometry affects the preview, and these controls are unavailable for a layer filter

#### Scenario: Local detail and color [raw_local_detail_color]
- **WHEN** the user applies local whites, blacks, texture, dehaze, sharpness, noise, moiré, defringe or a color wash
- **THEN** the selected effect is stored and applied only inside the mask as an approximation

#### Scenario: Sample formats [raw_sample_formats]
- **WHEN** the user selects RGB or Lab for the sampler
- **THEN** readouts change format and retain the same positions

#### Scenario: Guide and fringe picking [raw_tool_guides]
- **WHEN** a panel requests a perspective guide or a fringe sample
- **THEN** the preview returns normalized lines or sampled colors to the requesting panel

### Requirement: Embedded JPEG depth range
Pictura Raw SHALL enable Depth only for a compatible aligned source depth map and intersect the selected near-to-far interval with the local correction. The settings SHALL carry only the interval and mode. On an incompatible source the correction SHALL remain inactive.

#### Scenario: Embedded depth changes with the active source [raw_embedded_depth]
- **WHEN** a user opens a JPEG with embedded Google depth metadata in Raw, selects Depth and then switches to a file without valid depth
- **THEN** the range option follows the current file and only pixels within both the mask and depth interval receive the correction

## MODIFIED Requirements

### Requirement: The Camera Raw toolbar exposes working tools

The dialog SHALL enable Zoom, Hand, White Balance, Color Sampler, Targeted Adjustment, Adjustment Brush, Graduated Filter, Radial Filter, Spot Removal and Red Eye in both modes. Raw sources SHALL additionally expose Crop, Straighten and both rotate actions.

#### Scenario: Working tools act on the preview [raw_dialog_toolbar]

- **WHEN** the toolbar is inspected and the tools are used on a Raw source
- **THEN** every tool and both rotate buttons are enabled and produce their preview or tool-state change
