#pragma once

class QWidget;

namespace pictura::native_window {

// Under the Cocoa platform plugin: put the shown top-level `child` at the
// normal window level, keep it shown when the application deactivates, and
// make it a child window of `parent`'s native window, so it stays just above
// `parent` while dialogs open above both. Qt gives a `Qt::Tool` window the
// floating level, above every normal window, and hides it on deactivation
// (#1778). Does nothing on any other platform or plugin.
void attachAsNormalChild(QWidget* child, QWidget* parent);

// Set `widget`'s cursor as AppKit's current cursor while its window is not
// key: Cocoa only applies hover cursor rects in the key window, so a canvas
// under a key dialog would otherwise lose its cursor. No-op elsewhere or when
// the widget's window is key.
void applyCursor(QWidget* widget);

// Restore the arrow cursor if `applyCursor` forced a non-key cursor.
void resetCursor();

// Probes for tests; meaningful only under the Cocoa plugin.
bool available();
bool forcedCursorForTest();
long level(QWidget* window);
bool hidesOnDeactivate(QWidget* window);
bool parentIs(QWidget* child, QWidget* parent);
bool canBecomeKey(QWidget* window);
bool userResizable(QWidget* window);

} // namespace pictura::native_window
