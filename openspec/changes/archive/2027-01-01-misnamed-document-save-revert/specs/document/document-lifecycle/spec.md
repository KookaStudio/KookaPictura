## ADDED Requirements

### Requirement: Revert reads the file by its content

Revert, and the automatic reload of a changed file, SHALL choose the decoder from the file's content and not from its extension. A Photoshop or Photoshop PDF file with another extension SHALL reload with its layers.

#### Scenario: Revert of a misnamed file [dl_revert_by_content]

- **WHEN** a layered Photoshop file and a layered Photoshop PDF, each named `renamed.dat`, and a PNG named `image.psd` are opened with Open As, edited, and reverted
- **THEN** the first two have their layers again and the third shows the PNG's pixels

### Requirement: Save offers Save As for an extension without a save format

When the document's path has an extension that names no save format, or has no extension, File > Save SHALL open Save As. Cancelling SHALL leave the file, the document and its path unchanged. A linked Smart Object source SHALL NOT be redirected to Save As.

#### Scenario: Save of a misnamed file [dl_save_unknown_extension]

- **WHEN** a PNG named `renamed.dat` and one named `renamed` are opened with Open As and saved with File > Save
- **THEN** Save As opens; cancelling keeps the path, and choosing a PNG name writes that file and leaves the original unchanged
