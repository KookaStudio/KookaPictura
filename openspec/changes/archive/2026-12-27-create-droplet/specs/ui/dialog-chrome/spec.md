# ui/dialog-chrome delta

## MODIFIED Requirements

### Requirement: Dialogs are frameless with a drawn title bar

The system SHALL show every top-level Qt-drawn `QDialog` (including message
boxes and input dialogs) as a frameless window
(`Qt::FramelessWindowHint`). The dialog SHALL draw a title bar showing its
window title and a close button that rejects it, plus a 1 px outline. The
dialog's own content SHALL sit below the title bar and SHALL NOT be covered
by it.

#### Scenario: A dialog is frameless [dc_frameless]

- **WHEN** a dialog such as New Document is shown
- **THEN** its window flags include `Qt::FramelessWindowHint` and it has a
  visible title bar whose label is the dialog's window title

#### Scenario: Content stays clear of the title bar [dc_content_below]

- **WHEN** a dialog is shown with the chrome
- **THEN** every child widget of the dialog's layout lies below the title bar

#### Scenario: A progress dialog's label stays clear [dc_progress_label]

- **WHEN** a `QProgressDialog`, which has no layout, is shown with the chrome
- **THEN** its label text lies below the title bar

#### Scenario: A restyled message box stays clear [dc_restyled_box]

- **WHEN** a shown message box rebuilds its layout after a style change
- **THEN** its text still lies below the title bar

#### Scenario: The close button rejects [dc_close_rejects]

- **WHEN** the title bar's close button is clicked
- **THEN** the dialog finishes with `QDialog::Rejected`

#### Scenario: The title follows the dialog [dc_title_tracks]

- **WHEN** the dialog's window title changes while it is open
- **THEN** the title bar shows the new title
