## MODIFIED Requirements

### Requirement: A canvas drop places each file into the current document

The system SHALL place the local image files dropped on the document viewport
(the canvas or the space around it) into the open document one at a time,
through the same sequence as File > Place. The drop handler SHALL accept the
drop and return before the first placement starts. Each file SHALL be placed
as its own new topmost object and SHALL get its own Free Transform session; the
next file SHALL NOT be placed until that session has ended. A PSD/PSB file
SHALL go through the native `place_smart_object` path and every other
supported image through the raster image path. Each successfully placed file
SHALL record the same "Place" history state the Place command records. Escape
or the transform's Cancel control SHALL remove that placement and, when files
remain, ask whether to continue. A file that cannot be decoded SHALL be skipped
without recording a state, without disturbing the other files, and SHALL be
named in the one summary the sequence shows at its end.

#### Scenario: The drop returns before placing [fdr_drop_deferred]

- **WHEN** a supported image file is dropped on the canvas of an open document
- **THEN** the drop is accepted and no layer is added until the event loop runs

#### Scenario: Multiple files place as multiple objects

- **WHEN** two supported image files are dropped on the canvas of an open document and each Free Transform is committed
- **THEN** the first file is placed and transformed while the second is not yet placed, two transform sessions run, and exactly two Place history states are recorded

#### Scenario: A PSD dropped on the canvas stays native

- **WHEN** a `*.psd`/`*.psb` file is dropped on the canvas
- **THEN** it is placed through the native smart-object path and its embedded payload equals the file's bytes

#### Scenario: A file that fails to decode is skipped

- **WHEN** a drop contains one supported image and one undecodable file
- **THEN** the supported image is placed, no object or history state is recorded for the undecodable file, and the summary names it

#### Scenario: Escape removes one dropped placement [fdr_drop_escape]

- **WHEN** two files are dropped, Escape ends the first transform, and the continue prompt is answered Continue
- **THEN** the first placement is removed, the second is placed and transformed, and one Place state remains
