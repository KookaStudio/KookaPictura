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

The dialog SHALL enable Zoom, Hand, White Balance, Color Sampler, Targeted Adjustment, Adjustment Brush, Graduated Filter, Radial Filter, Spot Removal and Red Eye in both modes. Raw sources SHALL additionally expose Crop, Straighten and both rotate actions.

#### Scenario: Working tools act on the preview [raw_dialog_toolbar]

- **WHEN** the toolbar is inspected and the tools are used on a Raw source
- **THEN** every tool and both rotate buttons are enabled and produce their preview or tool-state change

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

### Requirement: Image-dependent Auto tone

Basic Auto SHALL derive tone corrections from the opening image, retain unrelated settings and remain distinct from Default.

#### Scenario: Auto uses the image [raw_auto_tone]
- **WHEN** Auto is applied twice on dark and bright fixtures with custom white balance
- **THEN** the tone corrections differ between fixtures, repeat consistently and preserve white balance and other panels

### Requirement: Reversible panel comparison

The dialog SHALL allow switching one adjustment panel between its default and edited state without resetting other panels.

#### Scenario: Compare one panel [raw_panel_compare]
- **WHEN** the user compares a panel, edits another panel and toggles the first panel back
- **THEN** the original values and absent keys return on the first panel while the other edits remain

#### Scenario: Replace settings while comparing [raw_panel_compare_replace]
- **WHEN** a complete settings replacement or a fresh edit supersedes a compared panel
- **THEN** toggling does not restore stale settings

### Requirement: Dependent adjustment fields

Detail and Effects SHALL show effective defaults and make secondary adjustments available only when their parent strengths and style allow them.

#### Scenario: Activate detail and vignette refinements [raw_dependent_controls]
- **WHEN** settings load or the user changes sharpening, noise, grain, vignette strength or style
- **THEN** secondary controls reflect active strengths and vignette Highlights is available only for a negative amount in either priority style

### Requirement: Adjustment feedback

The dialog SHALL show a live parametric response, expose the applicable HSL or grayscale mix, and temporarily emphasize split toning during Alt gestures.

#### Scenario: Plot the current curve [raw_parametric_plot]
- **WHEN** a tonal adjustment or split changes, or a curve is restored
- **THEN** the response line follows the current parameters and returns to a diagonal at neutral

#### Scenario: Switch color treatment [raw_active_mix]
- **WHEN** grayscale is selected and then cleared or restored from settings
- **THEN** only the active set of mix controls is visible and both sets retain their stored edits

#### Scenario: Inspect split hues [raw_toning_alt]
- **WHEN** Alt is held while adjusting a split hue or balance
- **THEN** the preview temporarily uses full saturation for the relevant tones, keeps stored saturation unchanged and restores the ordinary preview when the gesture ends

### Requirement: Editable defringe intervals

Each Lens hue interval SHALL keep existing values when loaded and maintain a minimum separation of ten units on user edits. Dragging its interior SHALL translate the interval within the available range.

#### Scenario: Edit narrow legacy intervals [raw_defringe_gap]
- **WHEN** a user opens an existing narrow interval and edits either endpoint by typing, keyboard or dragging
- **THEN** opening alone leaves settings unchanged and the edited interval spans at least ten units within 0–100

#### Scenario: Translate a color interval [raw_defringe_translate]
- **WHEN** a user drags the interior of a valid Purple or Green interval past either bound
- **THEN** the interval stops at the bound, preserves its width and updates both fields and stored endpoints

### Requirement: Source-aware global adjustments

The Basic panel SHALL distinguish raw lighting presets from relative rendered-file controls, expose treatment, Texture, Dehaze and reusable Pictura profiles, and allow browsing and favoriting looks.

#### Scenario: White balance and treatment [raw_wb_modes]
- **WHEN** a user chooses lighting, Auto or As Shot on a native photo or adjusts a rendered photo
- **THEN** the lighting choices reflect the source and the visible temperature and tint follow the chosen correction

#### Scenario: Reusable profiles [raw_profile_browser]
- **WHEN** the user imports a compatible look and changes its amount
- **THEN** the coefficients and strength survive reload and an invalid profile leaves edits intact

### Requirement: Corrective lens and perspective controls

Lens and Transform SHALL accept compatible local corrections and derive perspective adjustments from the current source or guides. Calibration SHALL identify the active process generation.

#### Scenario: Optical controls [raw_lens_profile]
- **WHEN** a user selects a lens correction profile and samples a colored fringe
- **THEN** correction strengths and the selected hue interval reflect the user's choices

#### Scenario: Upright and process selection [raw_guided_process]
- **WHEN** a user analyzes tilted edges or draws perspective guides and selects a process version
- **THEN** corrections follow the supplied geometry and the process choice survives reload

### Requirement: Responsive Raw previews
The Raw and filter preview streams SHALL perform image development, picker reference rendering and histogram scans off the GUI thread and SHALL reject superseded results.

#### Scenario: Background delivery [raw_background_delivery]
- **WHEN** a filter edit or Raw open requests a preview and grayscale color reference
- **THEN** the GUI returns before rendering and applies only matching results

#### Scenario: Cancel superseded work [raw_latest_request]
- **WHEN** edits arrive while an older job is developing
- **THEN** obsolete queued work is replaced, active computation can stop early and stale pixels never replace newer settings

#### Scenario: Progressive editing [raw_progressive_drag]
- **WHEN** a control is dragged then released at high zoom
- **THEN** a coarse preview can update during the drag and normal quality and visible detail resume on release without a fixed debounce

#### Scenario: Histogram delivery [raw_async_histogram]
- **WHEN** a preview frame completes with the picker active
- **THEN** the worker supplies matching RGB and luminance bins and the active picker retains priority

#### Scenario: Source ownership [raw_preview_lifetime]
- **WHEN** a comparison changes, a source is replaced or a pane is destroyed while rendering
- **THEN** before and after remain isolated and retired jobs cannot update the new source or a destroyed widget

### Requirement: Viewport-first Raw development
The Raw and filter previews SHALL select detail from the visible physical viewport, retain valid sharp coverage during replacement and preserve sampling alignment.

#### Scenario: Bounded visible work [raw_viewport_work]
- **WHEN** the user zooms into a large file at a device scale greater than one
- **THEN** eligible development is bounded to visible source tiles at physical display resolution plus sampling margins

#### Scenario: Tile alignment [raw_tile_seams]
- **WHEN** a nonuniform source crosses tile boundaries or the last partial tile
- **THEN** tile samples match a single development at the same origin and level

#### Scenario: Pan reuse [raw_pan_reuse]
- **WHEN** the visible rectangle shifts within or across a tile
- **THEN** overlapping valid tiles are reused and only missing cells are scheduled

#### Scenario: Sharp retention [raw_sharp_edit]
- **WHEN** settings change at zoom while a complete view exists
- **THEN** sharp pixels remain visible until replacement, and provisional thumbnails only fill gaps

#### Scenario: Comparison and fallback [raw_tile_fallback]
- **WHEN** a source requires nonlocal processing or a comparison view is active
- **THEN** a correctness-preserving fallback supplies complete detail when needed and comparison panes keep independent sampling origins
