# Design

## Context

A `DocumentFloatWindow` is a frameless `Qt::Window` top-level parented to the
frame, so the desktop gives it its own taskbar entry. `PanelFloat` is a
frameless `Qt::Tool` top-level, also parented to the frame.

Qt's xcb plugin (`QXcbWindow::updateWmTransientFor`) writes `WM_TRANSIENT_FOR`
only when `QWindow::type()` is `Dialog`, `Sheet`, `Tool`, `SplashScreen`,
`ToolTip`, `Drawer`, or `Popup`. A normal `Qt::Window` never gets the hint, even
when `QWindow::transientParent()` is set. With no hint, the window manager treats
the float as independent of the frame: raising a tool panel transient for the
frame raises the frame too, and the frame covers the float.

A probe against metacity confirms it: with no `WM_TRANSIENT_FOR` on the float,
raising the panel orders the frame above the float; after setting the hint to
the frame's window, raising the panel orders the frame, then the float, then the
panel.

## Goals / Non-Goals

**Goals:**

- On X11, keep a floating document window above the application frame while it
  remains a normal top-level with a taskbar entry.
- Keep the fix platform-adaptive and out of the way on macOS and Wayland.
- Cover the native request with a test that runs where the hint applies.

**Non-Goals:**

- Changing the window type, taskbar behavior, or decoration.
- Wayland stacking, which the compositor owns.
- Adding an X11 dependency to non-X11 builds.

## Decisions

### D1. Set WM_TRANSIENT_FOR after the native window is shown

`DocumentFloatWindow` already defers a native attachment to the next event-loop
turn after `QEvent::Show` for macOS. The same point calls a new
`native_window_x11::attachTransientFor(this, parentWidget())`. The function uses
`QGuiApplication::nativeInterface<QNativeInterface::QX11Application>()->display()`
to write the property on Qt's existing X11 connection, so no second connection
or event loop is involved. It is a no-op unless the platform plugin is xcb.

### D2. Link libX11 only when it is available

The root CMake finds X11 with `find_package(X11 QUIET)` under `UNIX AND NOT
APPLE`, defines `PICTURA_HAVE_X11` for `pictura_shell`, and links `X11::X11` with
the same shared/static visibility rule as lcms2. Without the development files
the source compiles its no-op path. libX11 is already loaded at runtime by the
xcb QPA plugin, so the shipped binary gains no new runtime dependency.

### D3. The native probe runs under xcb and skips offscreen

`native_window_x11::transientForForTest` reads the property through the same
X11 display. `tst_document_float::floatOnX11IsTransientForTheFrame` floats a
document, waits for exposure, and compares the property with the frame's
window. CTest runs offscreen and skips it; the X11 run is also a manual check
for the visible stacking.

## Risks / Trade-offs

- The hint is set after show, so a window manager can briefly order the float
  before the property lands. The deferred call runs on the next event-loop turn,
  and the window manager re-evaluates the transient relationship when the
  property lands, so it self-corrects even if a panel raise briefly put the
  frame above the float.
- A window manager that ignores `WM_TRANSIENT_FOR` on normal windows still shows
  the float below the frame. That is a compositor policy, not a client bug.
- The float keeps its normal window type and no skip-taskbar state, but a
  desktop that groups transient windows may show it under the frame in its
  taskbar. The window is still a normal top-level with its own window controls.
- Wayland is unchanged; there the compositor decides placement and stacking.

## Migration Plan

Add the native source and CMake wiring, call it on show, add the probe and the
xcb test, then build and run `tst_document_float` offscreen and under Xvfb with
the xcb plugin. To roll back, drop the source, the call, and the test.
