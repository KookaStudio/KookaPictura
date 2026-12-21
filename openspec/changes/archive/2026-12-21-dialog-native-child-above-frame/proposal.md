## Why

On macOS a click on the canvas activates the main frame, and AppKit can reorder
the frame above a non-modal dialog even after Qt raises it during the click.
The Color Picker still falls behind the main window while sampling.

## What Changes

- Attach a dialog shown through the shell dialog runner as a normal-level native
  child window of its parent on macOS, so activating the parent cannot put it
  behind the parent.
- Re-assert the dialog raise and activation after a canvas click has finished
  dispatching.

## Capabilities

### Modified Capabilities

- `ui/application-shell`
