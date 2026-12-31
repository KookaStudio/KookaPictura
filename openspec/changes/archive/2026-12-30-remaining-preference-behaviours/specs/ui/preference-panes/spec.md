## ADDED Requirements

### Requirement: Auto-Update Open Documents

The General pane SHALL offer `Auto-Update Open Documents` (off by default). While it is on, a document whose file is changed by another program SHALL be reloaded as one undoable Revert state, once the file has stopped changing and the document is idle. A file changed while Pictura was still reading it SHALL count as changed. The status bar SHALL say that a document is being updated before it is read, and that it was updated afterwards. A document with unsaved changes SHALL NOT be reloaded, and the status bar SHALL say so. Saving a document from Pictura SHALL NOT reload it. A file that cannot be read SHALL leave the document as it was.

#### Scenario: A clean document follows its file [pane_auto_update]

- **WHEN** the file of an unmodified document is rewritten with the setting off, then on, and the update is undone
- **THEN** the document changes only the second time, stays unmodified, and Undo brings back the earlier pixels

#### Scenario: Unsaved changes are kept [pane_auto_update_dirty]

- **WHEN** the file of a document with unsaved changes is rewritten while the setting is on
- **THEN** the document and its history do not change, and the status bar says so

#### Scenario: A file changes while it opens [pane_auto_update_opening]

- **WHEN** a file is rewritten after Pictura decoded it and before its document is shown, with the setting on
- **THEN** the document is reloaded with the new pixels

#### Scenario: Saving does not reload [pane_auto_update_own_save]

- **WHEN** a document is saved from Pictura while the setting is on
- **THEN** no Revert state is added

### Requirement: Placement options

The General pane SHALL offer `Resize Image During Place` (on by default) and `Place Or Drag Raster Images As Smart Objects` (on by default). Both SHALL apply to File > Place and to files dropped on the canvas. While the first is on, a file larger than the canvas SHALL be scaled to fit it; while it is off, the file SHALL be placed at its own size. The placed layer SHALL be centred on the canvas, whatever its size. While the second is off, a raster file SHALL become a normal pixel layer; PSD, PSB, PDF and AI files SHALL stay smart objects. Each placement SHALL remain one history state.

#### Scenario: Place keeps the full size [pane_place_resize]

- **WHEN** a file larger than the canvas is placed with Resize Image During Place on, then off
- **THEN** the first layer fits the canvas and the second has the size of the file and is centred

#### Scenario: A smaller file is centred [pane_place_centred]

- **WHEN** a file smaller than the canvas is placed with Resize Image During Place on, then off
- **THEN** both layers have the size of the file and are centred on the canvas

#### Scenario: Raster files become normal layers [pane_place_raster]

- **WHEN** a PNG file and a PSD file are placed with Place Or Drag Raster Images As Smart Objects off
- **THEN** the PNG is a normal pixel layer with the pixels of the file, the PSD is a smart object, and each placement is one history state

### Requirement: Pixel-grid snapping

The General pane SHALL offer `Snap Vector Tools And Transforms To Pixel Grid` (on by default). While it is on, a new pen anchor, a drawn shape's corners, a dragged anchor and a dragged transform handle SHALL land on whole pixels, and a dragged path, several dragged anchors and a moved transform box SHALL move by whole pixels. A View > Snap To target in reach SHALL win over the pixel grid. A 90° rotation, whether from a command, the angle field, the rotate handle or Transform Again, SHALL NOT leave an axis-aligned box between pixels, and Transform Again SHALL NOT repeat the move that put the earlier box on the grid. The arrow keys SHALL move the path components or anchors selected with the Path Selection and Direct Selection tools by one pixel, or ten with Shift; while the setting is off, that distance SHALL be divided by the zoom factor.

#### Scenario: Pen and shapes land on pixels [pane_snap_vector]

- **WHEN** a pen anchor is placed and a rectangle is drawn between pixels, with the setting on, then off
- **THEN** the coordinates are whole pixels the first time and fractional the second

#### Scenario: A snapped pen path closes [pane_snap_pen_close]

- **WHEN** the start of a pen path snapped to a whole pixel and, zoomed in, the user clicks again where they first clicked
- **THEN** the path closes instead of gaining another anchor

#### Scenario: Path drags and nudges [pane_snap_path]

- **WHEN** a path component is dragged and nudged at 200% zoom with the setting on, then off
- **THEN** it moves by whole pixels the first time, and a nudge moves it half a pixel the second

#### Scenario: Transforms land on pixels [pane_snap_transform]

- **WHEN** a layer of even width and odd height is rotated by 90° with the command, the angle field and the rotate handle, and a transform handle is dragged to a point between pixels, with the setting on
- **THEN** the corners of the transform box are on whole pixels

#### Scenario: A repeated turn lands on pixels [pane_snap_repeat]

- **WHEN** a 20 × 11 layer is rotated by 90° with the setting on, and Transform Again is applied to a 20 × 10 layer
- **THEN** both land on whole pixels and the second turns about its own centre

#### Scenario: Snap targets win [pane_snap_priority]

- **WHEN** a point near a guide that lies between pixels is snapped with the pixel grid on
- **THEN** it lands on the guide on that axis and on a whole pixel on the other

#### Scenario: A shape stays on a guide [pane_snap_shape_guide]

- **WHEN** a rectangle is dragged from a guide that lies between pixels, with Align Edges off and the pixel grid or the rectangle's own Snap To Pixels on
- **THEN** its edge stays on the guide and its other edges are on whole pixels

### Requirement: Image Previews

The File Handling pane SHALL offer `Image Previews` with Never Save, Always Save and Ask When Saving (the default). A preview SHALL be a JPEG thumbnail of the saved image, at most 160 pixels on its long side, stored in PSD and PSB files. Always Save SHALL write a current one on every save and Never Save SHALL write none, removing one the file had. With Ask When Saving, Save As and Save a Copy SHALL offer a Thumbnail option, and Save SHALL repeat the last answer for that document, or refresh a thumbnail only if the file had one.

#### Scenario: Always and Never [pane_image_previews]

- **WHEN** a document is saved as PSD with Always Save, then with Never Save
- **THEN** the first file carries a thumbnail and the second carries none

#### Scenario: Ask When Saving [pane_image_previews_ask]

- **WHEN** a document is saved with Save As and Ask When Saving, with the Thumbnail option cleared, then set, and then saved again
- **THEN** the first file has no thumbnail and the other two have one

#### Scenario: The thumbnail shows the saved image [pane_image_previews_current]

- **WHEN** a document with an old thumbnail is edited and saved
- **THEN** the thumbnail decodes to the new image, keeps its aspect ratio and is at most 160 pixels long

#### Scenario: An invalid choice is repaired [pane_image_previews_repair]

- **WHEN** the preferences file holds an unknown Image Previews value
- **THEN** it reads back as Ask When Saving
