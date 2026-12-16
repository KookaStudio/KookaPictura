# ui/keyboard-shortcut-sets Specification

## Purpose
Let users keep named sets of keyboard shortcuts, summarize them, use the legacy channel shortcuts, and capture a set in a workspace.

## Requirements

### Requirement: Named sets are listed and chosen

The Keyboard Shortcuts dialog SHALL offer a Set menu listing Photoshop Defaults and every saved set. Choosing a set SHALL replace the working bindings with the defaults overlaid with that set. When the working bindings differ from the active set, choosing another set SHALL ask whether to save the changes, and Cancel SHALL keep the previous set and bindings.

#### Scenario: Set menu lists saved sets [kss_set_menu]
- **WHEN** two sets are saved and the dialog opens
- **THEN** the Set menu lists Photoshop Defaults first and both sets

#### Scenario: Switching loads the set's bindings [kss_switch]
- **WHEN** a saved set binds a command and the user chooses it
- **THEN** that command shows the set's binding and the others show their defaults

#### Scenario: Switching a modified set asks to save [kss_switch_prompt]
- **WHEN** the working bindings of a saved set are edited and another set is chosen
- **THEN** the dialog asks to save, Save writes the first set, and the other set is then loaded

#### Scenario: Cancelling the prompt keeps the set [kss_cancel]
- **WHEN** the save prompt is cancelled
- **THEN** the Set menu returns to the previous set and the edited bindings remain

### Requirement: Unsaved edits mark the set modified

The Set menu SHALL show the active set's name followed by "(modified)" while the working bindings differ from the defaults overlaid with the active set.

#### Scenario: Edit marks the set modified [kss_modified]
- **WHEN** a binding is changed and then restored by Undo
- **THEN** the Set menu shows "(modified)" after the change and not after the undo

### Requirement: Save Set, Save Set As, and Delete Set

Save Set SHALL write the working bindings as sparse overrides to the active set, or ask for a name when Photoshop Defaults is active. Save Set As SHALL ask for a name, refuse an empty name, a name over 64 characters, and the name Photoshop Defaults, and ask before replacing an existing set. Delete Set SHALL be unavailable for Photoshop Defaults and otherwise delete the set after confirmation and return to Photoshop Defaults. These actions SHALL write to disk immediately, even if the dialog is later cancelled.

#### Scenario: Save on Defaults asks for a name [kss_save_defaults]
- **WHEN** Save Set is used while Photoshop Defaults is active
- **THEN** the name prompt appears and the set is saved under the entered name and becomes active

#### Scenario: Save and Save As write sets [kss_save]
- **WHEN** a set is saved, edited, saved again, and saved as another name
- **THEN** each file holds only the bindings differing from the defaults and the new name is the active set

#### Scenario: Invalid names are refused [kss_name_refused]
- **WHEN** Save Set As is given an empty name, a name over 64 characters, or Photoshop Defaults
- **THEN** a warning is shown and no set is written

#### Scenario: Delete removes the set [kss_delete]
- **WHEN** the active set is deleted
- **THEN** its file is removed, the Set menu returns to Photoshop Defaults, and the bindings are the defaults

### Requirement: Sets persist in the configuration folder and the reset clears them

Sets SHALL be stored one file each under the `shortcuts` folder of the configuration directory, and the active set name SHALL persist across launches. A named set that cannot be loaded SHALL leave Photoshop Defaults active and report it once. The startup profile reset SHALL remove the shortcut sets.

#### Scenario: Active set survives relaunch [kss_persisted]
- **WHEN** a set is made active in the dialog and the application restarts
- **THEN** the same set is active and listed

#### Scenario: Missing active set falls back [kss_missing_set]
- **WHEN** the stored active set has no file
- **THEN** Photoshop Defaults is active

#### Scenario: Reset clears sets [kss_reset]
- **WHEN** the startup profile reset is confirmed
- **THEN** the shortcut set files are removed

### Requirement: Settings backup carries shortcut sets

Exporting settings SHALL include every shortcut set file and importing SHALL restore them, replacing the sets on disk. A backup without shortcut sets SHALL still import.

#### Scenario: Backup round trip [kss_backup]
- **WHEN** settings are exported with a set, the set is deleted, and the backup is imported
- **THEN** the set exists again, and a backup lacking sets imports without error

