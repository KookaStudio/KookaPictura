// Pixels of the Type session's overlay (split from tool_type.cpp).

#include "type_ink.h"

#include "type_text_edit.h"

#include "pictura_app/src/cxxqt_object.cxxqt.h"

#include <QtCore/QtMath>
#include <QtGui/QColor>

namespace pictura {

QImage typePreviewImage(const QRect& rect, const QByteArray& rgba, bool mask)
{
    if (rect.isEmpty() || std::size_t(rect.width()) * rect.height() * 4 != std::size_t(rgba.size())) {
        return QImage();
    }
    const uchar* px = reinterpret_cast<const uchar*>(rgba.constData());
    QImage image(rect.size(), QImage::Format_RGBA8888);
    for (int y = 0; y < rect.height(); ++y) {
        uchar* row = image.scanLine(y);
        for (int x = 0; x < rect.width(); ++x) {
            const std::size_t i = (std::size_t(y) * rect.width() + x) * 4;
            if (mask) {
                row[4 * x] = 255;
                row[4 * x + 1] = 0;
                row[4 * x + 2] = 0;
                row[4 * x + 3] = uchar((255 - px[i + 3]) / 2);
            } else {
                for (int c = 0; c < 4; ++c) {
                    row[4 * x + c] = px[i + c];
                }
            }
        }
    }
    return image;
}

bool typeDarkUnder(PictureView& view, const QLineF& caret)
{
    double sum = 0.0;
    constexpr int kSamples = 5;
    for (int i = 0; i < kSamples; ++i) {
        const QPointF p = caret.pointAt((i + 0.5) / kSamples);
        const QColor c = QColor::fromRgba(view.sample_argb(qFloor(p.x()), qFloor(p.y())));
        const double a = c.alphaF();
        sum += a * (0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue()) + (1.0 - a) * 255.0;
    }
    return sum / kSamples < 128.0;
}

QList<QPolygonF> typeSelectionShapes(const TypeTextEdit& edit, const QList<QLineF>& stops)
{
    QList<QPolygonF> shapes;
    const QString& text = edit.text();
    for (int i = edit.selectionStart(); i < edit.selectionEnd(); ++i) {
        if (text.at(i) == QLatin1Char('\r') || text.at(i).isLowSurrogate()) {
            continue;
        }
        const int next = text.at(i).isHighSurrogate() ? i + 2 : i + 1;
        if (next >= stops.size()) {
            break;
        }
        const QLineF a = stops.at(i);
        const QLineF b = stops.at(next);
        shapes.append(QPolygonF({a.p1(), a.p2(), b.p2(), b.p1()}));
    }
    return shapes;
}

} // namespace pictura
