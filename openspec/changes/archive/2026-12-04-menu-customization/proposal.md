# Proposal

## Why

Edit > Menus is an inert leaf, the Menus tab of the Keyboard Shortcuts and Menus dialog is disabled, and there are no menu sets (#501, UI-002 core, parity gap UI-5). The per-command enablement matrix ships in a follow-up change.

## What Changes

- Edit > Menus… (Alt+Shift+Ctrl+M) opens the Keyboard Shortcuts and Menus dialog on an enabled Menus tab. The tab lists Application Menus and Panel Menus, and each item can be hidden or given a colour.
- Named menu sets are stored as JSON in the configuration folder. The tab gets a Set menu with Save Set, Save Set As and Delete Set, and a "(modified)" marker.
- Hidden items are left out of their menus. A menu that holds hidden items ends with Show All Menu Items, and opening a menu with Ctrl held shows every item for that opening.
- Item colours paint the menu row. Show Menu Colors in Interface preferences gates them.
- New Workspace can capture the active menu set, and switching to that workspace applies it. Window > Workspace > Essentials restores Photoshop Defaults menus.
- The startup profile reset and the settings backup carry the menu sets.

## Capabilities

### New Capabilities

- `ui/menu-customization`: Menus tab, menu sets, Show All Menu Items, menu colours, workspace capture, backup and reset.

### Modified Capabilities

- `ui/keyboard-shortcut-sets`: The New Workspace dialog's Menus checkbox becomes enabled. The workspace requirement moves its menu half to `ui/menu-customization`.

## Impact

Affected areas:

- the Keyboard Shortcuts and Menus dialog
- `CommandRegistry` menu build
- panel flyout menus (`panel_group_menu.cpp`)
- the Interface preferences page
- three new preferences, with no schema bump
- the workspace store and the New Workspace dialog
- profile reset and settings backup

No new dependencies.
