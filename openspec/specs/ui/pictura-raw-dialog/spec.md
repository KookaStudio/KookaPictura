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

### Requirement: Raw gestures use the displayed geometry

The dialog SHALL derive the Straighten correction from the drawn reference line and interpret a subsequent crop against the visible crop. Committed document adjustments SHALL keep local edits in register with the transformed preview. Reopening or confirming a Camera Raw Smart Filter SHALL retain the existing canvas geometry unless a new geometry edit is requested.

#### Scenario: Straighten follows the reference line [raw_straighten_reference]

- **WHEN** a horizontal or slanted reference line is dragged in the preview
- **THEN** the horizontal line produces no rotation and the slanted line produces a correction that levels it

#### Scenario: A second crop selects the displayed region [raw_crop_composition]

- **WHEN** the user drags a second crop on a preview showing the first crop
- **THEN** the result selects the traced subregion inside the first crop

#### Scenario: Document apply preserves local edit placement [raw_local_geometry_alignment]

- **WHEN** a local brush adjustment is made on a rotated and cropped preview and applied to a raster layer
- **THEN** the committed document shows it in the same part of the image

#### Scenario: Reopening a Smart Filter preserves committed canvas geometry [raw_filter_geometry_once]

- **WHEN** a Camera Raw Smart Filter with committed canvas geometry is opened and confirmed again
- **THEN** the canvas keeps the existing dimensions and orientation

### Requirement: Raw import uses a native-pixel preview pyramid

The Raw import dialog SHALL zoom and position the preview in developed photo coordinates. It SHALL retain the coarse image while finer detail is developed off the UI thread, sample the visible viewport at the appropriate resolution, and discard results from superseded settings. The Raw zoom control SHALL support fit, anchored zoom, and a maximum of 3200%.

#### Scenario: Zoom reveals native Raw detail [raw_preview_native_detail]

- **WHEN** a large DNG is opened and zoomed beyond 400%
- **THEN** the selected zoom scales the developed photo's native dimensions and a viewport-sized fine sample replaces the coarse stand-in

#### Scenario: A late preview result cannot replace current settings [raw_preview_generation]

- **WHEN** a detail request is superseded by different settings before its result is accepted
- **THEN** the pane retains the current settings and accepts detail only from the current request

#### Scenario: Detail is read from the developed mip level [raw_preview_level_crops]

- **WHEN** the worker prepares a native preview level and the pane requests a bounded crop
- **THEN** the crop contains the corresponding native developed pixels

### Requirement: The Raw tab strip matches the dock widget groups

Each tab in the Pictura Raw tab strip SHALL be as wide as its icon and padding
rather than stretching across the column. The strip and its inactive tabs SHALL
use a strip colour one step darker than the dialog. The selected tab SHALL use the
theme's active-tab colour, which differs from the strip in every theme.

#### Scenario: Tabs keep their own width [raw_dialog_tabs_fit_icons]

- **WHEN** the dialog is shown and then widened
- **THEN** every tab keeps the same icon-sized width and the strip has empty space after the last tab

#### Scenario: Tabs follow the UI scale [raw_dialog_tabs_ui_scale]

- **WHEN** the dialog opens at 75%, 100% and 150% UI scale
- **THEN** the icons scale with the tabs and have equal padding on both sides

#### Scenario: Inactive tabs use the group strip colour [raw_dialog_tab_colours]

- **WHEN** the dialog is shown
- **THEN** an inactive tab and the empty part of the strip have the same darker strip colour

#### Scenario: The selected tab is visible in every theme [raw_dialog_selected_tab]

- **WHEN** the dialog is shown in each theme family
- **THEN** the selected tab has the `surface-tab-active` colour and differs from the inactive tabs

### Requirement: The Raw settings column follows the workspace panels

The settings panel SHALL use the dialog background, with separators one
shade darker than that background. The Auto and Default buttons SHALL be centred
in the column. The column SHALL be about 320 px wide by default at 100% UI scale
and SHALL grow when its contents need more room.

#### Scenario: Panel and separator colours [raw_dialog_panel_colours]

- **WHEN** the Basic tab is shown
- **THEN** the panel has the dialog background colour and its separators have the `raw-strip` colour

#### Scenario: Auto and Default are centred [raw_dialog_buttons_centred]

- **WHEN** the Basic tab or the HSL / Grayscale tab is shown
- **THEN** its Auto and Default buttons, taken together, are centred in the panel

