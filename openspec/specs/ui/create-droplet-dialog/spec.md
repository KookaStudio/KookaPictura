# ui/create-droplet-dialog Specification

## Purpose
The `File > Automate > Create Droplet…` command and dialog, and the files it
writes.

## Requirements

### Requirement: Create Droplet command

`File > Automate > Create Droplet…` (`file.automate.create.droplet`) SHALL open
the modal Create Droplet dialog. It SHALL be enabled under the same conditions
as `File > Automate > Batch…`, and SHALL NOT be recordable.

#### Scenario: The command opens the dialog [cd_menu]
- **WHEN** the library holds an action and the command is dispatched
- **THEN** the Create Droplet dialog opens with the panel's selected action chosen

#### Scenario: The command is disabled without actions [cd_menu_disabled]
- **WHEN** the library holds no action
- **THEN** the command is disabled

### Requirement: Create Droplet dialog

The dialog SHALL show a `Save Droplet In` location with a `Choose…` button and
the shared Batch options without the source chooser. Until a location is chosen
it SHALL be the last droplet folder, or the home folder, plus the action's name.
`Suppress File Open Options Dialogs` SHALL default to on. On Linux, outside
Flatpak and Snap, it SHALL offer `Also create desktop launcher`. The last-used
options, folder, and launcher choice SHALL persist separately from Batch's.

#### Scenario: The dialog shows droplet controls [cd_controls]
- **WHEN** the dialog opens for the first time
- **THEN** the location, play, destination, naming, and errors controls are shown, the source chooser is not, and Suppress File Open Options Dialogs is on

#### Scenario: The default location follows the action [cd_default_location]
- **WHEN** another action is chosen before a location is
- **THEN** the location's file name is the new action's name with `.opd`

#### Scenario: Options persist [cd_persist]
- **WHEN** a droplet is created and the dialog is opened again
- **THEN** the previous options and folder are shown, and the stored Batch options are unchanged

#### Scenario: Long paths grow the dialog [cd_long_paths]
- **WHEN** a location or folder path wraps onto more lines while the dialog is open
- **THEN** the dialog grows and no rows overlap

### Requirement: Creating a droplet

OK SHALL refuse options that fail droplet validation and keep the dialog open.
It SHALL ask before replacing an existing droplet or launcher, and SHALL warn,
as Batch does, when the action has an Open step and the override is off. It
SHALL then write the `.opd` file and, when chosen, an executable launcher with
the same base name beside it.

#### Scenario: OK writes the droplet and launcher [cd_create]
- **WHEN** valid options are accepted with the launcher on
- **THEN** the `.opd` file loads as a droplet for that action, and an executable `.desktop` file beside it names it

#### Scenario: Invalid options keep the dialog open [cd_invalid]
- **WHEN** OK is pressed with destination `None` and an action with no save step
- **THEN** the reason is shown, the dialog stays open, and nothing is written

#### Scenario: Replacing a file asks first [cd_overwrite]
- **WHEN** the droplet file exists and the user declines to replace it
- **THEN** the dialog stays open and the file is unchanged
