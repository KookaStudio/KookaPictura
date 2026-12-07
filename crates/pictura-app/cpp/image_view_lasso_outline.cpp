// The live lasso outline: its solid base and animated dash are chosen from the
// pixels the canvas is displaying under each part of the trace. Split from
// image_view.cpp to keep that translation unit inside its size ceiling.

#include "image_view.h"

#include <QtCore/QPair>
#include <QtGui/QColor>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QPolygonF>
#include <QtGui/QTransform>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

double linearChannel(double value)
{
    value /= 255.0;
    return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

double relativeLuminance(const QColor& color)
{
    return 0.2126 * linearChannel(color.red()) + 0.7152 * linearChannel(color.green())
        + 0.0722 * linearChannel(color.blue());
}

double contrastRatio(const QColor& a, const QColor& b)
{
    const double la = relativeLuminance(a);
    const double lb = relativeLuminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

QColor neutralContrast(const QColor& against)
{
    return contrastRatio(against, QColor(Qt::black))
               >= contrastRatio(against, QColor(Qt::white))
        ? QColor(Qt::black)
        : QColor(Qt::white);
}

QColor opaqueOnWhite(QColor color)
{
    if (color.alpha() >= 255) {
        return color;
    }
    const int alpha = color.alpha();
    const auto blend = [alpha](int channel) { return (channel * alpha + 255 * (255 - alpha)) / 255; };
    return QColor(blend(color.red()), blend(color.green()), blend(color.blue()));
}

} // namespace

QPair<QColor, QColor> ImageView::lassoOutlineColorsFor(const QColor& background)
{
    const QColor shown = opaqueOnWhite(background.isValid() ? background : QColor(Qt::white));
    const double saturation = shown.hsvSaturationF();
    const double lightness = shown.lightnessF();
    const double hue = shown.hsvHueF() < 0.0 ? 0.0 : shown.hsvHueF();

    QColor base;
    if (saturation < 0.15) {
        base = neutralContrast(shown);
    } else if (lightness < 0.33) {
        base = QColor(Qt::white);
    } else if (lightness > 0.67) {
        base = QColor(Qt::black);
    } else {
        base = QColor::fromHsvF(std::fmod(hue + 0.5, 1.0), 1.0, 1.0);
    }
    return qMakePair(base, neutralContrast(base));
}

QColor ImageView::displayedOutlineColorAt(const QPointF& imagePos) const
{
    if (!outlineSampleImage_ || outlineSampleImage_->isNull()) {
        return QColor(Qt::white);
    }
    const int scale = 1 << std::clamp(outlineSampleLevel_, 0, 30);
    const double x = (imagePos.x() - outlineSampleDocRect_.x()) / double(scale);
    const double y = (imagePos.y() - outlineSampleDocRect_.y()) / double(scale);
    const int px = int(std::floor(x));
    const int py = int(std::floor(y));
    if (px < 0 || py < 0 || px >= outlineSampleImage_->width()
        || py >= outlineSampleImage_->height()) {
        return QColor(Qt::white);
    }
    return outlineSampleImage_->pixelColor(px, py);
}

void ImageView::paintSelectionPreview(QPainter& painter)
{
    if (!selectionPreviewVisible()) {
        return;
    }
    painter.save();
    painter.setBrush(Qt::NoBrush);

    if (selectionPreviewAdaptive_) {
        // One sample per short device-space chunk so a long polygonal segment
        // changes colour as it crosses bands. The dash walk keeps a running
        // device-space distance so antsPhase_ animates continuously.
        constexpr double kChunkPixels = 6.0;
        constexpr double kPatternPixels = 8.0;
        constexpr double kOnPixels = 4.0;
        const QTransform toDevice = painter.worldTransform();
        for (const QPolygonF& loop : previewContours_) {
            if (loop.size() < 2) {
                continue;
            }
            const qsizetype count = loop.size();
            const qsizetype segments = selectionPreviewClosed_ ? count : count - 1;
            double cumulative = 0.0;
            for (qsizetype i = 0; i < segments; ++i) {
                const QPointF a = loop.at(i);
                const QPointF b = loop.at((i + 1) % count);
                const QPointF deviceA = toDevice.map(a);
                const QPointF deviceB = toDevice.map(b);
                const double length =
                    std::hypot(deviceB.x() - deviceA.x(), deviceB.y() - deviceA.y());
                if (length <= 0.0) {
                    continue;
                }
                const int chunks = std::max(1, int(std::ceil(length / kChunkPixels)));
                for (int chunk = 0; chunk < chunks; ++chunk) {
                    const double u0 = double(chunk) / chunks;
                    const double u1 = double(chunk + 1) / chunks;
                    const QPointF start = a + (b - a) * u0;
                    const QPointF end = a + (b - a) * u1;
                    const QColor sample = displayedOutlineColorAt(a + (b - a) * ((u0 + u1) / 2.0));
                    const QPair<QColor, QColor> colors = lassoOutlineColorsFor(sample);

                    painter.setPen(QPen(colors.first, 0, Qt::SolidLine));
                    painter.drawLine(start, end);

                    if (selectionPreviewSolid_) {
                        continue;
                    }
                    painter.setPen(QPen(colors.second, 0, Qt::SolidLine));
                    const double chunkStart = cumulative + length * u0;
                    const double chunkEnd = cumulative + length * u1;
                    double at = chunkStart;
                    while (at < chunkEnd - 1e-9) {
                        double phase = std::fmod(at + antsPhase_, kPatternPixels);
                        if (phase < 0.0) {
                            phase += kPatternPixels;
                        }
                        if (phase < kOnPixels) {
                            const double stop = std::min(chunkEnd, at + (kOnPixels - phase));
                            const double t0 = (at - cumulative) / length;
                            const double t1 = (stop - cumulative) / length;
                            painter.drawLine(a + (b - a) * t0, a + (b - a) * t1);
                            at = stop;
                        } else {
                            at = std::min(chunkEnd, at + (kPatternPixels - phase));
                        }
                    }
                }
                cumulative += length;
            }
        }
    } else {
        // The fixed outline: a solid white base under an animated black dashed
        // pen. Width 0 is a cosmetic 1-px line independent of pan and zoom.
        painter.setPen(QPen(Qt::white, 0));
        for (const QPolygonF& loop : previewContours_) {
            if (selectionPreviewClosed_) {
                painter.drawPolygon(loop);
            } else {
                painter.drawPolyline(loop);
            }
        }
        QPen secondPen(Qt::black, 0,
                       selectionPreviewSolid_ ? Qt::SolidLine : Qt::DashLine);
        if (!selectionPreviewSolid_) {
            secondPen.setDashOffset(antsPhase_);
        }
        painter.setPen(secondPen);
        for (const QPolygonF& loop : previewContours_) {
            if (selectionPreviewClosed_) {
                painter.drawPolygon(loop);
            } else {
                painter.drawPolyline(loop);
            }
        }
    }

    if (previewOriginActive_) {
        // 5 screen px whatever the zoom; the painter is in image space.
        const double half = 2.5 / std::max(zoom_, 1e-6);
        painter.setPen(QPen(Qt::black, 0));
        painter.setBrush(Qt::white);
        painter.drawRect(QRectF(previewOrigin_.x() - half, previewOrigin_.y() - half,
                                2 * half, 2 * half));
        painter.setBrush(Qt::NoBrush);
    }
    painter.restore();
}

} // namespace pictura
