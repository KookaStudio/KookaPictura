# interop/linked-smart-object-refresh Specification

## Purpose
Allow a user to create direct external links and explicitly inspect and update supported linked sources.

## Requirements

### Requirement: Linked source inspection and update require user consent

The application SHALL open using saved previews and SHALL NOT inspect or read a recorded external path without the user's explicit authorization for the displayed exact path, document generation and open. Consent SHALL expire on reopen or a change of path or document generation. Before inspection it SHALL identify status as Unknown. After authorization it SHALL report Changed when both size and UTC modification time are available and interpretable and either differs, Missing or Unreadable on those failures, and Unknown when revision is insufficient or equal; metadata equality SHALL NOT establish unchanged content. Versions 2 and 3 without timestamps SHALL be Unknown unless missing or unreadable. The user SHALL be able to explicitly select Changed or Unknown sources for update. It SHALL NOT access nested recorded paths. Declining or failing inspection or refresh SHALL retain the existing record and preview. Updates SHALL preserve geometry, masks, effects and filters and update every shared instance together as one undoable operation.

#### Scenario: Open without consent [linked_no_consent]
- **WHEN** a document with an external link is opened and inspection is declined
- **THEN** the recorded path is not accessed, its status is unknown, and its saved preview remains visible

#### Scenario: Inspect and update a changed source [linked_refresh]
- **WHEN** the user authorizes inspection after a direct source has changed and selects it for update
- **THEN** every sharing instance uses the updated source and Undo restores the previous record and previews

#### Scenario: Missing or invalid source [linked_missing]
- **WHEN** an authorized inspection or update finds a missing, unreadable, or incompatible source
- **THEN** it reports the failure and retains the recorded link and saved preview

#### Scenario: Consent expires and nested links remain inaccessible [linked_consent_scope]
- **WHEN** a document is reopened or its authorized path or document generation changes, or an authorized source contains nested links
- **THEN** the application requires fresh consent for changed direct paths and never accesses nested recorded paths

#### Scenario: Revision is insufficient or equal [linked_revision_unknown]
- **WHEN** a version 2 or 3 link is inspected, revision metadata is insufficient, or saved size and UTC modification time equal the current values
- **THEN** its status is Unknown and the user can explicitly select it for update, including when its bytes changed without changing those metadata

### Requirement: Convert an embedded source to a linked source

The application SHALL offer conversion for supported embedded Smart Objects by exporting the source to a user-selected file and replacing its embedded record with a supported external record. Eligibility SHALL be limited to editable documents and unambiguous embedded PSD/PSB sources with decodable 8-bit RGB content and supported page, crop and geometry for every sharing instance. Each instance SHALL have a usable saved preview and use the renderer’s Pixels route; unsupported, unmaterialized or ambiguous sources SHALL be refused. Conversion SHALL preserve shared source identity, transforms, masks, effects and filters. It SHALL stage the document and export original bytes through a temporary file and atomic no-replace publication, refusing every existing destination including symlinks; it SHALL never overwrite. It SHALL commit only after successful export and staging. Cancellation or failure SHALL leave the document and history unchanged, preserve existing destination files, and never publish an incomplete destination. Undo SHALL restore the embedded state without deleting the exported file.

#### Scenario: Convert a shared source [linked_convert]
- **WHEN** the user exports an eligible embedded source and converts it to a link
- **THEN** all instances keep their appearance and share the new external record, and Undo restores the embedded source while retaining the exported file

#### Scenario: Unsafe destination or interrupted export [linked_export_safety]
- **WHEN** the destination already exists, is an alias of an existing file, or writing or publishing the export fails
- **THEN** no existing destination is modified, no incomplete destination is published, and document and history remain unchanged

#### Scenario: Conversion eligibility is checked across instances [linked_eligibility]
- **WHEN** any sharing instance has unsupported geometry or cannot retain or reproduce a usable preview, or the embedded source has unsupported format or depth or ambiguous identity
- **THEN** conversion is refused without exporting or changing the document

#### Scenario: Conversion is cancelled or fails [linked_convert_failure]
- **WHEN** export is cancelled or fails
- **THEN** the document and history remain unchanged

### Requirement: Edit a direct local linked source in a document tab

Edit Contents SHALL open a supported direct linked PSD, PSB, PNG, JPEG, or TIFF as a file-backed document tab after the user authorizes the displayed exact path. Menu eligibility SHALL NOT access the filesystem. An already-open source SHALL be activated. The editor SHALL save in the original file format when saving in place. A successful in-place save SHALL refresh the authorized parent and every instance of that same linked source without changing placement or unlinking it. Closing with Save SHALL take this path. Closing without saving or saving to a different filename SHALL NOT refresh the original source. A removed parent, replaced document generation, or changed link SHALL prevent a stale refresh. Update failure SHALL retain the existing parent preview.

#### Scenario: Edit and save the original linked document [linked_edit_source_tab]

- **WHEN** a user authorizes the exact path, opens a linked source in a tab, edits the pixels, and saves it
- **THEN** the original file SHALL contain the edits and shared instances in the authorized parent SHALL refresh in one undoable operation while the source remains linked

#### Scenario: Close a linked editor with Save or Discard [linked_edit_close]

- **WHEN** a modified linked editor tab is closed and the user chooses Save or Discard
- **THEN** Save SHALL write and refresh the source before closing, and Discard SHALL leave the file and parent unchanged

#### Scenario: Decline access to a linked editing source [linked_edit_decline]

- **WHEN** the user declines authorization, or opens the Edit Contents menu without selecting the command
- **THEN** the application SHALL leave the parent and source unchanged and SHALL NOT read the recorded file
