# ui/menu-customization Specification

## Purpose
Let users hide and colour application and panel menu items, keep named menu sets, reveal hidden items, and capture a menu set in a workspace.

## Requirements

### Requirement: Edit > Menus opens the Menus tab

Edit > Menus… SHALL be implemented with the default shortcut Alt+Shift+Ctrl+M and SHALL open the Keyboard Shortcuts and Menus dialog with the Menus tab enabled and selected. Edit > Keyboard Shortcuts… SHALL open the same dialog on the Keyboard Shortcuts tab.

#### Scenario: Edit > Menus opens the tab [mc_open]
- **WHEN** Edit > Menus… is triggered
- **THEN** the dialog opens with the Menus tab enabled and current

#### Scenario: Default shortcut [mc_shortcut]
- **WHEN** the catalogue defaults are loaded
- **THEN** Edit > Menus… holds Alt+Shift+Ctrl+M

### Requirement: The Menus tab lists application and panel menu items

The Menus tab SHALL offer a Menu For choice of Application Menus and Panel Menus. Application Menus SHALL list every catalogue command with a menu path, grouped by its menus. Panel Menus SHALL list every static flyout row of every panel, grouped by panel. Each item SHALL have a Visibility toggle and a Colour choice of None, Red, Orange, Yellow, Green, Blue, Violet or Gray. The Visibility toggle of Edit > Menus… and Edit > Keyboard Shortcuts… SHALL be disabled.

#### Scenario: Application items grouped by menu [mc_app_list]
- **WHEN** Application Menus is chosen
- **THEN** Edit > Copy appears under Edit with Visibility on and Colour None

#### Scenario: Panel items grouped by panel [mc_panel_list]
- **WHEN** Panel Menus is chosen
- **THEN** the Layers panel group lists its flyout rows, among them New Layer…

#### Scenario: Menus and Keyboard Shortcuts stay visible [mc_locked]
- **WHEN** the Edit group is shown
- **THEN** the Visibility toggles of Menus… and Keyboard Shortcuts… are disabled

### Requirement: Hidden items leave their menus

A hidden item SHALL NOT appear in its menu after OK. A submenu whose items are all hidden SHALL be hidden. A separator left with no visible item before or after it in its menu SHALL be hidden. A hidden command SHALL keep its shortcut.

#### Scenario: Hidden application item [mc_hide_app]
- **WHEN** File > New… is hidden and the dialog accepted
- **THEN** the File menu has no New… item and Ctrl+N still runs New

#### Scenario: Hidden panel item [mc_hide_panel]
- **WHEN** the Layers panel's New Layer… row is hidden and accepted
- **THEN** the Layers flyout menu has no New Layer… item

#### Scenario: Empty submenu hides [mc_empty_submenu]
- **WHEN** every item of Image > Mode is hidden
- **THEN** the Image menu has no Mode submenu

### Requirement: Show All Menu Items reveals hidden items

A menu holding hidden items SHALL end with a Show All Menu Items action. Choosing it SHALL reopen that menu with every item visible. Opening a menu while Ctrl is held SHALL show every item. In both cases the items SHALL be hidden again once the menu closes.

#### Scenario: Show All Menu Items appears [mc_show_all_item]
- **WHEN** a menu holds a hidden item
- **THEN** its last action is Show All Menu Items, and a menu with no hidden item has none

#### Scenario: Show All reveals for one opening [mc_show_all]
- **WHEN** Show All Menu Items is chosen and the menu is closed and reopened
- **THEN** the hidden item shows in the revealed menu and not in the reopened one

#### Scenario: Ctrl-opening reveals [mc_ctrl_open]
- **WHEN** a menu with a hidden item opens while Ctrl is held
- **THEN** the hidden item shows and Show All Menu Items is absent

### Requirement: Item colours follow Show Menu Colors

A coloured item SHALL show its colour behind its label in its menu while the Show Menu Colors preference in Interface preferences is on, and SHALL show no colour while it is off. The preference SHALL default to on and persist.

#### Scenario: Colour drawn [mc_colour]
- **WHEN** Edit > Copy is coloured Red and accepted
- **THEN** its menu action carries Red and the rendered row is reddish

