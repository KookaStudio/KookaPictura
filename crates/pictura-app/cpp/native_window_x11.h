#pragma once

#include <QtCore/QtGlobal>
#include <QtGui/qwindowdefs.h>

class QWidget;

namespace pictura::native_window_x11 {

// True under the X11 (xcb) platform plugin on a build with X11 support.
bool available();

// Set WM_TRANSIENT_FOR on `child`'s native window to `parent`'s, so the window
// manager keeps the document float above the frame. Qt only writes that hint
// for tool and dialog windows; a document float is a normal top-level window so
// it keeps its taskbar entry. Does nothing on other platforms.
void attachTransientFor(QWidget* child, QWidget* parent);

// The XID in `window`'s WM_TRANSIENT_FOR property, or 0. A test probe; 0 when
// the platform or property is unavailable.
WId transientForForTest(QWidget* window);

} // namespace pictura::native_window_x11
