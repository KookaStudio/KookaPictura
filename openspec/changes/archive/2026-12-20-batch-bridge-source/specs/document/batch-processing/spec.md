## ADDED Requirements

### Requirement: Bridge source resolution

A `Bridge` source SHALL resolve to the Files panel's selected files when any
files are selected; selected files SHALL be processed in the Files panel's
display order and
SHALL take precedence over the current folder. When no files are selected, the
source SHALL resolve to the regular files directly in the Files panel's current
folder whose extension the application can open, skipping hidden entries and
subfolders, in the same order as a `Folder` source. When the Files panel is
unavailable, the batch SHALL refuse to start with a diagnostic.

#### Scenario: Bridge current folder processes its files [bp_source_bridge_folder]
- **WHEN** the Files panel is at a folder holding two openable images and a subfolder with another image, no file is selected, and a `Bridge` batch runs
- **THEN** the two top-level images are processed and the subfolder image is not

#### Scenario: Bridge selected files take precedence [bp_source_bridge_selected]
- **WHEN** the Files panel is at a folder holding two openable images and one of them is selected, and a `Bridge` batch runs
- **THEN** only the selected image is processed and the other image is unchanged

## MODIFIED Requirements

### Requirement: Batch options validation

A batch SHALL be described by: the action (set and action name), the source
(`Folder` with a path and `Include All Subfolders`, `Opened Files`, or
`Bridge`), `Override Action "Open" Commands`, `Suppress File Open Options
Dialogs`, `Suppress Color Profile Warnings`, the destination (`None`,
`Save And Close`, or `Folder` with a path), `Override Action "Save As"`
Commands, the File Naming scheme, and the error policy (`Stop For Errors` or
`Log Errors To File` with a path). Before any input is processed, the system
SHALL refuse the batch with a named diagnostic when the action does not exist in
the loaded library, when a Folder source path is not an existing directory, when
a Folder destination path is not an existing directory, when a Folder
destination's scheme fails the unique-field rule, when `Log Errors To File` has
no path, or when `Override Action "Save As" Commands` is on and neither the
action nor any action it reaches through Play steps contains an enabled
`Save As` step. A `Bridge` source SHALL NOT require a source folder path.

#### Scenario: A missing action refuses the batch [bp_validate_action]
- **WHEN** the batch names an action that is not in the library
- **THEN** validation fails naming the action and no input is processed

#### Scenario: Override Save As needs a Save As step [bp_validate_save_step]
- **WHEN** `Override Action "Save As" Commands` is on and the action and its played actions contain no enabled Save As step
- **THEN** validation fails with the Save As diagnostic

#### Scenario: A nested Save As step satisfies the override [bp_validate_nested_save]
- **WHEN** the action contains only a Play step whose target action contains an enabled Save As step
- **THEN** validation passes the Save As check

#### Scenario: Folder paths must exist [bp_validate_folders]
- **WHEN** the source folder or the destination folder does not exist
- **THEN** validation fails naming that folder

#### Scenario: A Bridge source needs no source folder [bp_validate_bridge]
- **WHEN** the source is `Bridge` and the source folder is empty
- **THEN** validation passes the source-folder check