### Requirement: Summarize exports the resolved set as HTML

Summarize SHALL ask for a file name and write an HTML document titled with the set name listing Application Menus, Panel Menus and Tools sections, every command with its shortcuts including unbound commands, with all text escaped.

#### Scenario: Summary has three sections [kss_summarize]
- **WHEN** Summarize is used on a set binding a command
- **THEN** the file holds the three sections, the command with its binding, and an unbound command

#### Scenario: Summary escapes markup [kss_summarize_escape]
- **WHEN** the set name contains markup characters
- **THEN** the file holds them escaped

### Requirement: Use Legacy Channel Shortcuts

With Use Legacy Channel Shortcuts on, the Channels panel SHALL label the composite row Ctrl+~ and the channels from Ctrl+1 for multi-channel modes, and these keys SHALL toggle the rows from anywhere in the window. Single-channel modes SHALL drop each digit by one. View > 100% SHALL move from Ctrl+1 to Ctrl+Alt+0, and back when the option is turned off. The move SHALL follow the option, not a set: it SHALL be re-derived whenever a set is loaded or applied and at startup, and SHALL NOT be written into a saved set. The choice SHALL persist.

#### Scenario: Legacy relabels channels and moves 100% [kss_legacy_labels]
- **WHEN** the option is turned on for an RGB document
- **THEN** the rows read Ctrl+~, Ctrl+1, Ctrl+2, Ctrl+3, with the first alpha Ctrl+4, and 100% holds Ctrl+Alt+0

#### Scenario: Legacy keys toggle channels [kss_legacy_keys]
- **WHEN** Ctrl+1 and Ctrl+` are pressed from the canvas
- **THEN** Ctrl+1 shows only the red channel, Ctrl+` shows all of them, and Ctrl+5 does nothing

#### Scenario: Legacy move is not saved in sets [kss_legacy_not_in_sets]
- **WHEN** a set is saved while the option is on
- **THEN** the set file holds neither 100% nor Window > Reset Interface and the set is not shown as modified

#### Scenario: Applying a set keeps the move [kss_legacy_apply]
- **WHEN** a set is applied through a workspace switch while the option is on
- **THEN** 100% still holds Ctrl+Alt+0

#### Scenario: Loading a set keeps the move [kss_legacy_load]
- **WHEN** a set is chosen in the dialog while the option is on
- **THEN** 100% shows Ctrl+Alt+0 and the set is not shown as modified

#### Scenario: Startup derives the move [kss_legacy_startup]
- **WHEN** the application starts with the option stored on and no 100% override stored
- **THEN** 100% holds Ctrl+Alt+0 and Ctrl+1 is free for the Channels panel

#### Scenario: Legacy choice survives relaunch [kss_legacy_persisted]
- **WHEN** the option is accepted and the application restarts
- **THEN** it is still on

### Requirement: Workspaces capture a shortcut set

The New Workspace dialog SHALL offer to capture keyboard shortcuts and menus. A workspace that captured shortcuts SHALL apply its set when switched to. Capturing with unsaved bindings SHALL save them as a set named after the workspace; if an unrelated set already has that name the user SHALL be asked to replace it, and answering No SHALL save under "<name> shortcuts", then "<name> shortcuts 2" and so on, every name within the 64-character limit with the base truncated rather than the suffix. A failed save SHALL be reported and SHALL NOT make a set active. A missing captured set SHALL leave Photoshop Defaults active and report it once. The workspace store SHALL keep the captured set name and omit it when nothing was captured.

#### Scenario: Dialog offers capture [kss_ws_dialog]
- **WHEN** New Workspace is invoked
- **THEN** the dialog has a name field and enabled Keyboard Shortcuts and Menus checkboxes

#### Scenario: Capture references the active set [kss_ws_capture]
- **WHEN** a workspace is created capturing shortcuts while a saved, unchanged set is active
- **THEN** the workspace records that set's name

#### Scenario: Capture saves modified bindings [kss_ws_capture_modified]
- **WHEN** a workspace is created capturing shortcuts while the live bindings differ from the active set
- **THEN** a set named after the workspace is saved, made active, and recorded

#### Scenario: Capture asks before replacing a set [kss_ws_replace]
- **WHEN** a workspace captures modified bindings and an unrelated set has the workspace's name
- **THEN** a Yes/No confirmation is shown; No saves "<name> shortcuts" and keeps the existing set, Yes replaces it