#### Scenario: Default column width [raw_dialog_column_width]

- **WHEN** the dialog opens for a filter or for a raw file at 100% UI scale
- **THEN** the settings column is about 320 px wide and no panel is wider than the space it has

#### Scenario: The column grows for wide contents [raw_dialog_column_grows]

- **WHEN** a panel needs more than the default width
- **THEN** the column widens so the whole panel is visible, and returns to its default width when the need goes away

### Requirement: Raw numeric inputs are quick to overwrite

Clicking a numeric input in the dialog SHALL select its entire value, while
dragging across it SHALL still select part of it. A field that accepts negative
values SHALL show a leading `+` on a positive value and no sign on zero. A field
that cannot be negative SHALL stay unsigned.

#### Scenario: A click selects the value [raw_dialog_click_selects]

- **WHEN** the user clicks a slider's field, a tool option field or the zoom box
- **THEN** its entire value is selected and typing replaces it

#### Scenario: Positive values carry a sign [raw_dialog_plus_sign]

- **WHEN** fields that accept negative values show a positive value, a negative value and zero, and a field that cannot be negative shows a positive value
- **THEN** they read with `+`, with `-`, unsigned and unsigned, and a value typed with or without `+` is accepted

### Requirement: Raw sliders have a slim track and activate their field

The slider track SHALL be drawn 6 px high including a 1 px outline. The pointer's
tip SHALL align with the top of the track and nothing SHALL be drawn above it.
Pressing or dragging a slider that has a numeric field, or dragging its name, SHALL focus that field and
select its entire updated value.

#### Scenario: Track and pointer geometry [raw_dialog_slider_geometry]

- **WHEN** a slider and a range slider are drawn
- **THEN** the track is 6 px high with a 1 px outline and each pointer starts at the top of the track

#### Scenario: Dragging a slider activates its field [raw_dialog_slider_activates_field]

- **WHEN** the user presses a slider's pointer, drags it, releases it and types a number
- **THEN** the field has focus with the updated value selected throughout, and the typed number replaces it

#### Scenario: Dragging a slider's name activates its field [raw_dialog_name_scrub_activates_field]

- **WHEN** one slider's field has focus and the user drags another slider's name, then types a number
- **THEN** the number replaces the dragged slider's value and the first slider is unchanged

### Requirement: Basic tracks show what each control does

The slider tracks on the Pictura Raw Basic tab SHALL use these treatments, for
a filter and for a raw file: Temperature from dark blue to yellow; Tint from
vivid green to vivid magenta; Exposure, Shadows and Blacks from black to white;
Highlights and Whites from mid gray to white; Contrast and Clarity black and white dashes over dark gray across the full track that strengthen toward the
end; Vibrance and Saturation the full hue spectrum from start to end. The colours SHALL NOT change with the slider's value, and both ends of
every track SHALL differ from the panel background in every theme.

#### Scenario: Colour and tone tracks [raw_dialog_basic_track_colours]

- **WHEN** the Basic tab is shown for a filter or for a raw file
- **THEN** the Temperature, Tint, Exposure, Shadows, Blacks, Highlights and Whites tracks start and end in their stated colours

#### Scenario: Contrast and Clarity end in dashes [raw_dialog_dashed_tracks]

- **WHEN** the Contrast and Clarity tracks are drawn
- **THEN** both halves have alternating black and white dashes that are faint near the start and full strength at the end

#### Scenario: Vibrance and Saturation end in the spectrum [raw_dialog_spectrum_tracks]

- **WHEN** the Vibrance and Saturation tracks are drawn
- **THEN** the full track passes through red, yellow, green, cyan, blue and magenta

#### Scenario: Values do not tint the tracks [raw_dialog_untinted_tracks]

- **WHEN** a Basic slider moves from its minimum to its maximum
- **THEN** the track colours away from the pointer stay the same

#### Scenario: Tracks stand out from the panel [raw_dialog_tracks_against_panel]

- **WHEN** the Basic tab is shown in each theme family
- **THEN** the start and end of every track differ from the panel background

### Requirement: The Raw histogram is legible in every theme

The Pictura Raw histogram SHALL draw its red, green and blue channels with a
contrast of at least 3:1 against the plot background in every theme. Where all
three overlap, the plot SHALL brighten on a dark background and darken on a
light one.

#### Scenario: Channels stand out in every theme [raw_dialog_histogram_contrast]

- **WHEN** the histogram shows an image in each theme
- **THEN** the red, green and blue channels each have at least 3:1 contrast against the plot background

