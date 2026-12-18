# ui/pictura-raw-dialog Specification

## Purpose
The Pictura Raw dialog's chrome over the shared settings model: its
filename-and-layer title, startup geometry, scrollable settings column, Camera
Raw toolbar tools, and Presets/Snapshots tabs.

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

### Requirement: The Camera Raw toolbar exposes working and disabled tools

The dialog SHALL show a Camera Raw toolbar with Zoom, Hand, White Balance and
Color Sampler tools that act on the preview (click-to-zoom, drag-to-pan,
click-to-adjust white balance, and numbered color sample markers with a
readout), plus Targeted Adjustment, Crop, Straighten, Rotate, Adjustment Brush,
Graduated Filter, Radial Filter, Spot Removal and Red Eye buttons that are
disabled with a tooltip naming the gap.

#### Scenario: Working tools act on the preview [raw_dialog_toolbar]

- **WHEN** the toolbar is inspected and Zoom, Hand, White Balance and Color Sampler are used on the preview
- **THEN** the working tools are enabled and change zoom, pan, white balance or sample markers, while the unsupported tools and rotate buttons are disabled with gap tooltips

### Requirement: Presets and Snapshots replace settings and sync controls

The dialog SHALL provide Presets and Snapshots tabs: built-in named presets
write the shared settings map, and snapshots save and restore its full encoded
text. Replacing settings SHALL refresh every panel control and the preview.

#### Scenario: Presets apply and snapshots restore [raw_dialog_presets_snapshots]

- **WHEN** a preset is applied, a snapshot is saved, a default clears the settings, and the snapshot is restored
- **THEN** the settings text and the visible panel controls follow each replacement

#### Scenario: The tab strip exposes ten tabs [raw_dialog_tab_strip]

- **WHEN** the dialog opens
- **THEN** the icon tab strip has ten tabs including Presets and Snapshots

### Requirement: The dialog shows a scrollable panel column

The settings stack SHALL live in a scrollable column so the dialog can shrink to
90% of a smaller main window without clipping its controls.

#### Scenario: The panel column scrolls [raw_dialog_panel_scroll]

- **WHEN** the dialog is created
- **THEN** its panel stack is inside a scroll area
