## ADDED Requirements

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
