# info-histogram-panel Specification

## Purpose
Info panel readouts, a histogram view, and the Info and Histogram dock, without per-refresh recompositing.

## Requirements

### Requirement: Info panel readouts

The system SHALL show, for the active document, the cursor position in image
coordinates and the colour under the cursor in the selected colour mode. The size
block SHALL report the active selection's width and height, and SHALL be blank
when nothing is selected. The readouts SHALL update as the cursor moves and the
document changes. The document-dimensions row SHALL be removed.

#### Scenario: Cursor readouts update

- **WHEN** the pointer moves over the canvas
- **THEN** the Info panel shows the image coordinates and the colour at that point

#### Scenario: Selection readout

- **WHEN** a rectangular selection exists
- **THEN** the W/H block shows the selection's width and height

#### Scenario: No selection

- **WHEN** nothing is selected
- **THEN** the W/H block is blank

#### Scenario: No document

- **WHEN** no document is open
- **THEN** the readouts show placeholders and do not crash

### Requirement: Histogram view
The system SHALL display a histogram of the active document in the Histogram
panel, with the views, channel menu, and statistics that `ui/histogram-panel`
specifies, and SHALL recompute it when the document changes.

#### Scenario: Channel selection
- **WHEN** the user selects a channel in the Histogram panel
- **THEN** the plotted distribution is for that channel

#### Scenario: Recompute on edit
- **WHEN** the document changes
- **THEN** the histogram is recomputed from the new composite

### Requirement: Info and Histogram dock and toggle
The system SHALL host the Info and Histogram panels in registered docks with
stable `objectName`s and SHALL expose `Window > Panels > Info` and
`Window > Panels > Histogram` toggles.

#### Scenario: Toggle the Histogram panel
- **WHEN** the user toggles Histogram from the Window menu
- **THEN** the panel is shown or hidden

### Requirement: CMYK colour readout

The Info panel SHALL show the CMYK components of the colour under the cursor in
the top-right block by default. The components SHALL be derived from the sampled
pixel through the shared CMYK working-profile conversion, with no document
call beyond the sample. Each component SHALL be reported as a 0–100 percentage.
Off-canvas positions SHALL blank the colour blocks.

#### Scenario: Cursor over a white pixel [info_cmyk_white]

- **WHEN** the cursor is over a white pixel of a document
- **THEN** the top-right block shows `C : 0  M : 0  Y : 0  K : 0`

#### Scenario: Cursor leaves the canvas [info_cmyk_offcanvas]

- **WHEN** the cursor moves off the canvas
- **THEN** the colour blocks are blank rather than holding their last values

#### Scenario: CMYK follows the working profile [info_cmyk_profile]

- **WHEN** the cursor is over a black pixel and the block shows CMYK
- **THEN** the components equal the shared conversion's CMYK for black, not
  `C : 0  M : 0  Y : 0  K : 100`

### Requirement: Ruler readout mode

When the Ruler tool is active, the Info panel SHALL swap the top-right block to
the ruler's angle (A) and length (L) with a protractor glyph, and SHALL report
the W/H block from the ruler's measurement rather than the selection. When no
measuring line exists, the A/L and W/H blocks SHALL be blank. Switching away from
the Ruler SHALL restore the top-right colour block, with the colour mode and
depth it had before, and the selection-size W/H.
The angle and length SHALL use the system numeric locale.

#### Scenario: A measuring line fills A/L and W/H [info_ruler_measurement]

- **WHEN** the Ruler tool is active, a measuring line runs from (2, 3) to
  (2, 13), and the numeric locale uses a decimal period
- **THEN** the top-right block shows A `-90.0°` and L `10.0`, and the W/H block
  reads the ruler deltas

#### Scenario: No measuring line [info_ruler_empty]

- **WHEN** the Ruler tool is active and no measuring line has been drawn
- **THEN** the A/L and W/H blocks are blank

#### Scenario: Leaving ruler mode restores document dimensions [info_ruler_off]

- **WHEN** the active tool changes away from the Ruler
- **THEN** the top-right block is the colour readout again, CMYK by default, and
  the W/H block follows the selection

#### Scenario: Leaving ruler mode keeps the colour mode [info_ruler_keeps_mode]

- **WHEN** the top-right block reads Lab at 16-bit, and Ruler mode is turned on
  and off again
