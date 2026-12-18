# ui/pictura-raw-dialog Specification

## Purpose
The Pictura Raw dialog's chrome over the shared settings model: its
filename-and-layer title, startup geometry, scrollable settings column,
working Camera Raw toolbar tools, Transform tab, before/after preview, and
Presets/Snapshots tabs.

## Requirements

### Requirement: The Pictura Raw dialog names the document and layer

The Pictura Raw dialog window title SHALL show both the document filename and
the layer name as `<filename> - <layer name>`, resolving the selected layer
when the dialog is opened from Filter > Pictura Raw and the new document's
`Background` layer for a raw open.

#### Scenario: The header shows filename and layer [raw_dialog_header_names_file_and_layer]

- **WHEN** the dialog opens for a document `portrait.psd` with layer `Retouch` or for a raw open of `shot.dng`
- **THEN** its window title contains both the filename and the layer name

### Requirement: The dialog opens large and stays on screen

The dialog SHALL open at about 90% of the main application window's height with
a proportional width, centred on the main window, clamped to the available
screen geometry, and remain resizable with a scrollable settings column so it
is usable on smaller screens.

#### Scenario: Initial geometry follows the main window and screen [raw_dialog_initial_size]

- **WHEN** the dialog is created for a main window and for a smaller screen
- **THEN** its height is about 90% of the main window, its width stays proportional, its size fits the screen, and it can be resized

### Requirement: The Camera Raw toolbar exposes working tools

The dialog SHALL show a Camera Raw toolbar whose tools all work: Zoom, Hand,
White Balance and Color Sampler act on the preview (click-to-zoom, drag-pan,
white balance sampling, numbered samples), Targeted Adjustment drags adjust the
active Tone Curve or HSL/Grayscale control, Crop and Straighten store geometry,
Rotate turns the image, Adjustment Brush, Graduated Filter and Radial Filter
store local adjustments from the contextual options, Spot Removal heals nearby
pixels, and Red Eye removes red pupils inside a dragged box.

#### Scenario: Working tools act on the preview [raw_dialog_toolbar]

- **WHEN** the toolbar is inspected and the tools are used on the preview
- **THEN** every tool and both rotate buttons are enabled and produce their preview/tool-state change

### Requirement: Presets and Snapshots replace settings and sync controls

The dialog SHALL provide Presets and Snapshots tabs: built-in named presets
write the shared settings map, and snapshots save and restore its full encoded
text. Replacing settings SHALL refresh every panel control and the preview.

#### Scenario: Presets apply and snapshots restore [raw_dialog_presets_snapshots]

- **WHEN** a preset is applied, a snapshot is saved, a default clears the settings, and the snapshot is restored
- **THEN** the settings text and the visible panel controls follow each replacement

#### Scenario: The tab strip exposes eleven tabs [raw_dialog_tab_strip]

- **WHEN** the dialog opens
- **THEN** the icon tab strip has eleven tabs including Transform, Presets and Snapshots

### Requirement: The dialog shows a scrollable panel column

The settings stack SHALL live in a scrollable column so the dialog can shrink to
90% of a smaller main window without clipping its controls.

#### Scenario: The panel column scrolls [raw_dialog_panel_scroll]

- **WHEN** the dialog is created
- **THEN** its panel stack is inside a scroll area

### Requirement: Tool state persists with the raw settings

The system SHALL carry rotate/crop/straighten geometry, spot removal, red-eye
regions and local adjustments in `PkOp` (`crs:PicturaTools`), round-tripping
through the Fltr/text codecs and the dialog's C++ state mirror.

#### Scenario: Tool state round-trips [raw_dialog_tool_state_round_trip]

- **WHEN** rotate, crop, spot, red eye and local adjustments are encoded and decoded
- **THEN** the Rust text/Fltr codecs and the C++ dialog state preserve every field

### Requirement: Geometry, local and targeted tools change the render

The renderer SHALL apply geometry and pixel tools to both preview and final
output, with the dialog exposing contextual local options and targeted slider
edits.

#### Scenario: Rotation, crop and straighten resize the output [raw_dialog_geometry_tools]

- **WHEN** the tool state requests a quarter turn, a crop or a straighten angle
- **THEN** the rendered output dimensions and pixels follow the geometry in preview, raw develop and document apply

#### Scenario: Local tools edit masked pixels [raw_dialog_local_tools]

- **WHEN** a brush, spot, red eye, graduated or radial edit is stored
- **THEN** only the targeted pixels change and the preview shows the effect

#### Scenario: Targeted Adjustment edits the active tab [raw_dialog_targeted_adjustment]

- **WHEN** the user drags Targeted Adjustment over the preview on Tone Curve or HSL/Grayscale
- **THEN** the matching slider on the active tab moves

### Requirement: Transform tab and before/after preview

The dialog SHALL provide a Transform tab with Upright, Vertical, Horizontal,
Rotate, Aspect, Scale and X/Y offset controls that feed the renderer, and a
Preview toggle that switches between the current and starting image.

#### Scenario: Transform controls and Preview toggle work [raw_dialog_transform_before_after]

- **WHEN** Transform sliders are changed and the Preview toggle is turned off and on
- **THEN** the perspective render changes and the displayed image switches between starting and current previews
