# Design

## Where the key is lost

Qt matches a key against its shortcut map before delivering it. For a
window-context action or `QShortcut`, the map requires the owner's window to be
the active window; the one exception is a parented `Qt::Tool` window. A
top-level float is a `Qt::Window` on purpose (its own taskbar object), so every
main-window shortcut misses. The float already forwards key presses its
children leave unhandled to the main window's `keyPressEvent`, which covers
Space, Enter and nudging, but a shortcut is never a key press there.

## Route

The float takes part in Qt's own two-step protocol:

1. `ShortcutOverride` reaches the float only when no widget inside it accepted
   it (a text field, or a canvas that owns the key, keeps it as before). The
   float then looks for main-window shortcuts matching the key and, when any
   exists, accepts the override and remembers the key.
2. The key press that follows bubbles up to the float. If it is the claimed
   key, the float fires the shortcut instead of forwarding the press.

Matching follows the shortcut map: `QKeyMapper::possibleKeys` gives the
layout-aware candidates (so `Shift+[` matches on any layout), only
single-chord sequences count, and a candidate is:

- a `QAction` with `Qt::WindowShortcut`, enabled and visible, shown by a widget
  whose window is the main window, or by a menu whose menu action is (Qt's
  rule, so the menu bar's items count and a dialog's or a floating panel's
  actions do not);
- a `QShortcut` with `Qt::WindowShortcut`, enabled, whose parent widget is
  visible, enabled, and in the main window.

`Qt::ApplicationShortcut` entries are left out: Qt already fires them while a
float has focus, so claiming them would fire twice. `WidgetWithChildren`
entries (the toolbox flyout actions) are left out as Qt leaves them out. With
more than one candidate the key is claimed and nothing fires, as Qt treats an
ambiguous shortcut; an auto-repeat press fires only a shortcut that allows
auto-repeat.

The float does not change which document is active: window activation already
makes the float's document the active one, and every shortcut acts on the
active document.

## Tests

The suite sends `ShortcutOverride` and `KeyPress` to a float's canvas directly,
which is what Qt does when the float is the active window and no map entry
matches. It also uses `QTest` key clicks to prove each shortcut fires once
whichever window the offscreen platform reports active.