- **THEN** the top-right block reads Lab at 16-bit

#### Scenario: Ruler angle and length use the numeric locale [loc_info_ruler]

- **WHEN** a measuring line runs from (2, 3) to (2, 13) under a comma-decimal
  numeric locale
- **THEN** the top-right block shows A `-90,0°` and L `10,0`, and W/H still
  represents the same ruler deltas

### Requirement: Info readout grid

The Info panel SHALL present four readout blocks in a 2×2 grid, each block an
auto-raise `QToolButton` (opening its menu on a single click) beside rows of
`Key : value`. The top-left and top-right blocks SHALL be the colour blocks; the
bottom-left SHALL report the cursor position as X/Y; the bottom-right SHALL
report the size as W/H. The grid SHALL use zero horizontal and vertical spacing.
Each block SHALL draw a single 1px separator on its right edge in grid column 0
and on its bottom edge in grid row 0, so the four blocks share one inner cross
and the grid draws no outer border — the panel pane is the outer edge. The
separator colour SHALL come from the theme's frame shade (the pane colour
darkened), never a hard-coded constant, so the lines stay darker than the pane
at every brightness level. Each colour block's bit-depth footer SHALL sit in the
content area to the right of the icon and SHALL be left- and bottom-aligned. A
1px rule in the same frame shade SHALL separate the grid from the `Doc:` line.
A block's menu SHALL open beside its button — to the right, or to the left when
the right side does not fit on the screen — and SHALL never cover the button
that opened it.

#### Scenario: The grid shows four blocks

- **WHEN** a document is open
- **THEN** the panel shows a colour block with an R/G/B readout, a colour block
  with a C/M/Y/K readout, an X/Y position block, and a W/H size block

#### Scenario: No document

- **WHEN** no document is open
- **THEN** every block's values are blank and the panel does not crash

#### Scenario: Shared table separators

- **WHEN** the panel is shown
- **THEN** the four blocks are divided by single theme-shade lines forming the
  inner cross, with no outer border, and a same-shade rule above the `Doc:` line

#### Scenario: Bit-depth footer placement

- **WHEN** a colour block shows its bit-depth footer
- **THEN** the footer is left- and bottom-aligned in the content area to the
  right of the icon

#### Scenario: Menu opens beside its button [info_menu_beside_button]

- **WHEN** a readout button's menu opens
- **THEN** the menu sits to the right of the button (or to its left when the
  right side does not fit) and does not overlap the button

### Requirement: Colour-mode menu

Each colour block's button SHALL open a menu listing, in order, Actual Color,
Proof Color, a separator, Grayscale, RGB, HSB, CMYK, Lab, a separator, Total
Ink, Opacity, a separator, and the 8-bit, 16-bit, and 32-bit depth entries. The
colour-mode entries and the three depth entries SHALL be checkable, and their
checked state SHALL reflect the block's current mode and depth when the menu
opens. The top-left block SHALL default to Actual Color, the top-right block to
CMYK, both at 8-bit, and the two blocks' modes and depths SHALL be independent.

Selecting a mode SHALL rebuild that block's key rows and format its values.
Actual Color and Proof Color SHALL show R, G, B; Proof Color SHALL read the same
sRGB values as Actual Color. Grayscale SHALL show one `K` row (`qGray`). RGB
SHALL show R, G, B. HSB SHALL show `H` (0–360), `S`, `B` (0–100%). CMYK SHALL
show `C`,`M`,`Y`,`K` (0–100%). Lab SHALL show `L` (0–100), `a`,`b` (rounded
integers). Total Ink SHALL show one `Ink` row equal to the sum of the CMYK
percentages (0–400). Opacity SHALL show one `Op` row equal to the active
layer's opacity as a percentage (`opacity / 255 × 100`). It SHALL blank the row
when the Background layer is active or when no layer is active; the
sampled composite alpha SHALL NOT drive it. Off-canvas positions SHALL blank
the colour blocks.

#### Scenario: Switching the top-left block to CMYK [info_color_mode_cmyk]

- **WHEN** the top-left block's menu selection changes to CMYK
- **THEN** its rows become `C`,`M`,`Y`,`K` and the values are 0–100 percentages

#### Scenario: Grayscale uses the grey value [info_color_mode_gray]