#### Scenario: Overlaps follow the background [raw_dialog_histogram_overlap]

- **WHEN** the three channels overlap at one level in each theme
- **THEN** the overlap is lighter than every single channel on a dark background and darker than every single channel on a light one

### Requirement: Raw slider feedback and direct entry

The dialog SHALL distinguish hovered, active and disabled pointers, keep Basic tracks free of value fills and support editing both Lens hue endpoints.

#### Scenario: Range edits stay ordered [raw_lens_edit]
- **WHEN** a user types, steps or drags a Purple or Green Hue limit
- **THEN** the two fields and pointers stay ordered, clamped and synchronized with both setting keys

#### Scenario: Slider feedback [raw_slider_feedback]
- **WHEN** a user changes a Basic slider and presses its pointer
- **THEN** the ramp is unchanged across the full width away from the pointer and the pointer changes appearance while pressed and when disabled

### Requirement: Raw settings and preview actions

The dialog SHALL identify the active panel, offer adjustment defaults and a reset to opening settings, save and load native Pictura presets, and expose Fit and the comparison state.

#### Scenario: Reset and defaults [raw_dialog_reset]
- **WHEN** panel defaults are requested and then Reset is clicked
- **THEN** defaults affect only that panel and Reset restores the full opening settings

#### Scenario: Reusable presets [raw_dialog_file_preset]
- **WHEN** settings are saved, changed and loaded, then an invalid preset is loaded
- **THEN** the saved settings and controls return and the invalid file leaves them untouched

#### Scenario: Preview actions [raw_dialog_fit]
- **WHEN** Fit is clicked after zooming and comparison is toggled
- **THEN** zoom returns to Fit and the control identifies Before or After

### Requirement: Raw panel and preview controls
The dialog SHALL provide original Sol-style icons, histogram clipping toggles, uniform Detail grooves and Lens-specific controls.

#### Scenario: Panel presentation [raw_panel_icons]
- **WHEN** the user inspects the tab bar, Detail and Lens and toggles histogram triangles
- **THEN** tabs carry function-specific icons, Detail grooves are solid grey, Lens shows distortion cues and separate hue ramps, and clipping toggles remain functional

### Requirement: Raw curve editing
The dialog SHALL support graph-based region boundaries and point coordinate entry.

#### Scenario: Parametric controls [raw_parametric]
- **WHEN** the user hovers and drags the three split handles
- **THEN** their values appear on the right, handles stay ordered and four black-to-white tone sliders remain

#### Scenario: Point controls [raw_points]
- **WHEN** selected point coordinates are edited
- **THEN** the point and curve settings update

### Requirement: Raw preview navigation and detail
The preview SHALL use shared zoom interactions, pyramid detail and icon-based controls.

#### Scenario: Preview gestures [raw_navigation]
- **WHEN** the user zooms with the shared field, mouse or keyboard (including shifted plus) and pans with the middle button
- **THEN** zoom and position follow the navigation controls

#### Scenario: Comparison controls [raw_comparison_icons]
- **WHEN** the toolbar and comparison actions are used
- **THEN** icons identify their actions and comparison state

#### Scenario: Zoomed detail [raw_detail_zoom]
- **WHEN** a large translucent layer preview is magnified
- **THEN** the visible region uses the appropriate detail level without compositing the thumbnail twice

### Requirement: Paired Raw previews
The comparison control SHALL cycle through stacked, side-by-side and single views with shared zoom and pan.

#### Scenario: Complete images [raw_pair_fit]
- **WHEN** the user enters comparison at Fit and cycles the view
- **THEN** Before appears above After with divider labels, followed by a horizontal pair and a single image, with both paired images complete and centred

#### Scenario: Locked navigation [raw_pair_navigation]
- **WHEN** the user zooms at equivalent image coordinates in either view and pans
- **THEN** both previews show the same region and respond to the same movement

### Requirement: Raw zoom popup
The zoom field SHALL provide grouped percentage presets, Fit in View and a checkable Scrubby Zoom option.

#### Scenario: Menu and zoom gesture [raw_zoom_popup]
- **WHEN** the user opens the chevron, selects a preset, toggles Scrubby Zoom, drags and chooses Fit in View
- **THEN** the menu offers 6%, 12%, 25%, 33%, 50%, 66%, 100%, 200%, 300%, 400%, 800% and 1600%, dragging changes zoom continuously only when enabled and Fit restores the complete view
