# Design

## Context

`CommandRegistry` builds the menu bar from the Rust catalogue (`pictura-script/src/command_catalogue/entries.rs`).

Panel flyout menus are built by `PanelGroup` from the static `rowsForPanel(panelName)` table, plus per-panel dynamic hooks, inside one `aboutToShow` handler. The Keyboard Shortcuts and Menus dialog already has a disabled Menus tab. The New Workspace dialog has a disabled Menus checkbox. Shortcut sets (#508) give the pattern for storage, the Set menu, backup and reset.

## Goals / Non-Goals

**Goals:**

- The Menus tab for Application Menus and Panel Menus.
- Menu sets, Show All Menu Items, menu colours and workspace capture.
- Backup and reset coverage.

**Non-Goals:**

- Shipping CS6's preset menu sets ("New in CS6" blue highlights, Painting, Photography). Only Photoshop Defaults ships.
- Customizing dynamic panel items added by panel hooks: recent files, preset libraries, action names.
- Context menus. CS6 does not make them configurable.
- A Summarize button on the Menus tab.
- The enablement matrix: a follow-up change on its own pull request (#501).

## Decisions

- **Item keys.**
  - Application items use `app:<commandId>`.
  - Panel items use `panel:<panelObjectName>/<rowId>`, where `rowId` is the action data id from `rowsForPanel`.
  - Submenus and separators are not keyed. A submenu whose items are all hidden is hidden, and so is a separator left with nothing on one side.
- **Storage.**
  - Each set is one JSON file, `<configurationDirectory()>/menus/<percent-encoded name>.menus.json`, holding `format`, `schemaVersion`, `name` and `items`.
  - `items` is a sparse map from key to `{visible, colour}`. Photoshop Defaults is the empty name: everything visible, no colour, never written.
  - Files are capped at 1 MiB and written through `ProtectedOutput`. Name rules match shortcut sets: not empty, at most 64 characters, not "Photoshop Defaults".
- **Preferences.**
  - `menus/menuSet` (string, empty for Defaults) holds the active set.
  - `interface/showMenuColors` (bool, default true) is on the Interface page.
  - Neither needs a schema bump.
  - The live customization is the active set plus a `menus/overrides` map, so unsaved edits accepted with OK persist, as shortcut bindings do.
- **Colours.** The CS6 list: None, Red, Orange, Yellow, Green, Blue, Violet, Gray.
  - The app style sheet draws menu item backgrounds, so a style hook never sees them. An event filter lets the menu paint, then tints each coloured row over it.
  - The colour is drawn only while Show Menu Colors is on.
- **Visibility.**
  - A hidden item is taken out of its menu when the menu opens and remembers the item it stood before. It stays attached to the main window, so its shortcut and enabled state keep working. Making the action invisible is not an option, because Qt 6 disables an invisible action and its shortcut with it.
  - Opening the menu again first puts every removed item back in place, then applies the current customization, so dynamic menus and set changes need no bookkeeping.
  - A submenu whose items are all hidden has its menu action made invisible; submenus carry no shortcuts.
  - `aboutToShow` checks `QGuiApplication::queryKeyboardModifiers()`. With Ctrl held, every item in that menu and its submenus shows.
  - A menu that hides at least one item gets a trailing separator and a "Show All Menu Items" action. Triggering it reopens the menu at the same position with everything visible, for that opening only.
  - Edit > Menus… and Edit > Keyboard Shortcuts… cannot be hidden: their visibility cell is disabled, so a user cannot lock themselves out.
- **Dialog.** The Menus tab is a page in the existing dialog, in a new `menus_tab.{h,cpp}`, so `keyboard_shortcuts_dialog.cpp` stays under its size cap.
  - It has a "Menu For:" combo (Application Menus, Panel Menus), a Set combo with Save Set, Save Set As and Delete Set, and a tree with Visibility (eye check) and Colour (combo) columns.
  - Edit > Menus opens the dialog on this tab. Edit > Keyboard Shortcuts and Window > Workspace > Keyboard Shortcuts & Menus open it on the shortcuts tab.
  - OK applies both tabs. Cancel drops both working copies. Save Set, Save Set As and Delete Set write to disk at once.
- **Workspaces.**
  - The New Workspace Menus checkbox is enabled. The workspace store gains an optional `menuSet`.
  - Capturing an edited set saves it under the workspace name, with the same replace and suffix rules as shortcut capture, through a shared helper.
  - Choosing Window > Workspace > Essentials applies Photoshop Defaults menus, as CS6 Help states.
- **Backup and reset.** `settings_backup.cpp` gains a `presets.menuSets` file list next to `presets.shortcutSets`, and the format version stays 2. The startup profile reset removes the `menus` directory.
## Risks / Trade-offs

- The colour is a translucent tint over the painted row, not a true background, so the label is tinted too; the tint is kept light enough to stay legible.
- Reopening a menu for Show All Menu Items uses `QMenu::popup` at the previous geometry. Native menu bars on other platforms are out of scope.
- Hidden panel rows stay reachable through their command ids when those ids are also catalogue entries. Hiding is a menu-presentation choice only.