- **WHEN** the top-left block is set to Grayscale over a white pixel
- **THEN** its single `K` row reads `255`

#### Scenario: Total Ink and Opacity rows

- **WHEN** the top-left block is set to Total Ink and then Opacity over an
  opaque white pixel with a fully opaque active layer
- **THEN** Total Ink reads `Ink : 0` and Opacity reads `Op : 100`

#### Scenario: Top-left defaults to Actual Color

- **WHEN** the panel is first constructed
- **THEN** the top-left block's mode is Actual Color and the top-right block's
  mode is CMYK

#### Scenario: Opacity reads the active layer

- **WHEN** a 50%-opacity pixel layer is active over an opaque pixel and the top-left block is set to Opacity
- **THEN** it reads `Op : 50`, independent of the sampled alpha

#### Scenario: The Background has no opacity readout

- **WHEN** the Background layer is active and the top-left block is set to Opacity
- **THEN** the `Op` row is blank

### Requirement: Measurement-unit menu

The position (X/Y) block's button SHALL open a measurement-unit menu offering
Pixels, Inches, Centimeters, Millimeters, Points, Picas, and Percent. The chosen
unit SHALL apply to both the position and size blocks. The W/H block SHALL NOT
have its own menu and SHALL inherit the X/Y unit. Conversion SHALL use the
active document's resolution (`document_ppi`, 72 when the document records
none): inches = pixels / ppi, centimeters = inches × 2.54, millimeters =
inches × 25.4, points = inches × 72, picas = inches × 6, and percent = the value
against the relevant document dimension (X and W against the width, Y and H
against the height). Non-pixel units SHALL be formatted to one or two decimals
using the system numeric locale, independent of the interface language. Pixels
SHALL be whole.

#### Scenario: Milliseconds to millimetres [info_unit_mm]

- **WHEN** the position block is set to Millimeters with the cursor at 2 px on
  a 72 ppi document and the numeric locale uses a decimal period
- **THEN** X and Y each read `0.71` (2 / 72 × 25.4)

#### Scenario: Each block keeps its own unit [info_unit_per_block]

- **WHEN** the X/Y block is set to Millimeters with a selection present
- **THEN** the position values convert and the W/H block is reformatted in the
  same unit

#### Scenario: W/H has no menu [info_unit_size_no_menu]

- **WHEN** the size block is inspected
- **THEN** its button carries no menu and its unit follows the position block

#### Scenario: Physical units use the document resolution

- **WHEN** a 300 ppi document shows the position block in Inches with the
  cursor at 300 px and the numeric locale uses a decimal period
- **THEN** X reads `1.00`

#### Scenario: Info measurements use the numeric locale [loc_info_values]

- **WHEN** the cursor is at 2 px on each axis of a 72 ppi document with an
  active selection, the position block uses Millimeters, and the numeric
  locale uses a decimal comma
- **THEN** X and Y each show `0,71`, and W/H use the same unit and decimal
  separator for the selection's dimensions

### Requirement: Document size line

The Info panel SHALL show a `Doc:` line reporting the document's pixel-plane
memory footprint and its on-disk file size, read from the `document_size_bytes`
bridge (`[memory, disk]`). The memory SHALL sum the composite, every layer's
channel planes (recursing groups), layer masks, and the document extra channels;
the disk size SHALL be the file's byte length, or 0 for an unsaved document.

#### Scenario: An open document shows a Doc line [info_doc_line]

- **WHEN** a document is open
- **THEN** the panel shows a non-empty `Doc:` line

### Requirement: Colour bit depth

Each colour block SHALL keep an independent bit depth of 8, 16, or 32,
selectable from the depth entries of its colour menu, and its footer SHALL read
`8-bit`, `16-bit`, or `32-bit`. Depth SHALL scale the channel values of Actual
Color, Proof Color, RGB, and Grayscale: 8-bit raw 0–255, 16-bit `v × 257`
(0–65535), and 32-bit `v / 255.0` to three decimals. HSB, CMYK, Lab, Total Ink,
and Opacity SHALL be depth-independent. `ponytail:` the engine samples 8-bit, so
the 16- and 32-bit readouts are scaled from the 8-bit sample rather than read
from a true deep-colour document.

#### Scenario: 16-bit scales an RGB channel [info_bit_depth_16]

