#include "native_window_macos.h"

#include <QtGui/QGuiApplication>
#include <QtWidgets/QWidget>

#ifdef Q_OS_MACOS
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>
#endif

namespace pictura::native_window {

#ifdef Q_OS_MACOS

namespace {

// AppKit through the Objective-C runtime, so the shell stays plain C++.
template <typename R, typename... Args>
R send(id receiver, const char* selector, Args... args)
{
    using Fn = R (*)(id, SEL, Args...);
    return reinterpret_cast<Fn>(objc_msgSend)(receiver, sel_registerName(selector), args...);
}

constexpr long kNormalWindowLevel = 0; // NSNormalWindowLevel
constexpr long kWindowAbove = 1;       // NSWindowAbove

// The NSWindow behind `widget`'s top-level, or null before it is created.
id nsWindow(QWidget* widget)
{
    if (!available() || widget == nullptr) {
        return nullptr;
    }
    QWidget* top = widget->window();
    if (top->windowHandle() == nullptr) {
        return nullptr;
    }
    // Under Cocoa a top-level's winId is its content NSView.
    auto view = reinterpret_cast<id>(top->winId());
    return view != nullptr ? send<id>(view, "window") : nullptr;
}

} // namespace

bool available()
{
    return QGuiApplication::platformName() == QLatin1String("cocoa");
}

void attachAsNormalChild(QWidget* child, QWidget* parent)
{
    id window = nsWindow(child);
    id parentWindow = nsWindow(parent);
    if (window == nullptr || parentWindow == nullptr || window == parentWindow) {
        return;
    }
    send<void>(window, "setLevel:", kNormalWindowLevel);
    send<void>(window, "setHidesOnDeactivate:", static_cast<BOOL>(NO));
    if (send<id>(window, "parentWindow") != parentWindow) {
        send<void>(parentWindow, "addChildWindow:ordered:", window, kWindowAbove);
    }
}

long level(QWidget* window)
{
    id native = nsWindow(window);
    return native != nullptr ? send<long>(native, "level") : -1;
}

bool hidesOnDeactivate(QWidget* window)
{
    id native = nsWindow(window);
    return native != nullptr && send<BOOL>(native, "hidesOnDeactivate");
}

bool parentIs(QWidget* child, QWidget* parent)
{
    id window = nsWindow(child);
    return window != nullptr && send<id>(window, "parentWindow") == nsWindow(parent);
}

bool canBecomeKey(QWidget* window)
{
    id native = nsWindow(window);
    return native != nullptr && send<BOOL>(native, "canBecomeKeyWindow");
}

bool userResizable(QWidget* window)
{
    // AppKit offers an edge resize only within the content size range; Qt
    // keeps the resizable style bit and pins a fixed size through that range.
    constexpr unsigned long kResizable = 1UL << 3; // NSWindowStyleMaskResizable
    id native = nsWindow(window);
    if (native == nullptr || (send<unsigned long>(native, "styleMask") & kResizable) == 0) {
        return false;
    }
    const CGSize low = send<CGSize>(native, "contentMinSize");
    const CGSize high = send<CGSize>(native, "contentMaxSize");
    return low.width != high.width || low.height != high.height;
}

#else

bool available()
{
    return false;
}

void attachAsNormalChild(QWidget*, QWidget*) {}

long level(QWidget*)
{
    return -1;
}

bool hidesOnDeactivate(QWidget*)
{
    return false;
}

bool parentIs(QWidget*, QWidget*)
{
    return false;
}

bool canBecomeKey(QWidget*)
{
    return false;
}

bool userResizable(QWidget*)
{
    return false;
}

#endif

} // namespace pictura::native_window
