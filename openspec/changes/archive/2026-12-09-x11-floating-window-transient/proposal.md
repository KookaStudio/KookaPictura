# Proposal: x11-floating-window-transient

## Why

Keeping floating panel overlays above a document float made a floating image
disappear behind the main window on X11. A document float is a normal
`Qt::Window` top-level; Qt's xcb plugin only writes `WM_TRANSIENT_FOR` for
tool, dialog, and popup windows, so the window manager treats the float as an
independent normal window. Raising a `Qt::Tool` panel (which is transient for
the frame) also raises the frame, and the frame then covers the float.

The document-windows spec already requires a float to stay above the application
frame. This change makes the X11 window manager enforce that.

## What Changes

- On the X11 (xcb) platform, after a floating document window's native window is
  shown, set its `WM_TRANSIENT_FOR` to the application frame.
- Keep the float's normal window type and taskbar entry.
- Other platforms are unchanged; Wayland stacking stays compositor-owned.
- Add a native probe and a Qt Test that runs under xcb and skips offscreen.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/document-windows`: adds "A floating document window is transient for
  the frame on X11".

## Impact

- `crates/pictura-app/cpp/native_window_x11.{h,cpp}` (new): the transient hint
  and its test probe.
- `crates/pictura-app/cpp/document_float_window.cpp`: apply the hint on show.
- `CMakeLists.txt`, `cmake/sources/documents.cmake`: compile the new source and
  link libX11 when it is available.
- `crates/pictura-app/cpp/tests/tst_document_float.cpp`: the X11 regression
  test.
- No new runtime dependency: libX11 is already loaded by Qt's xcb QPA plugin.
