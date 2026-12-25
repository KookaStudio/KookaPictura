# document/picture-view-state Specification

## Purpose

Define which bridge state belongs to the outgoing document and which settings persist in the view.

## Requirements

### Requirement: Domain ownership on document replacement

PictureViewRust SHALL delegate document cleanup to private domain state through methods and isolate test overrides through typed injection or test-only compilation.

#### Scenario: Replace a document with pending save options
- **WHEN** a document with queued GIF, profile, raster and Save As choices is replaced
- **THEN** the incoming document has no pending save choices

#### Scenario: Retain preferences while clearing previews
- **WHEN** a view with a move preview, selection caches and a remembered filter replaces its document
- **THEN** the preview and selection caches are empty and the remembered filter survives
