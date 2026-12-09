#include "native_window_x11.h"

#include <QtGui/QGuiApplication>
#include <QtWidgets/QWidget>

#if defined(PICTURA_HAVE_X11) && QT_CONFIG(xcb)
#include <QtGui/qguiapplication_platform.h>
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#endif

namespace pictura::native_window_x11 {

#if defined(PICTURA_HAVE_X11) && QT_CONFIG(xcb)

namespace {

Display* x11Display()
{
    if (QGuiApplication::platformName() != QLatin1String("xcb")) {
        return nullptr;
    }
    auto* application = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    return application ? application->display() : nullptr;
}

} // namespace

bool available()
{
    return x11Display() != nullptr;
}

void attachTransientFor(QWidget* child, QWidget* parent)
{
    if (!child || !parent || !child->windowHandle() || !parent->windowHandle()) {
        return;
    }
    Display* display = x11Display();
    if (!display) {
        return;
    }
    XSetTransientForHint(display, static_cast<Window>(child->winId()),
                         static_cast<Window>(parent->winId()));
    XFlush(display);
}

WId transientForForTest(QWidget* window)
{
    if (!window || !window->windowHandle()) {
        return 0;
    }
    Display* display = x11Display();
    if (!display) {
        return 0;
    }
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long after = 0;
    unsigned char* data = nullptr;
    const Atom property = XInternAtom(display, "WM_TRANSIENT_FOR", False);
    if (XGetWindowProperty(display, static_cast<Window>(window->winId()), property, 0, 1, False,
                           XA_WINDOW, &type, &format, &count, &after, &data)
            != Success
        || !data) {
        return 0;
    }
    const WId result = count ? static_cast<WId>(*reinterpret_cast<Window*>(data)) : 0;
    XFree(data);
    return result;
}

#else

bool available()
{
    return false;
}

void attachTransientFor(QWidget*, QWidget*) {}

WId transientForForTest(QWidget*)
{
    return 0;
}

#endif

} // namespace pictura::native_window_x11
