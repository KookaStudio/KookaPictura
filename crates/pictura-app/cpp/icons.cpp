#include "icons.h"

#include "cursor_rendering.h"

#include <QtCore/QFile>
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QDataStream>
#include <QtCore/QJsonObject>
#include <QtCore/QLineF>
#include <QtCore/QPointF>
#include <QtCore/QRegularExpression>
#include <QtCore/QString>
#include <QtGui/QCursor>
#include <QtGui/QGuiApplication>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtSvg/QSvgRenderer>
#include <QtWidgets/QApplication>

#include <cmath>

#include "svg_icon_engine.h"
#include "visual_assets.h"

namespace pictura {

QIcon icon(const QString& id)
{
    const QString svg = visual_assets::iconPath(id);
    if (!svg.isEmpty()) {
        return QIcon(new SvgIconEngine(svg, visual_assets::iconPath(id, true)));
    }
    const QString png = QStringLiteral(":/icons/") + id + QStringLiteral(".png");
    if (QFile::exists(png)) {
        return QIcon(png);
    }
    return QIcon();
}

QIcon icon(const QString& id, const QColor& color)
{
    const QString svg = visual_assets::iconPath(id);
    if (!svg.isEmpty()) {
        return QIcon(new SvgIconEngine(svg, visual_assets::iconPath(id, true), color));
    }
    return icon(id);
}

QCursor cursor(const QString& id)
{
    return cursor(id, 12, 12);
}

QCursor cursor(const QString& id, int hotX, int hotY)
{
    return cursor(id, hotX, hotY, 0.0);
}

namespace {

constexpr int cursorCanvasSize = 32;

} // namespace

QCursor cursor_detail::renderMappedCursor(const QJsonObject& map, const QString& id,
                                          const QPoint& hotspot, double degrees, qreal dpr,
                                          const QString& glyphDirectory)
{
    const QJsonObject binding = map.value(id).toObject();
    const QString glyph = binding.value(QStringLiteral("glyph")).toString();
    static const QRegularExpression glyphName(QStringLiteral(R"(\A[A-Za-z0-9][A-Za-z0-9._-]*\.svg\z)"));
    if (!glyphName.match(glyph).hasMatch()) {
        return {};
    }

    QPointF offset;
    const QJsonValue offsetValue = binding.value(QStringLiteral("offset"));
    if (!offsetValue.isUndefined()) {
        const QJsonArray coordinates = offsetValue.toArray();
        if (coordinates.size() != 2 || !coordinates.at(0).isDouble() ||
            !coordinates.at(1).isDouble()) {
            return {};
        }
        offset = QPointF(coordinates.at(0).toDouble(), coordinates.at(1).toDouble());
        if (!std::isfinite(offset.x()) || !std::isfinite(offset.y())) {
            return {};
        }
    }

    const QString path = glyphDirectory.isEmpty()
        ? visual_assets::assetPath(QStringLiteral("cursors/glyphs/") + glyph)
        : glyphDirectory + QLatin1Char('/') + glyph;
    const auto source = visual_assets::svgSource(path);
    if (source.bytes.isEmpty()) {
        return {};
    }

    const int size = qRound(cursorCanvasSize * dpr);
    const QPointF physicalHotspot = QPointF(hotspot) * dpr;
    QByteArray variant;
    QDataStream key(&variant, QIODevice::WriteOnly);
    key.setVersion(QDataStream::Qt_6_0);
    key << QByteArrayLiteral("cursor") << size << dpr << hotspot << offset << degrees;

    const QImage image = visual_assets::cachedImage(source, QSize(size, size), variant, [&] {
        QSvgRenderer renderer(source.bytes);
        if (!renderer.isValid()) {
            return QImage();
        }
        QImage result(size, size, QImage::Format_ARGB32_Premultiplied);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        if (degrees != 0.0) {
            painter.setRenderHint(QPainter::Antialiasing);
            painter.translate(physicalHotspot);
            painter.rotate(degrees);
            painter.translate(-physicalHotspot);
        }
        painter.translate(offset * dpr);
        renderer.render(&painter, QRectF(0, 0, size, size));
        painter.end();
        return result;
    });
    if (image.isNull()) {
        return {};
    }
    QPixmap pixmap = QPixmap::fromImage(image);
    pixmap.setDevicePixelRatio(dpr);
    const QPointF given = QPointF(hotspot) * hotspotScale(dpr);
    return QCursor(pixmap, qRound(given.x()), qRound(given.y()));
}

qreal cursor_detail::hotspotScale(qreal dpr)
{
#ifdef Q_OS_MACOS
    // Cocoa sizes the cursor image in points from the pixmap's ratio and
    // reads the hotspot in points too; a pixel hotspot would land dpr times
    // too far from the image origin, off the arrow's tip on a Retina screen.
    Q_UNUSED(dpr);
    return 1.0;
#else
    return dpr;
#endif
}

qreal cursor_detail::cursorPixelRatio(qreal deviceRatio)
{
#ifdef Q_OS_MACOS
    Q_UNUSED(deviceRatio);
    return 1.0;
#else
    return deviceRatio;
#endif
}

QPoint cursor_detail::hotspotPixel(const QCursor& cursor)
{
    const qreal dpr = cursor.pixmap().devicePixelRatio();
    const QPointF pixel = QPointF(cursor.hotSpot()) * (dpr / hotspotScale(dpr));
    return QPoint(qRound(pixel.x()), qRound(pixel.y()));
}

QCursor cursor(const QString& id, int hotX, int hotY, double degrees)
{
    // A hover asks for its cursor on every pointer move. Reusing one QCursor
    // per key keeps its pixmap's cache key, so xcb reuses the X cursor it made
    // rather than creating one per move. Leaked so no pixmap is destroyed after
    // the application in static destruction.
    static auto* cache = new QHash<QString, QCursor>();
    const qreal dpr = cursor_detail::cursorPixelRatio(qApp ? qApp->devicePixelRatio() : 1.0);
    const QString key = QStringLiteral("%1|%2|%3|%4|%5")
                            .arg(id)
                            .arg(hotX)
                            .arg(hotY)
                            .arg(degrees, 0, 'g', 17)
                            .arg(dpr, 0, 'g', 17);
    auto it = cache->constFind(key);
    if (it == cache->constEnd()) {
        it = cache->insert(key, cursor_detail::renderMappedCursor(
            visual_assets::cursorBindings(), id, {hotX, hotY}, degrees, dpr));
    }
    return *it;
}

bool cursor_detail::usesPlatformCursor(Qt::CursorShape shape, const QString& platformName)
{
    if (platformName != QLatin1String("cocoa")) {
        return false;
    }
    switch (shape) {
    case Qt::ArrowCursor:
    case Qt::OpenHandCursor:
    case Qt::ClosedHandCursor:
    case Qt::PointingHandCursor:
    case Qt::CrossCursor:
    case Qt::IBeamCursor:
    case Qt::SizeHorCursor:
    case Qt::SizeVerCursor:
    case Qt::SizeFDiagCursor:
    case Qt::SizeBDiagCursor:
    case Qt::SplitHCursor:
    case Qt::SplitVCursor:
    case Qt::ForbiddenCursor:
        return true;
    default:
        return false;
    }
}

QCursor cursor(Qt::CursorShape shape)
{
    if (cursor_detail::usesPlatformCursor(shape, QGuiApplication::platformName())) {
        return QCursor(shape);
    }
    const char* id;
    QPoint hotspot(12, 12);
    switch (shape) {
    case Qt::ArrowCursor:
        id = "cursor.workspace";
        hotspot = QPoint(2, 2);
        break;
    case Qt::OpenHandCursor:
        id = "cursor.openHand";
        break;
    case Qt::ClosedHandCursor:
        id = "cursor.closedHand";
        break;
    case Qt::PointingHandCursor:
        id = "cursor.pointingHand";
        hotspot = QPoint(9, 2);
        break;
    case Qt::CrossCursor:
        id = "cursor.crosshair";
        break;
    case Qt::IBeamCursor:
        id = "tool.horizontaltype";
        break;
    case Qt::SizeAllCursor:
        id = "cursor.moveAnyDirection";
        break;
    case Qt::SizeHorCursor:
        id = "cursor.resizeHorizontal";
        break;
    case Qt::SizeVerCursor:
        id = "cursor.resizeVertical";
        break;
    case Qt::SizeFDiagCursor:
        id = "cursor.resizeDownRight";
        break;
    case Qt::SizeBDiagCursor:
        id = "cursor.resizeDownLeft";
        break;
    case Qt::SplitHCursor:
        id = "cursor.splitHorizontal";
        break;
    case Qt::SplitVCursor:
        id = "cursor.splitVertical";
        break;
    case Qt::ForbiddenCursor:
        id = "cursor.forbidden";
        break;
    case Qt::WaitCursor:
        id = "cursor.wait";
        break;
    case Qt::BusyCursor:
        id = "cursor.busy";
        hotspot = QPoint(2, 2);
        break;
    default:
        return QCursor(shape);
    }

    const QCursor mapped = cursor(QString::fromLatin1(id), hotspot.x(), hotspot.y());
    return mapped.pixmap().isNull() ? QCursor(shape) : mapped;
}

QCursor rotateCursor(const QPointF& centre, const QPointF& pointer)
{
    const QLineF out(centre, pointer);
    const double heading = out.length() > 1e-6 ? -out.angle() : -45.0;
    // The F1411 arc bulges down-right from its hotspot at the top-left handle.
    constexpr double artworkHeading = -135.0;
    const int step = int(std::lround((heading - artworkHeading) / 5.0)) % 72;
    return cursor(QStringLiteral("cursor.rotate"), 12, 12, (step < 0 ? step + 72 : step) * 5.0);
}

} // namespace pictura
