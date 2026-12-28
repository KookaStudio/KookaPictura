# document/droplets Specification

## Purpose
The `.opd` droplet: a self-contained copy of an action and its Batch options,
how it is validated and run from the command line, and its desktop launcher.

## Requirements

### Requirement: Droplet file

A droplet SHALL be a UTF-8 JSON file with the `.opd` extension holding a format
marker, a format version, a name, the Batch options, and an embedded action set.
The embedded set SHALL contain the chosen action and every action it reaches
through Play and Conditional steps, and no other action. A droplet SHALL run
from its embedded actions and SHALL NOT read the user's action library. A file
that is not a droplet, has an unsupported version, or is malformed SHALL be
refused with a named error before any input is processed.

#### Scenario: A droplet round-trips [dr_round_trip]
- **WHEN** a droplet with every step kind is written and read back
- **THEN** the options and embedded actions are equal to the originals

#### Scenario: Only reachable actions are embedded [dr_embed_reachable]
- **WHEN** a droplet is created for an action that plays a second action in a set holding a third
- **THEN** the droplet holds the first two actions and not the third

#### Scenario: The format is stable [dr_format_stable]
- **WHEN** the checked-in version 1 droplet is read
- **THEN** it yields the expected options and steps

#### Scenario: A malformed droplet is refused [dr_malformed]
- **WHEN** a file that is not JSON, lacks the format marker, or has a newer version is read
- **THEN** each is refused with an error naming the problem

#### Scenario: An edited action does not change a droplet [dr_edit_after_create]
- **WHEN** the source action is changed after the droplet was created and the droplet runs
- **THEN** the embedded steps run

### Requirement: Droplet validation

A droplet SHALL be validated both when it is created and when it runs, by the
Batch rules other than the source rule. A droplet with destination `None` SHALL
also be refused unless its action reaches an enabled Save or Save As step.

#### Scenario: Destination None without a save step is refused [dr_none_needs_save]
- **WHEN** a droplet with destination `None` names an action with no Save or Save As step
- **THEN** it is refused with an error about the missing step, and is accepted once the action has one

#### Scenario: Batch rules apply [dr_batch_rules]
- **WHEN** a droplet's destination folder does not exist
- **THEN** it is refused with an error naming the folder

### Requirement: Droplet inputs

Dropped files SHALL be processed in the order given. A dropped folder SHALL
contribute its openable files in Batch order, including subfolders only when
`Include All Subfolders` is on. A file reached more than once SHALL be processed
once. A path that does not exist and a folder with no openable file SHALL each
be an input error under the droplet's error policy.

#### Scenario: Folders follow Include All Subfolders [dr_inputs_folder]
- **WHEN** a folder with a nested image is given with the option off and then on
- **THEN** the nested image is an input only when the option is on

#### Scenario: Repeated files run once [dr_inputs_dedupe]
- **WHEN** a file and its parent folder are both given
- **THEN** the file is one input

#### Scenario: An unusable input follows the error policy [dr_inputs_error]
- **WHEN** a missing file, an empty folder, and a good file are given with `Log Errors To File`
- **THEN** the good file is processed and the log names the other two

### Requirement: Recorded save steps

In a droplet run a Save step SHALL save the active document to its own file,
not to the file recorded with the step. A Save As step that is not overridden
SHALL write to the recorded folder in the recorded format under the input's own
name.

#### Scenario: A Save step saves the input [dr_save_step]
- **WHEN** a droplet whose Save step was recorded on another file runs over two images
- **THEN** both images are replaced by their results and the recorded file is unchanged

#### Scenario: A Save As step keeps the input's name [dr_save_as_step]
- **WHEN** a droplet whose Save As step recorded a path runs over two images
- **THEN** the recorded folder holds one result per image, and the recorded file and both images are unchanged

### Requirement: Droplet command line

`pictura --droplet <file.opd> <paths…>` SHALL run the droplet over the paths
without showing the main window, and SHALL then exit. The status SHALL be 0 when
every input was processed, 1 when an input failed or the run was cancelled, and
2 when the droplet could not start. With `--headless` the run SHALL need no
display, SHALL write messages to stderr, and SHALL fail an input whose action
opens a dialog rather than wait, without running the action's later steps. A
run SHALL NOT modify the user's action library, session, workspaces, or
preferences, and SHALL NOT migrate them.

#### Scenario: A headless run writes the destination [dr_cli_run]
- **WHEN** a droplet with destination `Folder` runs headless over an image
- **THEN** the processed image is in the destination folder, the original is unchanged, and the status is 0

#### Scenario: A failed input sets the status [dr_cli_failure]
- **WHEN** a headless droplet with `Stop For Errors` is given an unreadable image
- **THEN** stderr names the image and the status is 1

#### Scenario: An unusable droplet sets the status [dr_cli_refused]
- **WHEN** the droplet file is malformed, or no paths are given
- **THEN** stderr says why and the status is 2

#### Scenario: The profile is untouched [dr_profile_untouched]
- **WHEN** a droplet runs with a saved action library and session present
- **THEN** every profile file is byte-identical afterwards, and only diagnostic logs and empty lock files are added

#### Scenario: An unmigrated profile is untouched [dr_profile_unmigrated]
- **WHEN** a droplet runs with preferences still in the session store
- **THEN** the session store is unchanged and no preferences file is created

#### Scenario: The History Log is completed [dr_history_log]
- **WHEN** a droplet runs with the History Log enabled
- **THEN** the log ends with the Quit entry

#### Scenario: A dialog fails a headless input [dr_headless_dialog]
- **WHEN** a headless droplet's action opens a dialog
- **THEN** the run ends, and the input fails with an error naming the dialog

#### Scenario: A dialog stops the later steps [dr_dialog_stops]
- **WHEN** a headless droplet's action opens a dialog before a Save step
- **THEN** the input fails and its file is unchanged

#### Scenario: Progress window and headless output match [dr_output_matches]
- **WHEN** the same droplet and input run with and without `--headless`
- **THEN** the outputs are byte-identical

### Requirement: Desktop launcher entry

A launcher SHALL be a valid Desktop Entry of type `Application` whose `Exec`
runs the application with `--droplet`, the droplet's absolute path, and `%F`.
Paths SHALL be quoted so that spaces, quotes, `$`, `%`, backslashes, and
non-ASCII characters survive. A path with a control character SHALL be refused.

#### Scenario: Exec round-trips special paths [dr_launcher_quoting]
- **WHEN** a launcher is generated for paths with spaces, quotes, `$`, `%`, backslashes, and non-ASCII characters
- **THEN** decoding `Exec` by the Desktop Entry rules yields the original paths

#### Scenario: A control character is refused [dr_launcher_control]
- **WHEN** the droplet path contains a newline
- **THEN** no launcher is generated