- **WHEN** the top-left block is at 16-bit over a white pixel
- **THEN** the `R` value is `65535` and the footer reads `16-bit`

#### Scenario: Depth does not change percentages [info_bit_depth_independent]

- **WHEN** a block is set to CMYK at 16-bit
- **THEN** the C/M/Y/K values stay 0–100 percentages and only the footer changes

### Requirement: Info readout menu first-open geometry

A readout block's menu SHALL be sized from its size hint before it is shown, so
the first activation opens the menu fully at its final size rather than partially,
and later activations are unchanged. The existing beside-the-button placement
SHALL be preserved.

#### Scenario: The first click opens the menu fully [info_menu_first_open]

- **WHEN** a readout block's menu is opened for the first time
- **THEN** it is sized from its size hint and appears fully at its final size
  beside the button rather than partially open

### Requirement: Info panel tool hints

The Info panel's tool hint SHALL render each hint on its own line, with the first
letter of each hint capitalised, at a font two pixels smaller than the panel's
base font.

#### Scenario: Hints render one per line [uiih_hints_lines]

- **WHEN** a tool with several hints is active
- **THEN** each hint appears on its own line, capitalised, at the reduced font size

### Requirement: Info panel icon menus

An Info panel icon menu SHALL open fully laid out on its first show, positioned
beside its button and fully on screen, without clipping its items.

#### Scenario: First open is not clipped [uiih_menu_first_open]

- **WHEN** an icon menu button is opened for the first time
- **THEN** the whole menu is shown, laid out and unclipped

### Requirement: Cursor moves refresh only cursor readouts

A pointer move over the canvas SHALL refresh only the readouts that depend on
the pointer position: the position block, the colour blocks, and the selection
size block. The document-size line and the sampler list SHALL update on document
or selection changes instead, and a pointer move MUST NOT stat the document file.

#### Scenario: Moving the cursor does not restat the document [mdp_info_no_stat]

- **WHEN** a document opened from disk has its file removed and the pointer is then moved across the canvas
- **THEN** the document-size line keeps the size it showed on open and the panel does not read the file again

### Requirement: Info numeric readouts use the system numeric locale

The Info panel SHALL render numeric values using the system numeric locale
independently of the UI language. It SHALL preserve the established precision
and units for measurements, colour channels, and document sizes and SHALL omit
digit grouping in the compact readouts. The Info custom-scale readout SHALL
format its typed numeric scale values with the system numeric locale while
preserving their units and canonical stored values.

#### Scenario: Fractional colour and file size readouts use the locale [loc_info_numbers]

- **WHEN** the Info panel displays a fractional 32-bit colour channel value
  and a fractional document size under a comma-decimal numeric locale
- **THEN** both display a comma decimal while keeping their previous precision
  and size units

#### Scenario: Custom scale uses the numeric locale [loc_info_scale]

- **WHEN** the Info panel displays a fractional custom scale under a
  comma-decimal locale
- **THEN** its scale values use a comma decimal with the existing units and
  precision, and the stored scale remains unchanged

### Requirement: Independent saved sampler readouts

The Info panel SHALL show one compact readout cell per saved Color Sampler, numbered and ordered to match the canvas markers. For one through four samplers the cells SHALL flow in two columns when their content fits and one column otherwise, with no clipped content. No sampler cells SHALL be visible when there are no samplers or no document. Each cell SHALL show its number, document position and that marker's own composite sample, and SHALL refresh when its marker or document content changes, including each marker position update during a drag and the final position on release. Cursor movement or leaving the canvas SHALL NOT replace or blank saved sampler values. Cells for markers outside the document SHALL show their position and a blank value. Existing cursor readouts SHALL retain their behavior.

#### Scenario: Ordered responsive cells [isr_layout]
- **WHEN** one through four samplers are placed and the Info panel is resized from a width that fits two cells to a narrower width
- **THEN** each marker has one numbered cell in canvas order, flowing from two columns to one without clipping

#### Scenario: Stable marker values [isr_stable]
- **WHEN** the pointer moves away or leaves the canvas after two samplers are placed over different colours
- **THEN** each cell retains its own position and sampled value while cursor readouts follow the pointer

#### Scenario: Editing and marker changes [isr_updates]
- **WHEN** document pixels or sampler positions change, a marker is deleted, or a document is switched or closed
- **THEN** cells refresh to the active document's marker count, positions, numbering and values without stale data

