## ADDED Requirements

### Requirement: User workspaces in the Menus tab

The Menus tab SHALL list every user workspace command under
`Window > Workspace`, and hiding or colouring it SHALL act on its menu item like
any other command, including for a workspace created after the menu bar was
built, and SHALL persist across a relaunch. Deleting a user workspace SHALL drop
its item from the live customization and from every saved menu set that holds
it, leaving the sets' other items unchanged.

#### Scenario: The Menus tab lists user workspaces [mc_user_ws_listed]

- **WHEN** user workspace Alpha is created and the Menus tab is opened
- **THEN** an Alpha row is listed under `Window > Workspace`

#### Scenario: Hiding a user workspace [mc_user_ws_hidden]

- **WHEN** Alpha's row is hidden, the dialog is accepted, and the application
  is relaunched
- **THEN** the `Window > Workspace` menu has no Alpha item, before and after
  the relaunch

#### Scenario: Deleting scrubs menu sets [mc_user_ws_delete]

- **WHEN** a saved menu set colours Alpha and hides `File > New`, and Alpha is
  deleted
- **THEN** the set file no longer holds Alpha's item and still hides
  `File > New`, and the live customization has no Alpha item
