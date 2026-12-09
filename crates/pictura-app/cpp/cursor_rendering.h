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

// Where a rendered cursor's hotspot falls in its pixmap's pixels.
QPoint hotspotPixel(const QCursor& cursor);

// Whether `shape` is shown as the platform's own cursor instead of the cursor
// library's artwork: on macOS (the cocoa plugin) the system shapes Cocoa draws
// natively, so they keep the size and look Mac users expect.
bool usesPlatformCursor(Qt::CursorShape shape, const QString& platformName);

} // namespace pictura::cursor_detail