#### Scenario: Marker outside document [isr_outside]
- **WHEN** a saved sampler lies outside the current image bounds
- **THEN** its numbered cell retains the position and displays no colour value

### Requirement: Per-sampler supported colour modes and depths

Each sampler cell SHALL independently offer a menu containing Actual Color, RGB, Grayscale, HSB, CMYK, Lab and Total Ink using the existing Info conversions and numeric locale. It SHALL offer 8-, 16- and 32-bit display depths with the existing formatting: 16-bit fallback scales the 8-bit sample, and 32-bit Actual Color, RGB and Grayscale use native scene samples when available, otherwise the existing scaled fallback. It SHALL NOT present Proof Color or active-layer Opacity as sampler-specific values. A sampler's mode and depth SHALL be that sampler's document data: a new sampler starts at Actual Color and 8-bit, the setting stays with the sampler when deletion renumbers the samplers, each document shows its own samplers' settings, and the settings are saved with the document's samplers (`codec/psd-color-sampler-resources`). Changing a sampler's mode or depth SHALL NOT record a history state or mark the document modified, and SHALL NOT change the cursor readouts or other samplers.

#### Scenario: Independent supported modes [isr_modes]
- **WHEN** two sampler cells are assigned different supported colour modes
- **THEN** each displays the corresponding conversion of its own pixel, independently of the other cell and cursor readouts, and neither Proof Color nor Opacity is offered

#### Scenario: Depth and native HDR [isr_depth]
- **WHEN** a sampler selects 16-bit on an 8-bit sample and 32-bit RGB on a document with native HDR scene data
- **THEN** the first uses the existing scaled 8-bit formatting and the second shows its own native scene values

#### Scenario: Slot settings survive refresh and reindex [isr_settings]
- **WHEN** sampler #2's mode and depth are changed, sampler #1 is deleted, another document is shown, and a new sampler is placed there
- **THEN** the renumbered #1 keeps #2's former mode and depth, the new sampler reads Actual Color at 8-bit, the cursor blocks are unchanged, and the setting change adds no history state and leaves the document unmodified

#### Scenario: Settings survive save and reopen [isr_settings_saved]
- **WHEN** a sampler is set to Lab at 16-bit and the document is saved as a PSD and reopened
- **THEN** the reopened document's sampler cell reads Lab at 16-bit

### Requirement: Tile-based panel sampling and cache-level histogram binning

The Info panel's pixel sampling SHALL read the requested current composite
sample through a region or cached tile rather than building a full-resolution
image or requiring a stored planar composite. An automatic Histogram refresh of
Entire Image SHALL read the tile-pyramid level chosen by the cache-level rule of
`ui/histogram-panel` and SHALL bin that level without further rescaling. The
binned pixel count is therefore bounded by the Cache Levels preference rather
than by a fixed size. Histogram refresh MUST NOT call `PictureView::image()` or
force a full-resolution image rebuild on the GUI thread. The Info panel SHALL
retain its current visual results.

#### Scenario: Sampling a large document performs no full composite

- **WHEN** a pixel is sampled in the Info panel on a 4000×4000 document whose display tiles are already current
- **THEN** the sample is read through the current composite region or tile and no full-document composite is run

#### Scenario: Histogram bins a cache level [hist_bins_cache_level]

- **WHEN** the Histogram panel refreshes on a 2048×1536 document with the default Cache Levels of 4
- **THEN** it bins the coarsest held pyramid level without rescaling, counts that level's pixels, and reports the level plus one as Cache Level

#### Scenario: Histogram refresh uses a tile level

- **WHEN** the Histogram panel refreshes after a region refresh
- **THEN** it reads a tile-pyramid level without calling `PictureView::image()` or rebuilding the full-resolution image

#### Scenario: A thin document bins its only level [hist_thin_level0]

- **WHEN** the Histogram panel refreshes on a 4096×2 document that has only level 0
- **THEN** it bins the 4096×2 level 0, reports Cache Level 1, and shows no Cached Data Warning

### Requirement: Info panel document and active-layer details