#### Scenario: Show Menu Colors off [mc_colour_off]
- **WHEN** Show Menu Colors is turned off in Interface preferences
- **THEN** the Copy row is drawn without colour, and the preference is off after a relaunch

### Requirement: Named menu sets

The Menus tab SHALL offer a Set menu listing Photoshop Defaults first and every saved menu set. Choosing a set SHALL load it, asking to save first when the working customization differs from the active set, and Cancel SHALL keep the previous set. The Set menu SHALL show "(modified)" while the working customization differs from the active set. Save Set, Save Set As and Delete Set SHALL follow the naming, confirmation and immediate-write rules of shortcut sets. Saved files SHALL hold only the items that differ from Photoshop Defaults.

#### Scenario: Set menu lists sets [mc_set_menu]
- **WHEN** two menu sets are saved and the tab opens
- **THEN** Photoshop Defaults is first, followed by both sets

#### Scenario: Switching loads a set [mc_switch]
- **WHEN** a set hiding Edit > Copy is chosen
- **THEN** Copy shows Visibility off and other items show their defaults

#### Scenario: Switching a modified set asks [mc_switch_prompt]
- **WHEN** the working customization of a saved set is edited and another set is chosen
- **THEN** the dialog asks to save, and Cancel keeps the previous set and the edits

#### Scenario: Modified marker [mc_modified]
- **WHEN** an item's colour is changed
- **THEN** the Set menu shows the set's name followed by "(modified)"

#### Scenario: Save, Save As and Delete [mc_save]
- **WHEN** a set is saved, saved as another name, and that one deleted
- **THEN** the files hold sparse items, the deleted file is gone, and Photoshop Defaults is active

#### Scenario: Invalid names refused [mc_name_refused]
- **WHEN** Save Set As is given an empty name, a name over 64 characters, or Photoshop Defaults
- **THEN** a warning is shown and no set is written

### Requirement: Menu customization persists, backs up and resets

The active menu set and accepted unsaved edits SHALL persist across launches. A stored set with no file SHALL leave Photoshop Defaults active. Exporting settings SHALL include every menu set file and importing SHALL restore them, and a backup without menu sets SHALL still import. The startup profile reset SHALL remove the menu sets.

#### Scenario: Survives relaunch [mc_persisted]
- **WHEN** a set is made active, an item is hidden, OK is pressed, and the application restarts
- **THEN** the same set is active and the item is hidden

#### Scenario: Missing set falls back [mc_missing_set]
- **WHEN** the stored menu set has no file
- **THEN** Photoshop Defaults is active and every item is visible

#### Scenario: Backup round trip [mc_backup]
- **WHEN** settings are exported with a menu set, the set is deleted, and the backup is imported
- **THEN** the set exists again, and a backup without menu sets imports

#### Scenario: Reset clears menu sets [mc_reset]
- **WHEN** the startup profile reset is confirmed
- **THEN** the menu set files are removed

### Requirement: Workspaces capture a menu set

The New Workspace dialog's Menus checkbox SHALL be enabled. A workspace that captured menus SHALL apply its menu set when switched to. Capturing an edited customization SHALL save it as a set named after the workspace, with the replace and suffix rules of shortcut capture. A missing captured set SHALL leave Photoshop Defaults active and report it once. Choosing Window > Workspace > Essentials SHALL apply Photoshop Defaults menus.

#### Scenario: Capture records the set [mc_ws_capture]
- **WHEN** a workspace is created capturing menus while a saved, unchanged menu set is active
- **THEN** the workspace records that set's name

#### Scenario: Capture saves edits [mc_ws_capture_modified]
- **WHEN** a workspace captures menus while the customization differs from the active set
- **THEN** a set named after the workspace is saved, made active, and recorded

#### Scenario: Switching applies the set [mc_ws_switch]
- **WHEN** another workspace is chosen and then the capturing workspace
- **THEN** its menu set is applied

#### Scenario: Missing captured set [mc_ws_missing]
- **WHEN** the captured menu set's file is gone and the workspace is switched to
- **THEN** Photoshop Defaults menus apply and a status message names the set

#### Scenario: Essentials restores defaults [mc_essentials]
- **WHEN** an item is hidden and Window > Workspace > Essentials is chosen
- **THEN** every menu item is visible and Photoshop Defaults is the active menu set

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
