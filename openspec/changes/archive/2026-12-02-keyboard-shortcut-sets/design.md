# Design

## Context

Bindings persist only as the `keyboard/shortcuts` and `keyboard/toolShortcuts` preferences, applied at startup by `applyShortcutOverrides`. The dialog edits a working copy and writes the registry and tool catalogue on OK.

## Goals / Non-Goals

**Goals:** Named sets, Summarize, legacy channel keys, workspace capture, backup and reset coverage.

**Non-Goals:** Panel Menus scope and the Menus tab (#501); user-workspace switching keys (follow-up issue).

## Decisions

- **Storage.** One JSON file per set, `<configurationDirectory()>/shortcuts/<percent-encoded name>.shortcuts.json`, holding a sparse override of the catalogue defaults (`format`, `schemaVersion`, `name`, `commands`, `tools`). Photoshop Defaults is the empty name and is never written. Files are capped at 1 MiB and written through `ProtectedOutput`. Not CS6 `.kys`.
- **Active set.** Two preferences, `keyboard/shortcutSet` (string, empty for Defaults) and `keyboard/legacyChannelShortcuts` (bool), added without a schema bump. The live bindings stay in `keyboard/shortcuts` and `toolShortcuts`, so a set that disappears leaves the user's bindings intact.
- **Modified.** Live bindings differing from the defaults overlaid with the active set show `<name> (modified)`. Switching away asks Save / Don't Save / Cancel.
- **Dialog writes.** Save Set and Delete Set write to disk immediately even if the dialog is later cancelled. Cancel restores only the active set name and bindings.
- **Capture semantics.** Capturing with unsaved changes saves the live bindings as a set named after the workspace and makes it active. A same-named set other than the active one is replaced only after a Yes/No confirmation; No saves "<name> shortcuts", "<name> shortcuts 2" and so on, truncating the base so the name stays within 64 characters. A failed save shows a status message and records nothing. An unchanged set is referenced by name; the empty name is Photoshop Defaults.
- **Legacy mapping.** The CS3 mapping: composite Ctrl+~, channels Ctrl+1, 2, 3, alphas following. View > 100% moves from Ctrl+1 to Ctrl+Alt+0, which is removed from Window > Reset Interface (`window.uiReset`), as a visible, undoable dialog edit. Turning it off moves the key back to Ctrl+1. The move belongs to the flag, not to sets: saving and capturing undo it before diffing against the defaults, and loading or applying a set, and startup, re-derive it from the flag, so a set is portable between legacy and standard mode. uiReset regains its key only through Use Default.
- **Backup.** `settings_backup.cpp` gains a `presets.shortcutSets` file list reusing the preset file helpers (safe names, payload checks, whole-directory replace). Older backups lack the key and import unchanged, so the format version stays 2. The two preferences travel in the preferences TOML.
- **Reset.** The startup profile reset also removes the `shortcuts` directory.

## Risks / Trade-offs

- ponytail: user-workspace switching keys are a follow-up; only built-in workspace commands take shortcuts.
- ponytail: Panel Menus and the Menus tab stay disabled (#501).
- ponytail: CS3 single-channel mapping is approximated for Grayscale, Indexed, Bitmap and Duotone: every digit drops by one, so the lone composite is Ctrl+1 and alphas start at Ctrl+2.
- Switching to a workspace with a captured set applies it silently and discards unsaved live edits to the shortcuts; that follows from the workspace owning the set, and the dialog is the place to save first.
- The modal-dialog Ctrl+1 mapping for 100% in the Edit menu code is unchanged, and user-bound commands shadow channel keys.
- Action F-key shadowing may need a re-shadow after applying a set; the Actions panel is re-checked.
