#include "native_window_macos.h"

#include <QtGui/QCursor>
#include <QtGui/QGuiApplication>
#include <QtGui/QImage>
#include <QtGui/QPixmap>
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

bool gForcedCursor = false;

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

void applyCursor(QWidget* widget)
{
    if (!available() || widget == nullptr) {
        return;
    }
    id window = nsWindow(widget);
    if (window == nullptr) {
        return;
    }
    if (send<BOOL>(window, "isKeyWindow")) {
        gForcedCursor = false;
        return;
    }
    const QCursor cursor = widget->cursor();
    const QPixmap pixmap = cursor.pixmap();
    if (pixmap.isNull()) {
        return;
    }
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32_Premultiplied);
    CGImageRef cgImage = image.toCGImage();
    if (cgImage == nullptr) {
        return;
    }
    const CGSize size = CGSizeMake(pixmap.width(), pixmap.height());
    Class nsImageClass = objc_getClass("NSImage");
    id nsImage = send<id>(reinterpret_cast<id>(nsImageClass), "alloc");
    nsImage = send<id>(nsImage, "initWithCGImage:size:", cgImage, size);
    CFRelease(cgImage);
    if (nsImage == nullptr) {
        return;
    }
    const QPoint hotspot = cursor.hotSpot();
    Class nsCursorClass = objc_getClass("NSCursor");
    id nsCursor = send<id>(reinterpret_cast<id>(nsCursorClass), "alloc");
    nsCursor = send<id>(nsCursor, "initWithImage:hotSpot:", nsImage,
                        CGPointMake(hotspot.x(), hotspot.y()));
    send<void>(nsImage, "release");
    if (nsCursor != nullptr) {
        send<void>(nsCursor, "set");
        send<void>(nsCursor, "release");
        gForcedCursor = true;
    }
}

void resetCursor()
{
    if (!available() || !gForcedCursor) {
        return;
    }
    gForcedCursor = false;
    Class nsCursorClass = objc_getClass("NSCursor");
    id arrow = send<id>(reinterpret_cast<id>(nsCursorClass), "arrowCursor");
    if (arrow != nullptr) {
        send<void>(arrow, "set");
    }
}

bool forcedCursorForTest()
{
    return gForcedCursor;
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

void applyCursor(QWidget*) {}

void resetCursor() {}

bool forcedCursorForTest()
{
    return false;
}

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
