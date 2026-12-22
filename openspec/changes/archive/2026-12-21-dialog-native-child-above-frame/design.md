## Context

`runDialog` shows a non-modal dialog and blocks the parent frame through an
event filter. Raising the dialog inside the canvas-click event filter is not
enough on Cocoa: the native window activation that follows the click can order
the frame above the dialog again.

## Decisions

- After showing a dialog under `runDialog`, call
  `native_window::attachAsNormalChild(&dialog, blocked)` when the Cocoa native
  window layer is available. This is the same normal-level child-window
  relationship already used for floating document windows, keeping the dialog
  above the parent when the parent activates.
- When allowed canvas input reaches the blocked frame, raise and activate the
  dialog immediately and once more on the next event-loop turn, guarded by a
  `QPointer`, so the activation survives the rest of the native mouse event.
- Extend `tst_eyedropper::pickerStaysActiveWhileSamplingCanvas` to require the
  picker's native parent to be the frame and its level to be normal when the
  Cocoa layer is available.
