## ADDED Requirements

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

#### Scenario: Detail numbers use the numeric locale [info_details_locale]

- **WHEN** the panel displays a document under a comma-decimal numeric locale
- **THEN** fractional inches, centimetres, and file sizes use the comma decimal separator while keeping their precision and units

#### Scenario: No document leaves details blank [info_details_no_doc]

- **WHEN** no document is open
- **THEN** the document and layer detail lines are blank and the panel does not crash

#### Scenario: Cursor movement does not restat or rebuild details [info_details_no_restat]

- **WHEN** a document opened from disk has its file removed and the pointer moves across the canvas
- **THEN** the document and layer detail lines keep their previous text and the layer pixel line follows the cursor without reading the file again