The Info panel SHALL show read-only document detail lines below the `Doc:`
line without requiring Panel Options, with the panel content scrolling inside
its dock when the dock is shorter than the content: the document dimensions in
pixels, inches, and centimetres using the document resolution (72 ppi when none
is recorded); the colour mode and bits per channel; the document channel list
including colour channels and extra alpha channels; the layer count; the
on-disk file size or `—` when the document has no file on disk; whether the
document has unsaved edits since opening or the last save (`Modified: Yes` or
`Modified: No`); the active canvas zoom percentage; and the file path or
`Untitled`.

The panel SHALL also show active-layer details: the active
layer's name and type (Pixel, Shape, Type, Group, Adjustment, Background, or
Smart Object), its pixel dimensions when it has a rectangle, its channel list
(colour channels, alpha, masks, and vector mask), and the layer's RGBA sample at
the cursor position as `Layer pixel: R : …  G : …  B : …  A : …`, or `—` when
the cursor is outside the layer or the layer has no pixel sample.

Document details and layer metadata SHALL refresh on document, layer, or file
state changes; the layer pixel readout SHALL also follow pointer movement.
Pointer movement MUST NOT restat the document file or recompute the document or
layer metadata. Numeric values SHALL use the system numeric locale without
digit grouping. With no document open, the detail lines SHALL be blank and the
panel SHALL not crash.

#### Scenario: Open document shows its details [info_doc_details]

- **WHEN** a 16×16 RGB 8-bit document at 72 ppi is open and the cursor is inside it
- **THEN** the document details show `Size: 16 × 16 px · 0.22 × 0.22 in · 0.56 × 0.56 cm`, `Color: RGB · 8-bit/channel · Channels (3): R, G, B`, `Layers: 1 · File: — · Modified: No`, `Zoom: 100%`, and `Path: Untitled`

#### Scenario: Zoom follows the active canvas [info_doc_zoom]

- **WHEN** the active canvas zoom changes
- **THEN** the document details show the new zoom percentage without a full document refresh

#### Scenario: Physical dimensions follow document resolution [info_doc_physical]

- **WHEN** a 600×600 RGB document records 300 ppi
- **THEN** the document size line reads `Size: 600 × 600 px · 2.00 × 2.00 in · 5.08 × 5.08 cm`

#### Scenario: File state follows open, edit, and save [info_doc_file_state]

- **WHEN** a document opened from a PNG on disk is edited and then saved
- **THEN** the details show its path and on-disk size, `Modified` changes from `No` to `Yes` after the edit, and returns to `No` with the updated file size after saving

#### Scenario: Extra channels are listed [info_doc_channels]

- **WHEN** the document has an extra alpha channel named `Alpha 1`
- **THEN** the channel line reads `Channels (4): R, G, B, Alpha 1`

#### Scenario: Active pixel layer details and cursor sample [info_layer_details]

- **WHEN** a pixel layer is active and the cursor is over it
- **THEN** the layer line shows its name, `(Pixel)`, and pixel dimensions, the channel line shows `R, G, B, A`, and the layer pixel line shows the layer's RGBA values at the cursor; moving the cursor off the layer blanks the sample with `—`

#### Scenario: Active shape layer type [info_layer_type]

- **WHEN** a shape layer is active
- **THEN** the layer line names it as `(Shape)` and the channel line lists its channels

#### Scenario: Layer selection refreshes the active layer details [info_layer_selection]

- **WHEN** the user selects another layer in the Layers panel
- **THEN** the active-layer detail lines and the layer pixel sample update to the newly selected layer without requiring a document edit

#### Scenario: Detail numbers use the numeric locale [info_details_locale]

- **WHEN** the panel displays a document under a comma-decimal numeric locale
- **THEN** fractional inches, centimetres, and file sizes use the comma decimal separator while keeping their precision and units

#### Scenario: No document leaves details blank [info_details_no_doc]

- **WHEN** no document is open
- **THEN** the document and layer detail lines are blank and the panel does not crash

#### Scenario: Cursor movement does not restat or rebuild details [info_details_no_restat]

- **WHEN** a document opened from disk has its file removed and the pointer moves across the canvas
- **THEN** the document and layer detail lines keep their previous text and the layer pixel line follows the cursor without reading the file again

### Requirement: Info panel surface

Info SHALL use the theme's panel surface throughout its scrolling area.

#### Scenario: Render the Info scroll area
- **WHEN** Info renders its viewport and content
- **THEN** both use the panel surface
