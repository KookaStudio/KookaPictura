# Proposal

## Why

The documented foreground and background quick-fill shortcuts are missing, forcing users to open the Fill dialog for a common operation.

## What Changes

- Fill the active target with the current foreground or background colour through Alt+Backspace or Ctrl+Backspace; Shift preserves transparency.
- Respect the active selection, target and existing input precedence, and record a single undoable fill.

## Capabilities

### New Capabilities

- `ui/quick-fill`: Keyboard access to foreground and background fill.

### Modified Capabilities

None.

## Impact

The Qt shortcut routing and existing fill bridge are affected. No new dependencies are needed.
