## Context

`ToolController::refreshCursor` sets the eyedropper cursor on the canvas while a
canvas sampler is armed, and `runDialog` keeps the picker above the frame as a
native child window. That makes the picker the key window on macOS, where Cocoa
applies cursor rects only in the key window. A forced AppKit cursor is needed
for the non-key canvas.

## Decisions

- Add `native_window::applyCursor(QWidget*)` on macOS: when the widget's native
  window is not key, convert the widget's `QCursor` pixmap to an `NSCursor` and
  call `set`; no-op when the window is key or off macOS.
- Call it from the canvas-sampler branch of `ToolController::refreshCursor` and
  call `native_window::resetCursor()` from `ImageView::leaveEvent`, releasing
  the arrow cursor only when an override was actually forced.
- Add `tst_eyedropper::pickerHoverCursorStaysVisible` to hover the canvas while
  the picker is open and check the cursor and forced-override state, then send a
  leave event and check the override is released.
