#include "image_view.h"

#include <QtGui/QPainter>
#include <QtGui/QPalette>

namespace pictura {

void ImageView::setPuppetWarpPreview(QList<QPair<QRect, QImage>> patches, QImage maskOverlay)
{
    puppetWarpPreview_ = std::move(patches);
    puppetWarpMaskOverlay_ = std::move(maskOverlay);
    update();
}

void ImageView::setPuppetWarpOverlay(PuppetWarpOverlay overlay)
{
    puppetWarpOverlay_ = std::move(overlay);
    update();
}

void ImageView::clearPuppetWarpPresentation()
{
    puppetWarpPreview_.clear();
    puppetWarpMaskOverlay_ = {};
    puppetWarpOverlay_ = {};
    update();
}

void ImageView::paintPuppetWarpPreview(QPainter& painter, const QPoint& checkerOrigin,
                                      const QPixmap& checkerTile)
{
    for (const auto& [area, image] : puppetWarpPreview_) {
        // Transparent pixels in the new composite reveal the same checker
        // tile as the real document, even under a rotated view.
        const QRectF device(offset_ + QPointF(area.topLeft()) * zoom_,
                            QSizeF(area.size()) * zoom_);
        painter.save();
        painter.setWorldTransform(viewRotation());
        painter.setBrushOrigin(checkerOrigin);
        painter.fillRect(device, checkerTile);
        painter.restore();
        if (singleChannel() >= 0) {
            painter.drawImage(QRectF(area), channelImage(image, image.cacheKey()));
        } else {
            painter.drawImage(QRectF(area), image);
        }
    }
}

void ImageView::paintPuppetWarpOverlay(QPainter& painter)
{
    const auto& [mesh, pins, ring] = puppetWarpOverlay_;
    if (mesh.isEmpty() && pins.isEmpty() && !ring) {
        return;
    }
    painter.save();
    painter.resetTransform();
    painter.setRenderHint(QPainter::Antialiasing);
    QTransform mapping = viewRotation();
    mapping.translate(offset_.x(), offset_.y());
    mapping.scale(zoom_, zoom_);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(25, 25, 25, 155), 2.0));
    for (const QPolygonF& triangle : mesh) {
        painter.drawPolygon(mapping.map(triangle));
    }
    painter.setPen(QPen(QColor(240, 240, 240, 140), 1.0));
    for (const QPolygonF& triangle : mesh) {
        painter.drawPolygon(mapping.map(triangle));
    }
    if (ring) {
        const QPointF center = imageToWidget(*ring);
        painter.setPen(QPen(Qt::black, 2.0));
        painter.drawEllipse(center, kPuppetWarpRingRadius, kPuppetWarpRingRadius);
        painter.setPen(QPen(Qt::white, 1.0, Qt::DashLine));
        painter.drawEllipse(center, kPuppetWarpRingRadius, kPuppetWarpRingRadius);
    }
    for (const PuppetWarpPinVisual& pin : pins) {
        const qreal radius = pin.active ? 5.5 : 4.5;
        painter.setPen(QPen(Qt::black, 1.5));
        painter.setBrush(pin.selected ? palette().color(QPalette::Highlight) : Qt::white);
        painter.drawEllipse(imageToWidget(pin.position), radius, radius);
    }
    painter.restore();
}

} // namespace pictura
