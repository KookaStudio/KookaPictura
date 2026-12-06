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
                           const QString& glyphDirectory = QStringLiteral(":/cursors/glyphs"));

} // namespace pictura::cursor_detail
