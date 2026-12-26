## ADDED Requirements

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