#### Scenario: Generated names stay within the limit [kss_ws_name_limit]
- **WHEN** the workspace name is 64 characters and the first generated names are taken
- **THEN** the saved name is the truncated base plus " shortcuts 2", at most 64 characters

#### Scenario: Failed capture save is reported [kss_ws_save_failed]
- **WHEN** the set cannot be written
- **THEN** a status message names the set and no set is recorded or made active

#### Scenario: Switching applies the captured set [kss_ws_switch]
- **WHEN** another workspace is chosen and then the capturing workspace
- **THEN** the captured set's bindings are applied

#### Scenario: Missing captured set falls back [kss_ws_missing]
- **WHEN** the captured set's file is gone and the workspace is switched to
- **THEN** Photoshop Defaults apply and a status message names the set

#### Scenario: Store keeps the captured set [kss_ws_store]
- **WHEN** a capturing and a non-capturing workspace are saved and loaded
- **THEN** only the first reports a captured set

### Requirement: Workspace commands accept shortcuts

The built-in Window > Workspace commands SHALL accept a user shortcut and switch workspace when it is pressed.

#### Scenario: Workspace command takes a shortcut [kss_ws_shortcut]
- **WHEN** Ctrl+Shift+F7 is bound to Window > Workspace > Painting and pressed
- **THEN** the Painting workspace becomes active

### Requirement: User workspace commands accept shortcuts

The Keyboard Shortcuts dialog SHALL list every user workspace command under
`Window > Workspace` and SHALL let it be bound like any other command. Pressing
the binding SHALL switch to that workspace. The binding SHALL persist across a
relaunch, SHALL be saved in and loaded from shortcut sets, and SHALL stay with
the workspace when it is renamed.

#### Scenario: The dialog lists user workspaces [kss_user_ws_listed]

- **WHEN** user workspace Alpha exists and the dialog is opened
- **THEN** an Alpha row is listed under `Window > Workspace`

#### Scenario: A user workspace takes a shortcut [kss_user_ws_shortcut]

- **WHEN** Ctrl+Shift+F8 is bound to Alpha, Essentials is made active, and the
  key is pressed
- **THEN** Alpha becomes the active workspace

#### Scenario: The binding survives a relaunch [kss_user_ws_persisted]

- **WHEN** Alpha is bound to Ctrl+Shift+F8 and the application is relaunched
- **THEN** Alpha's command holds Ctrl+Shift+F8 and pressing it switches to Alpha

#### Scenario: The binding follows a rename [kss_user_ws_rename]

- **WHEN** Alpha is bound to Ctrl+Shift+F8, renamed to Gamma, and the
  application is relaunched
- **THEN** the Gamma row holds Ctrl+Shift+F8 and pressing it switches to Gamma

#### Scenario: A set carries the binding [kss_user_ws_set]

- **WHEN** Alpha's binding is saved in a set, the dialog switches to Photoshop
  Defaults, then back to that set
- **THEN** Alpha is unbound under Defaults and holds the binding again under
  the set

### Requirement: Deleting a user workspace drops its bindings

Deleting a user workspace SHALL remove its command's live binding and SHALL
remove its entry from every saved shortcut set that holds one, leaving every
other entry of those sets unchanged. A set without an entry for the workspace
SHALL NOT be rewritten. A later workspace that receives the same record id
SHALL start unbound.

#### Scenario: The live binding is freed [kss_user_ws_delete_live]

- **WHEN** Alpha is bound to Ctrl+Shift+F8 and deleted
- **THEN** no command holds Ctrl+Shift+F8 and the saved session overrides have
  no entry for Alpha's id

#### Scenario: Every saved set is scrubbed [kss_user_ws_delete_sets]

- **WHEN** two saved sets bind Alpha and also rebind `File > New`, a third set
  does not mention Alpha, and Alpha is deleted
- **THEN** neither of the first two files holds Alpha's id, both keep their
  `File > New` binding, and the third file is unchanged

#### Scenario: A reused id starts unbound [kss_user_ws_delete_reuse]

- **WHEN** Alpha is bound and deleted, and a new workspace Beta receives
  Alpha's record id
- **THEN** Beta's command has no binding, live or after loading any saved set
