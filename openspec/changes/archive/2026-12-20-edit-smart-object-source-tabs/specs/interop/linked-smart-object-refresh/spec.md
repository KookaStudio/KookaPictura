## ADDED Requirements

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
