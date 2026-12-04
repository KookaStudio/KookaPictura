## MODIFIED Requirements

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
