# vector-paste-as Specification

## Purpose
Paste PDF clipboard artwork as embedded content, pixels, editable paths, or a shape layer.

## Requirements

### Requirement: Paste As produces the selected document content

An accepted paste SHALL create the selected content and record one undo state. Smart Object SHALL use the vector placement path and preserve the PDF source bytes. Pixels SHALL create a raster layer with the artwork's transparency. Cancellation or conversion failure SHALL preserve the document and history. Failed vector conversion SHALL report failure and SHALL NOT paste stale image data.

#### Scenario: Paste a Smart Object or Pixels [vector_paste_layers]
- **WHEN** the user chooses Smart Object or Pixels for PDF artwork
- **THEN** one layer of the chosen kind with the expected appearance is added in one undoable step

#### Scenario: Cancel or reject a vector paste [vector_paste_refused]
- **WHEN** the user cancels the dialog or the selected conversion fails
- **THEN** the document and its history are unchanged, and a conversion failure reports an error

### Requirement: Paste As offers destinations from the clipboard's PDF artwork

Normal Edit > Paste SHALL be enabled and offer Paste As when the current clipboard contains valid `application/pdf` artwork, including when there is no internal clip or system image. Other paste commands SHALL retain their existing enablement gates. The dialog SHALL offer Smart Object, Pixels, Paths, and Shape Layer. Valid `application/pdf` artwork SHALL enable Smart Object and Pixels. Paths and Shape Layer SHALL be enabled only when the first page of the PDF paints at least one path. A path that only sets a clip, text, and images SHALL NOT count. Illustrator's private clipboard data SHALL NOT be read. Normal raster and internal Pictura paste SHALL retain their current behavior for clipboards without a supported vector representation.

#### Scenario: Offer every destination for PDF artwork with painted paths [vector_paste_pdf]
- **WHEN** the user pastes a clipboard containing valid PDF artwork whose first page paints a path
- **THEN** Paste As offers Smart Object, Pixels, Paths and Shape Layer, all enabled

#### Scenario: Editable destinations stay disabled without painted paths [vector_paste_no_paths]
- **WHEN** the user pastes valid PDF artwork whose first page paints no path
- **THEN** Smart Object and Pixels are enabled and Paths and Shape Layer are disabled

#### Scenario: Raster and native clipboard paste [vector_paste_raster]
- **WHEN** the user pastes a regular raster image or an internal Pictura clip without vector data
- **THEN** the normal paste path runs and no Paste As dialog opens

### Requirement: Paste As Paths or Shape Layer reads the PDF's painted paths

Paths and Shape Layer SHALL build their outlines from the subpaths that the first page of the PDF paints, including those inside Form XObjects, transformed by the current transformation matrix. One PDF point SHALL map to the document's resolution divided by 72 pixels, with 72 ppi used when the document records none. The outlines' bounds SHALL be centred on the canvas. Paths SHALL replace the Work Path with the pasted subpaths and make it the active path. Shape Layer SHALL add one shape layer filled with the foreground colour, holding every pasted subpath, and SHALL leave the Work Path unchanged. Each destination SHALL record one "Paste" undo state. The geometry is approximate, because Photoshop CS6 reads Illustrator's clipboard data for these destinations.

#### Scenario: Paste as Paths [vector_paste_paths]
- **WHEN** the user chooses Paths for PDF artwork that paints a rectangle
- **THEN** the Work Path holds that rectangle at the document's scale, centred on the canvas, it is the active path, and one undo state is added

#### Scenario: Paste as a Shape Layer [vector_paste_shape]
- **WHEN** the user chooses Shape Layer for the same artwork
- **THEN** one shape layer filled with the foreground colour covers the centred rectangle, the Work Path is unchanged, and one undo state is added

#### Scenario: Scale follows the document resolution [vector_paste_scale]
- **WHEN** PDF artwork is converted for a document at 144 ppi
- **THEN** each point becomes two pixels

#### Scenario: Clips, text and images are not outlines [vector_paste_painted_only]
- **WHEN** the PDF sets a clip with `W n`, draws an image, and paints a path inside a Form XObject with a `/Matrix`
- **THEN** only the painted path is read, transformed by the form matrix and the current transformation matrix
