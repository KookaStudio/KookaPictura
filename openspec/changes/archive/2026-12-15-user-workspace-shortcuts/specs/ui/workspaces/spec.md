## ADDED Requirements

### Requirement: User workspaces are commands

Each user workspace SHALL be a command in the command registry under
`Window > Workspace`, with the id `window.workspace.<record id>` and the
workspace's name as its label, shown verbatim. The command SHALL be listed in
the workspace section of the menu, checked while its workspace is active, and
SHALL switch to its workspace when run. Creating a user workspace SHALL add the
command at once; deleting it SHALL remove the command. At startup the commands
SHALL exist before the stored key bindings and menu customization are applied.

#### Scenario: Creating a workspace adds its command [wsc_command_added]

- **WHEN** a user workspace named Alpha is created
- **THEN** the registry lists a `window.workspace.<id>` command labelled Alpha
  under `Window > Workspace`, and the menu shows it once, in the workspace
  section

#### Scenario: Running the command switches workspace [wsc_command_runs]

- **WHEN** Essentials is active and the Alpha command is dispatched
- **THEN** Alpha becomes the active workspace and its menu item is checked

#### Scenario: Deleting a workspace removes its command [wsc_command_removed]

- **WHEN** a non-active user workspace is deleted
- **THEN** its command is no longer in the registry or the menu

#### Scenario: The command exists after a restart [wsc_command_restart]

- **WHEN** a user workspace exists and the application is restarted
- **THEN** its command is in the registry with the same id and label

### Requirement: Rename Workspace

`Window > Workspace > Rename Workspace…` SHALL rename a user workspace. It is
not a CS6 command; it is an addition by owner decision. It SHALL be enabled only
while at least one user workspace exists, and SHALL offer a chooser of the user
workspaces (built-in presets are not renamable) followed by a name field
prefilled with the current name. The new name SHALL follow the New Workspace
name rules; a rejected name SHALL change nothing. A rename SHALL keep the
workspace's record id, command id, layout, captured sets and menu position,
SHALL relabel its command, and SHALL persist across a restart. Renaming the
active workspace SHALL keep it active and update the switcher and the Reset
label.

#### Scenario: A workspace is renamed in place [wsr_rename]

- **WHEN** user workspace Alpha is renamed to Gamma
- **THEN** the menu shows Gamma where Alpha was, Alpha is gone, and the
  command id is unchanged

#### Scenario: Renaming the active workspace [wsr_active]

- **WHEN** the active workspace Alpha is renamed to Gamma
- **THEN** Gamma is active and checked, the switcher shows Gamma, and the
  Reset item reads `Reset Gamma`

#### Scenario: An invalid new name is refused [wsr_refused]

- **WHEN** Alpha is renamed to an empty name, to `Painting`, or to the name of
  another user workspace
- **THEN** the rename is refused and Alpha keeps its name

#### Scenario: Rename is unavailable without user workspaces [wsr_unavailable]

- **WHEN** no user workspace exists
- **THEN** `Rename Workspace…` is disabled, and it is enabled once one is
  created

#### Scenario: A renamed workspace survives a restart [wsr_restart]

- **WHEN** Alpha is renamed to Gamma and the application is restarted
- **THEN** Gamma is listed with Alpha's layout and Alpha is not

## MODIFIED Requirements

### Requirement: Workspace menu grouping

The `Window > Workspace` menu SHALL be grouped into three sections separated by
separators: the selectable workspaces (built-in presets and user workspaces)
first, then the workspace actions (`New Workspace…`, `Delete Workspace…`,
`Rename Workspace…`, `Reset [Workspace]`), then the additional items
(`Keyboard Shortcuts & Menus…`). A newly created user workspace SHALL appear in
the workspace section, not the actions section.

#### Scenario: The menu has three separated sections

- **WHEN** the `Window > Workspace` menu is shown
- **THEN** a separator follows the workspace list and another follows the
  workspace actions, before `Keyboard Shortcuts & Menus…`

#### Scenario: A new user workspace joins the workspace section

- **WHEN** a new user workspace is created
- **THEN** it is listed with the presets, above the first separator

#### Scenario: Rename sits in the actions section [wsr_menu_section]

- **WHEN** the `Window > Workspace` menu is shown
- **THEN** `Rename Workspace…` follows `Delete Workspace…` and precedes the
  second separator
