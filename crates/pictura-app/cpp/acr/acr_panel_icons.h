#pragma once

#include "theme.h"

#include <QtGui/QIcon>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPixmap>

namespace pictura {

enum class RawGlyph {
    Aperture, Curve, Peaks, Channels, Tones, Lens, Camera, Presets,
    Barrel, Pincushion, Info, Shadow, Highlight
};

// Original monochrome glyphs on a 16-unit grid. Supersample the thin grid and lens outlines.
inline QIcon rawGlyph(RawGlyph glyph)
{
    QPixmap image(64, 64);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(4, 4);
    const QColor ink = Theme::tokenColor(QStringLiteral("content-control"));
    p.setPen(QPen(ink, 1.25, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    const auto circle = [&p](double r) { p.drawEllipse(QPointF(8, 8), r, r); };
    const auto line = [&p](double x, double y, double u, double v) {
        p.drawLine(QPointF(x, y), QPointF(u, v));
    };
    switch (glyph) {
    case RawGlyph::Aperture:
        circle(6.6);
        p.translate(8, 8);
        for (int i = 0; i < 6; ++i) {
            line(-1.6, -2.7, 6, -2.7);
            p.rotate(60);
        }
        break;
    case RawGlyph::Curve: {
        p.drawRect(QRectF(1.5, 1.5, 13, 13));
        line(1.5, 8, 14.5, 8);
        line(8, 1.5, 8, 14.5);
        QPainterPath path({2, 14});
        path.cubicTo(12, 14, 4, 2, 14, 2);
        p.drawPath(path);
        break;
    }
    case RawGlyph::Peaks:
        p.setBrush(ink);
        p.drawPolygon(QPolygonF{{1, 14}, {6, 2}, {11, 14}});
        line(10, 7, 11.5, 3);
        line(11.5, 3, 15, 12);
        line(15, 12, 13, 12);
        break;
    case RawGlyph::Channels:
        for (int i = 0; i < 3; ++i) {
            const QRectF band(1.5, 1.5 + 5 * i, 13, 3);
            p.drawRect(band);
            p.fillRect(QRectF(band.x(), band.y(), 3 + i * 4, 3), ink);
        }
        break;
    case RawGlyph::Tones:
        p.drawRect(QRectF(1.5, 2, 13, 4));
        p.fillRect(QRectF(1, 9, 14, 5), ink);
        break;
    case RawGlyph::Lens:
        p.drawEllipse(QRectF(1, 2, 4, 12));
        p.drawEllipse(QRectF(11, 2, 4, 12));
        line(8, 3, 8, 13);
        break;
    case RawGlyph::Camera:
        p.drawRoundedRect(QRectF(1, 4, 14, 10), 1.5, 1.5);
        p.drawEllipse(QPointF(8, 9), 3, 3);
        p.fillRect(QRectF(5, 2, 6, 2), ink);
        break;
    case RawGlyph::Presets:
        for (int y : {3, 8, 13}) {
            const int x = y == 8 ? 11 : 5;
            line(1, y, x - 2, y);
            line(x + 2, y, 15, y);
            p.drawEllipse(QPointF(x, y), 1.6, 1.6);
        }
        break;
    case RawGlyph::Barrel:
    case RawGlyph::Pincushion: {
        const double edge = glyph == RawGlyph::Barrel ? 3 : 1;
        const double control = glyph == RawGlyph::Barrel ? -1 : 5;
        p.translate(8, 8);
        for (int i = 0; i < 4; ++i) {
            QPainterPath side(QPointF(edge - 8, edge - 8));
            side.quadTo(0, control - 8, 8 - edge, edge - 8);
            p.drawPath(side);
            line(0, (edge + control) / 2 - 8, 0, 0);
            p.rotate(90);
        }
        break;
    }
    case RawGlyph::Info:
        circle(6.5);
        line(8, 7.5, 8, 11.5);
        line(8, 4.5, 8, 5);
        break;
    case RawGlyph::Highlight:
    case RawGlyph::Shadow:
        if (glyph == RawGlyph::Highlight) {
            p.setBrush(ink);
        }
        p.drawPolygon(QPolygonF{{1.5, 13}, {8, 2}, {14.5, 13}});
        break;
    }
    p.end();
    return QIcon(image);
}

} // namespace pictura
