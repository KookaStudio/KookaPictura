## MODIFIED Requirements

### Requirement: Edit Purge drops undo history and restore points

Edit > Purge > Undo, Histories and All SHALL be enabled with a document. Undo SHALL clear the active document's undo and redo states. Histories and All SHALL clear these states in every open document without switching documents. Each affected history SHALL retain only the current state and its named restore points. The commands SHALL preserve the image and SHALL NOT record an undoable edit. All SHALL also clear the application clipboard and its own system clipboard export. Histories SHALL leave the clipboard intact.

#### Scenario: Purge Undo keeps restore points

- **WHEN** Purge > Undo runs after a restore point was added
- **THEN** the undo stack collapses to the current state and the restore point remains

#### Scenario: Histories clears all documents [purge_histories]

- **WHEN** two documents have undo states and snapshots and the user invokes Histories
- **THEN** both keep their current images and snapshots with no undo or redo, and the active document and clipboard are unchanged

#### Scenario: All clears all histories and the clipboard [purge_all]

- **WHEN** two edited documents have snapshots and the user invokes All after copying an image
- **THEN** both keep their images and snapshots with no undo or redo, and the application copy and its system export are cleared

#### Scenario: All preserves a replacement clipboard image [purge_foreign]

- **WHEN** another application replaces the exported image before Purge > All runs
- **THEN** the application copy is cleared and the replacement remains on the system clipboard
