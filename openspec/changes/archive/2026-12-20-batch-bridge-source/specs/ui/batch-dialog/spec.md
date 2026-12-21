## MODIFIED Requirements

### Requirement: Batch dialog controls

The dialog SHALL embed one `BatchOptionsWidget` with these groups:

- **Play:** `Set` and `Action` combo boxes listing the loaded sets and the
  chosen set's actions, defaulting to the Actions panel's selected set and
  action.
- **Source:** a combo box with exactly `Folder`, `Opened Files`, and `Bridge`, a
  `Choose…` button and folder label, and the `Override Action "Open" Commands`,
  `Include All Subfolders`, `Suppress File Open Options Dialogs`, and
  `Suppress Color Profile Warnings` checkboxes.
- **Destination:** a combo box with exactly `None`, `Save and Close`, and
  `Folder`, a `Choose…` button and folder label, and the
  `Override Action "Save As" Commands` checkbox.
- **File Naming:** a `FileNamingWidget` with six editable field combo boxes
  offering the File Naming tokens and accepting custom text, an `Example:`
  label, a `Starting serial#` spin box (minimum 1), and `Windows`, `Mac OS`,
  and `Unix` compatibility checkboxes, with `Unix` checked and disabled.
- **Errors:** a combo box with `Stop For Errors` and `Log Errors To File`, and
  a `Save As…` button and log path label.

`Choose…` and `Include All Subfolders` SHALL be enabled only for the `Folder`
source. The destination `Choose…` button and the File Naming group SHALL be
enabled only for the `Folder` destination, and
`Override Action "Save As" Commands` only for `Save and Close` and `Folder`.
The error log `Save As…` button SHALL be enabled only for
`Log Errors To File`. The default naming fields SHALL be `Document Name` then
`extension`.

#### Scenario: The dialog shows every group [bd_controls]
- **WHEN** the Batch dialog opens
- **THEN** it contains the Play, Source, Destination, File Naming, and Errors controls with the listed choices

#### Scenario: Controls follow the source and destination [bd_enablement]
- **WHEN** the source is set to `Opened Files` or `Bridge` and the destination to `None`
- **THEN** the source `Choose…`, `Include All Subfolders`, destination `Choose…`, `Override Action "Save As" Commands`, and File Naming controls are disabled

#### Scenario: The example follows the scheme [bd_naming_example]
- **WHEN** the naming fields are `DOCUMENT NAME`, `1 Digit Serial Number`, `extension` with starting serial 3
- **THEN** the example reads `MYFILE3.gif`
