#include "image_view.h"

#include <QtGui/QPainter>

namespace pictura {

void ImageView::setCloneOverlay(const CloneOverlay& overlay)
{
    const auto footprint = [this](const CloneOverlay& tip) {
        if (tip.source.isNull()) return QRect();
        if (!tip.clipped) return rect();
        const qreal radius = tip.brushSize / 2.0;
        const QRectF box(tip.pointer - QPointF(radius, radius), QSizeF(tip.brushSize, tip.brushSize));
        return viewRotation().mapRect(imageToUnrotated().mapRect(box))
            .toAlignedRect().adjusted(-2, -2, 2, 2);
    };
    const QRegion damage = QRegion(footprint(cloneOverlay_)) + footprint(overlay);
    cloneOverlay_ = overlay;
    update(damage);
}

void ImageView::clearCloneOverlay()
{
    if (!cloneOverlay_.source.isNull()) {
        setCloneOverlay({});
    }
}

void ImageView::paintCloneOverlay(QPainter& painter)
{
    const auto& overlay = cloneOverlay_;
    if (overlay.source.isNull() || overlay.opacity <= 0 || panHidesBrush()) return;
    painter.save();
    if (overlay.clipped) {
        QPainterPath shape;
        QTransform brush;
        brush.translate(overlay.pointer.x(), overlay.pointer.y());
        brush.rotate(overlay.brushAngle);
        const qreal radius = overlay.brushSize / 2.0;
        shape.addEllipse(QRectF(-radius, -radius * overlay.brushRoundness,
                                radius * 2, radius * 2 * overlay.brushRoundness));
        painter.setClipPath(brush.map(shape), Qt::IntersectClip);
    }
    static constexpr QPainter::CompositionMode modes[] = {
        QPainter::CompositionMode_SourceOver, QPainter::CompositionMode_Darken,
        QPainter::CompositionMode_Lighten, QPainter::CompositionMode_Difference};
    painter.setCompositionMode(modes[std::clamp(overlay.mode, 0, 3)]);
    painter.setOpacity(overlay.opacity / 100.0);
    painter.translate(overlay.destinationAnchor);
    painter.rotate(-overlay.angle);
    painter.scale(overlay.scaleX, overlay.scaleY);
    painter.translate(-overlay.sourceAnchor);
    painter.drawImage(QRectF(QPointF(overlay.origin), QSizeF(overlay.source.size()) * overlay.sourceStep),
                      overlay.source);
    painter.restore();
}

} // namespace pictura
