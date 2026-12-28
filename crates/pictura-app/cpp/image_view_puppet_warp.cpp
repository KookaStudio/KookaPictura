#include "image_view.h"

#include <QtGui/QPainter>
#include <QtGui/QPalette>

#include <utility>

namespace pictura {

void ImageView::setPuppetWarpPreview(QList<QPair<QRect, QImage>> patches, QImage maskOverlay)
{
    puppetWarpPreview_ = std::move(patches);
    patternedMaskOverlay_ = {};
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
    patternedMaskOverlay_ = {};
    puppetWarpMaskOverlay_ = {};
    puppetWarpOverlay_ = {};
    update();
}

QImage ImageView::puppetWarpPreviewForTest() const
{
    return puppetWarpPreview_.isEmpty() ? QImage() : puppetWarpPreview_.first().second;
}

QRect ImageView::puppetWarpPreviewAreaForTest() const
{
    return puppetWarpPreview_.isEmpty() ? QRect() : puppetWarpPreview_.first().first;
}

void ImageView::appendHealingPreview(const QRect& rect, const QImage& image)
{
    // Keep a single tile per touched area, even when a stroke retraces itself.
    constexpr int side = 128;
    const QRect inside = rect.intersected(QRect(QPoint(), docSize_));
    if (inside.isEmpty()) {
        return;
    }
    for (int y = inside.top() / side * side; y <= inside.bottom(); y += side) {
        for (int x = inside.left() / side * side; x <= inside.right(); x += side) {
            const QRect tile(x, y, side, side);
            const QRect hit = tile.intersected(inside);
            auto& [coverage, pixels] = healingPreview_[tile.topLeft()];
            if (pixels.isNull()) {
                pixels = QImage(tile.size(), QImage::Format_ARGB32_Premultiplied);
                pixels.fill(Qt::transparent);
            }
            coverage += hit;
            QPainter patch(&pixels);
            patch.setCompositionMode(QPainter::CompositionMode_Source);
            patch.drawImage(hit.topLeft() - tile.topLeft(), image, hit.translated(-rect.topLeft()));
        }
    }
    const QRectF screen = viewRotation().mapRect(imageToUnrotated().mapRect(QRectF(inside)));
    update(screen.toAlignedRect().adjusted(-2, -2, 2, 2));
}

void ImageView::clearHealingPreview()
{
    if (!healingPreview_.isEmpty()) {
        healingPreview_.clear();
        update();
    }
}

QImage ImageView::healingPreviewForTest(QPoint point) const
{
    for (const auto& [area, image] : healingPreview_) {
        if (area.contains(point)) {
            return image;
        }
    }
    return {};
}

void ImageView::paintCompositePreviews(QPainter& painter, const QPoint& checkerOrigin,
                                      const QPixmap& checkerTile)
{
    const auto paint = [&](const QRect& area, const QImage& image) {
        // Transparent pixels in the new composite reveal the same checker
        // tile as the real document, even under a rotated view.
        const QRectF device = imageToUnrotated().mapRect(area);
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
    };
    for (const auto& [area, image] : std::as_const(puppetWarpPreview_)) {
        paint(area, image);
    }
    for (auto it = healingPreview_.cbegin(); it != healingPreview_.cend(); ++it) {
        const auto& [coverage, image] = it.value();
        painter.save();
        painter.setClipRegion(coverage, Qt::IntersectClip);
        paint(QRect(it.key(), image.size()), image);
        painter.restore();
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
    mapping.scale(horizontalZoom(), zoom_);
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
