## MODIFIED Requirements

### Requirement: An interactive raw open shows Pictura Raw before the document

An interactive raw open SHALL decode the file off the GUI thread, then show the
Pictura Raw dialog on the decoded image before any document opens. OK without
Shift SHALL develop the image at full size with the dialog's settings and open
a new 16-bit RGB document named after the file, with one opaque
Background-style layer and one "Open" history state. OK with Shift SHALL open
the file as a Smart Object (`document/raw-smart-object`). Cancel SHALL open no
document and report the open as cancelled.

#### Scenario: OK opens a 16-bit document [raw_open_dialog_ok]

- **WHEN** a synthetic 16 × 12 DNG is opened interactively and the dialog is accepted
- **THEN** the dialog was shown while no new document existed, and one document opens, 16-bit RGB, 16 × 12, with one layer and one history state

#### Scenario: Cancel opens nothing [raw_open_dialog_cancel]

- **WHEN** the same DNG is opened interactively and the dialog is cancelled
- **THEN** the open reports Cancelled and the document count is unchanged
