# Design

## D1. Command identity

A user workspace's command id is `window.workspace.` + its record id
(`user-N`, already stable and unique among live records). The id never changes
on rename, so every binding, shortcut-set entry and menu-set entry keyed by it
follows the workspace. Built-in presets keep their catalogue ids.

The label is the workspace name, shown verbatim: it is never looked up in the
catalogue translations, and `&` is escaped in the menu action so it is not read
as a mnemonic.

## D2. Runtime registry commands

`CommandRegistry` gains:

- `insertAfter(const CommandSpec&, const QString& afterId)` — adds the entry
  right after `afterId`. When the menu bar is built, it also creates the
  `QAction` in the same menu right after `afterId`'s action, with the entry's
  bindings, and connects dispatch.
- `remove(const QString& id)` — deletes the entry, its action, and every
  handler and provider keyed by the id.
- `setLabel(const QString& id, const QString& label)` — sets the verbatim
  label (spec, display label, live action).
- `commandsChanged()` signal, emitted by insert and remove.

A user workspace entry goes after the last user workspace entry, or after
`window.workspace.typography` when there is none, which keeps it before the
separator that ends the workspace section and in store order. The ad-hoc `QAction`s and
`workspaceMenuActions_` in `refreshWorkspaceMenu` are removed; it keeps only
the preset visibility work.

## D3. Startup order

The frame applies stored shortcut overrides (`applyShortcutOverrides`) and the
menu customization before the menu bar and before `PanelHost::initWorkspaces`.
`CommandRegistry::setShortcuts` ignores unknown ids, so the user workspace
commands are registered first: the frame reads the workspace store
(`loadWorkspaceStore`) and calls `PanelHost::registerWorkspaceCommands(store)`
before `applyShortcutOverrides`. `initWorkspaces` later syncs the registry to
the loaded store (adds missing, removes absent, relabels), which is idempotent.
Handlers dispatch through `PanelHost` by record id, looked up at trigger time,
so the early registration does not need the panels to exist yet.

## D4. Menus tab and menu keys

`MenuSetController::attachMenuBar` keys every registry action with its menu
key once. It now also connects to `commandsChanged()` and keys any action that
lacks the property, so a workspace created at runtime can be hidden or
coloured. The Menus tab and the Keyboard Shortcuts tab need no change: both list
`CommandRegistry::describe()`.

## D5. Rename Workspace

`window.workspace.rename` is a catalogue row placed after Delete Workspace… in
the actions section. It is enabled only while a user workspace exists. Its
handler offers a chooser of user workspaces (built-ins are not renamable),
then a name field prefilled with the current name. The new name passes
`workspaceNameError` (empty, built-in name, another workspace's name, length
cap); a name equal to the workspace's own is a no-op. On success the record
name, the active workspace name when it was active, the store, the command
label, the switcher and the Reset label update. A captured shortcut or menu set
keeps its own name.

Test hook: `renameWorkspaceForTest(old, new)` bypasses the dialogs, like the
existing create and delete hooks.

## D6. Delete scrub

Deleting a user workspace:

1. Removes the registry command (its live binding goes with it; the next
   session save writes the overrides without it).
2. Drops `appMenuKey(id)` from the live menu customization.
3. Rewrites every saved shortcut set (`shortcutSetNames()`) whose `commands`
   contains the id, and every saved menu set (`menuSetNames()`) whose items
   contain the key. Sets without the entry are not rewritten. A set that fails
   to rewrite is reported in the status bar and the delete still completes.

Record ids are reused (lowest free `user-N`); the scrub is what keeps a later
workspace with the same id from inheriting a binding. Deleting a built-in
preset is unchanged (its catalogue command stays and is only hidden).

## D7. Not in scope

Workspace commands are not recordable Action steps. Panel menus are unchanged.
