#pragma once

#include <QtCore/QPoint>
#include <QtCore/QString>
#include <QtGui/QCursor>

QT_BEGIN_NAMESPACE
class QJsonObject;
QT_END_NAMESPACE

namespace pictura::cursor_detail {

QCursor renderMappedCursor(const QJsonObject& map, const QString& id, const QPoint& hotspot,
                           double degrees, qreal dpr,
                           const QString& glyphDirectory = {});

// The factor from a logical hotspot to the one QCursor is given: pixmap pixels
// on xcb and Windows, points on macOS.
qreal hotspotScale(qreal dpr);

// The pixel ratio a cursor is rendered at for a screen of `deviceRatio`. On
// macOS it is always 1: AppKit draws a cursor image's only 2x representation at
// one pixel per point, clipped to the image's point size, so a 2x cursor showed
// twice too large and cut off at its top-left quarter (#1784).
qreal cursorPixelRatio(qreal deviceRatio);

// Where a rendered cursor's hotspot falls in its pixmap's pixels.
QPoint hotspotPixel(const QCursor& cursor);

// Whether `shape` is shown as the platform's own cursor instead of the cursor
// library's artwork: on macOS (the cocoa plugin) the system shapes Cocoa draws
// natively, so they keep the size and look Mac users expect.
bool usesPlatformCursor(Qt::CursorShape shape, const QString& platformName);

} // namespace pictura::cursor_detail
