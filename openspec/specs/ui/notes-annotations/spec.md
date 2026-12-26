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

### Requirement: Preserve note edit context
The editor SHALL keep pending author edits on their original note and reuse creation settings across documents and sessions.

#### Scenario: Navigate during author input
- **WHEN** a note is switched during author input
- **THEN** the original note receives the edit

#### Scenario: Reuse note defaults
- **WHEN** a document opens or tool settings are restored
- **THEN** new notes inherit the saved author and colour

### Requirement: Preserve source note metadata and geometry
The editor SHALL retain unedited PSD annotation fields and map PDF anchors through page geometry.

#### Scenario: Edit imported records
- **WHEN** a PSD note is modified
- **THEN** legacy authors and untouched record fields retain their bytes

#### Scenario: Import transformed page
- **WHEN** an imported PDF has inherited rotation and media offsets
- **THEN** note positions follow the rendered page
