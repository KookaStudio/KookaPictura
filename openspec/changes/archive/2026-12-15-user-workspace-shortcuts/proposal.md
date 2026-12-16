# Proposal

## Why

Built-in `Window > Workspace` commands accept keyboard shortcuts (#508), but a
user-created workspace is a bare menu action outside the command registry. The
Keyboard Shortcuts dialog cannot see it, so it cannot be given a shortcut, and
the Menus tab cannot hide or colour it (#1714). Giving it a binding also needs
the binding to follow the workspace when it is renamed and to disappear when
the workspace is deleted.

## What Changes

- Each user workspace becomes a registry command, `window.workspace.<record id>`,
  added at runtime when the workspace is created, and at startup before the
  stored bindings and menu customization are applied. It is removed when the
  workspace is deleted. The command is listed in both tabs of Keyboard
  Shortcuts & Menus.
- The command registry gains runtime insert, remove and relabel of commands, so
  a command added after the menu bar exists appears in place in its menu.
- New `Window > Workspace > Rename Workspace…` (not in CS6; added by owner
  decision): choose a user workspace, enter a new name. The record id, and so
  the command id and its bindings, are kept.
- Deleting a user workspace drops its binding from the live shortcuts and from
  the live menu customization, and removes its entry from every saved shortcut
  set and menu set on disk.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/workspaces`: user workspaces are registry commands; Rename Workspace;
  the actions section lists Rename.
- `ui/keyboard-shortcut-sets`: user workspace commands take shortcuts that
  survive relaunch and rename; delete scrubs them from every set.
- `ui/menu-customization`: user workspace commands are listed in the Menus tab;
  delete scrubs them from every menu set.

## Impact

`CommandRegistry` (runtime insert/remove/relabel and a commands-changed
signal), `PanelHost` workspace code, the menu set controller (keys
runtime-added actions), the frame's startup order, the Rust command catalogue
(one new row, `window.workspace.rename`), and the shortcut and menu set stores
(a scrub helper each). No new dependencies, no preference schema change.
Rename Workspace is a non-parity addition and is labelled so in `PARITY.md`.
