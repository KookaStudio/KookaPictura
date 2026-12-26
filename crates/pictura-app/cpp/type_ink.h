#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QLineF>
#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtCore/QRectF>
#include <QtGui/QImage>
#include <QtGui/QPolygonF>

namespace pictura {

class PictureView;
class TypeTextEdit;

// Type overlay geometry: the ink box of a rendered preview, and the distance
// from a point to a caret-stop segment.

// The ink box: the box round the preview's non-transparent pixels inside
// `rect`, or `rect` itself when the buffer is missing or blank.
inline QRectF typeInkBox(const QRect& rect, const QByteArray& rgba)
{
    if (rect.isEmpty()) {
        return QRectF();
    }
    const int width = rect.width();
    const int height = rect.height();
    if (rgba.size() != width * height * 4) {
        return QRectF(rect);
    }
    int left = width;
    int right = -1;
    int top = height;
    int bottom = -1;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (uchar(rgba.at((y * width + x) * 4 + 3)) != 0) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }
    if (right < 0) {
        return QRectF(rect);
    }
    return QRectF(rect.left() + left, rect.top() + top, right - left + 1, bottom - top + 1);
}

// The overlay image of a preview's packed RGBA over `rect`; for a mask tool, the
// red quick-mask tint outside the type. Null when the buffer does not cover it.
QImage typePreviewImage(const QRect& rect, const QByteArray& rgba, bool mask);

// Whether the image under `caret` is dark (mean luminance below half,
// transparency read as the light checkerboard), so the caret draws white.
bool typeDarkUnder(PictureView& view, const QLineF& caret);

// One quad per selected letter of `edit`, between its caret `stops`.
QList<QPolygonF> typeSelectionShapes(const TypeTextEdit& edit, const QList<QLineF>& stops);

// The distance from `p` to the segment `line`.
inline double typeDistanceToSegment(const QPointF& p, const QLineF& line)
{
    const QPointF d = line.p2() - line.p1();
    const double length2 = d.x() * d.x() + d.y() * d.y();
    double t = 0.0;
    if (length2 > 0.0) {
        const QPointF w = p - line.p1();
        t = qBound(0.0, (w.x() * d.x() + w.y() * d.y()) / length2, 1.0);
    }
    return QLineF(p, line.p1() + t * d).length();
}

} // namespace pictura
