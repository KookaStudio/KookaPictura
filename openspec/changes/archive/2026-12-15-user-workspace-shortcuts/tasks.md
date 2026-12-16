# Tasks

## 1. Tests

- [x] 1.1 Write `tst_workspace_shortcuts` (new suite) per the test plan, and extend `tst_workspaces::menuSectionsAreExact` for the Rename item.

## 2. Catalogue

- [x] 2.1 Add `window.workspace.rename` (`Window/Workspace/Rename Workspace…`) after Delete in the Rust catalogue, const names, enablement rows, the command id list and the golden TSVs; regenerate `command_ids.h`.

## 3. Registry

- [x] 3.1 `CommandRegistry::insertAfter`, `remove`, `setLabel` (verbatim, `&` escaped in menus) and `commandsChanged()`; runtime insert places the live action after its neighbour.

## 4. Workspaces

- [x] 4.1 `PanelHost::registerWorkspaceCommands(store)` and the sync in `initWorkspaces`, create and delete; drop the ad-hoc menu actions from `refreshWorkspaceMenu`.
- [x] 4.2 Frame: load the store and register the commands before `applyShortcutOverrides` and the menu customization.
- [x] 4.3 Rename Workspace handler, `PanelHost::renameWorkspace`, enablement, and the `renameWorkspaceForTest` hook.
- [x] 4.4 Delete scrub: live menu customization, saved shortcut sets and saved menu sets (helpers in `shortcut_sets` and `menu_sets`).
- [x] 4.5 `MenuSetController` keys actions added after `attachMenuBar`.

## 5. Wrap-up

- [x] 5.1 Translations for the new strings; `PARITY.md` and `ROADMAP.md` rows (Rename marked non-parity).
- [x] 5.2 Build once, run the suites and `verify-fast`; archive the change.
