# Proposal

## Why

Edit > Keyboard Shortcuts edits one implicit user set. CS6 lets users keep named sets, switch between them, summarize a set as a document, use the CS3 channel shortcuts, and capture a set in a workspace. The dialog shows these controls disabled (#508).

## What Changes

- Named shortcut sets stored as JSON files in the configuration folder, with a Set menu, Save Set, Save Set As, and Delete Set in the Keyboard Shortcuts dialog.
- A modified marker, and a prompt to save when switching away from edited bindings.
- Summarize writes the resolved set as an HTML document.
- Use Legacy Channel Shortcuts relabels the Channels panel and moves View > 100% from Ctrl+1 to Ctrl+Alt+0.
- New Workspace can capture the active shortcut set, and switching to that workspace applies it.
- Built-in workspace commands are proven to accept shortcuts.
- The startup profile reset and the settings backup carry the shortcut sets.

## Capabilities

### New Capabilities

- `ui/keyboard-shortcut-sets`: Named sets, Summarize, legacy channel shortcuts, and workspace capture.

### Modified Capabilities

None.

## Impact

The shortcut dialog, frame shortcut application, Channels panel row labels, workspace store and New Workspace command, preferences schema (two keys, no version bump), profile reset, and settings backup are affected. No new dependencies. Panel Menus scope and the Menus tab (#501) remain.
