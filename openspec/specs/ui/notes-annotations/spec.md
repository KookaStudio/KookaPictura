# ui/notes-annotations Specification

## Purpose

Define Notes metadata, editing, and editable annotation storage for supported document formats.

## Requirements

### Requirement: Note tool metadata
The editor SHALL offer Author and Color controls for new and selected notes and draw each icon using its own colour outside the composite.

#### Scenario: Edit note options
- **WHEN** a note is created and its author or colour changed
- **THEN** the selected note reflects its own metadata and undo restores the previous value

### Requirement: Editable annotation storage
The editor SHALL preserve ordered text notes with author, colour and document coordinates when saving and reopening supported PSD, TIFF and notes-enabled PDF files.

#### Scenario: PSD notes
- **WHEN** a PSD is reopened, edited and saved again
- **THEN** Unicode notes survive and deleted notes stay deleted

#### Scenario: TIFF notes
- **WHEN** annotated layered and flattened TIFF files are reopened
- **THEN** notes survive independently of layer storage

#### Scenario: PDF notes
- **WHEN** a PDF is saved with notes enabled
- **THEN** nonprinting text annotations carry note metadata and can be reopened

#### Scenario: Damaged annotations
- **WHEN** a note record is truncated
- **THEN** its decoder rejects the record without reading past the block
