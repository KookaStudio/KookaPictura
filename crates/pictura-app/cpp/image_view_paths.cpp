// ImageView overlay for the Pen tool group and the path selection tools: the
// Work Path's curve, anchors, direction handles, and bounding box. Ported from photorust's
// CanvasView::paintPathOverlay.

#include "image_view.h"

#include "path_overlay.h"

#include "api/view_bridge.h"

#include <QtGui/QPainter>

namespace pictura {

void ImageView::setPathOverlay(const PathOverlay& overlay)
{
    pathOverlay_ = overlay;
    update();
}

void showWorkPathOverlay(ImageView& canvas, PictureView* view)
{
    if (!view || !view->has_document()) {
        canvas.clearPathOverlay();
        return;
    }
    canvas.setPathOverlay(workPathOverlay(*view, -1));
}

void ImageView::clearPathOverlay()
{
    if (pathOverlay_.curve.isEmpty() && pathOverlay_.passiveCurve.isEmpty()
        && pathOverlay_.anchors.isEmpty() && pathOverlay_.preview.isEmpty()
        && pathOverlay_.mirrorAxis.isNull()) {
        return;
    }
    pathOverlay_ = PathOverlay();
    update();
}

QList<QPointF> ImageView::pathOverlaySelectedAnchorPositionsForTest() const
{
    if (pathOverlay_.anchorsSolid) {
        return pathOverlay_.anchors;
    }
    QList<QPointF> selected;
    for (int index : pathOverlay_.selectedAnchors) {
        if (index >= 0 && index < pathOverlay_.anchors.size()) {
            selected.append(pathOverlay_.anchors[index]);
        }
    }
    return selected;
}

QRectF ImageView::visiblePassivePathBoundsForTest() const
{
    return pathOverlayVisible_ && passivePathOverlayVisible_
        ? pathOverlay_.passiveCurve.boundingRect() : QRectF();
}

void ImageView::setPathOverlayVisible(bool editing, bool passive)
{
    if (pathOverlayVisible_ != editing || passivePathOverlayVisible_ != passive) {
        pathOverlayVisible_ = editing;
        passivePathOverlayVisible_ = passive;
        update();
    }
}

QTransform ImageView::pathOverlayPreviewMap(const PathOverlay& overlay) const
{
    if (!transformActive_ || transformShapeLayer_.isEmpty()
        || overlay.shapeLayer != transformShapeLayer_) {
        return QTransform();
    }
    return transformLayerMap();
}

QRectF ImageView::pathOverlayCurveBoundsForTest() const
{
    return pathOverlayPreviewMap(pathOverlay_).map(pathOverlay_.curve).boundingRect();
}

QList<QPointF> ImageView::pathOverlayAnchorsForTest() const
{
    QList<QPointF> anchors = pathOverlay_.anchors;
    const QTransform map = pathOverlayPreviewMap(pathOverlay_);
    for (QPointF& anchor : anchors) {
        anchor = map.map(anchor);
    }
    return anchors;
}

QList<QLineF> ImageView::pathOverlayHandlesForTest() const
{
    QList<QLineF> handles = pathOverlay_.handles;
    const QTransform map = pathOverlayPreviewMap(pathOverlay_);
    for (QLineF& handle : handles) {
        handle = map.map(handle);
    }
    return handles;
}

// Drawn in widget space so lines and glyphs keep their screen size at any zoom.
void ImageView::paintPathOverlay(QPainter& painter)
{
    const PathOverlay& o = pathOverlay_;
    const bool showPassive = passivePathOverlayVisible_ && !o.passiveCurve.isEmpty();
    if (!pathOverlayVisible_
        || (o.curve.isEmpty() && !showPassive && o.anchors.isEmpty() && o.preview.isEmpty()
            && o.mirrorAxis.isNull())) {
        return;
    }
    const QTransform toWidget = imageToUnrotated();
    const QTransform outlineToWidget = pathOverlayPreviewMap(o) * toWidget;
    const QColor blue = o.lineColor;
    painter.save();
    painter.setTransform(viewRotation());
    painter.setClipping(false);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);

    // The mirror axis: a dash-dot line, white under blue like the curve.
    if (!o.mirrorAxis.isNull()) {
        const QLineF axis = toWidget.map(o.mirrorAxis);
        painter.setPen(QPen(Qt::white, 2.4));
        painter.drawLine(axis);
        painter.setPen(QPen(blue, 1.0, Qt::DashDotLine));
        painter.drawLine(axis);
        // The grips that drag it, one at each end.
        painter.setPen(QPen(blue, 1.2));
        painter.setBrush(blue);
        for (const QPointF& end : {axis.p1(), axis.p2()}) {
            painter.drawRect(QRectF(end.x() - 3.5, end.y() - 3.5, 7.0, 7.0));
        }
        painter.setBrush(Qt::NoBrush);
    }

    // White under blue reads over light and dark pixels alike.
    QPainterPath curve = outlineToWidget.map(o.curve);
    if (showPassive) {
        curve.addPath(toWidget.map(o.passiveCurve));
    }
    painter.setPen(QPen(Qt::white, o.lineWidth + 1.5));
    painter.drawPath(curve);
    painter.setPen(QPen(blue, o.lineWidth));
    painter.drawPath(curve);
    // The preview (Rubber Band, Freeform trail, shape drag, mirrored half) gets
    // the same white underlay, so its dashes read over dark pixels too.
    const QPainterPath preview = toWidget.map(o.preview);
    painter.setPen(QPen(Qt::white, 2.2));
    painter.drawPath(preview);
    painter.setPen(QPen(blue, 1.0, Qt::DashLine));
    painter.drawPath(preview);
    if (!o.bounds.isNull()) {
        painter.setPen(QPen(blue, 1.0));
        painter.drawRect(outlineToWidget.mapRect(o.bounds));
    }

    painter.setPen(QPen(blue, 1.0));
    for (const QLineF& line : o.handles) {
        painter.drawLine(outlineToWidget.map(line));
    }
    painter.setBrush(Qt::white);
    for (const QLineF& line : o.handles) {
        painter.drawEllipse(outlineToWidget.map(line.p2()), 2.6, 2.6);
    }

    // Hollow squares, the active anchor (or a selected component's every
    // anchor) solid, as CS6 draws them.
    painter.setPen(QPen(blue, 1.2));
    for (int i = 0; i < o.anchors.size(); ++i) {
        const QPointF p = outlineToWidget.map(o.anchors.at(i));
        painter.setBrush(o.anchorsSolid || i == o.activeAnchor || o.selectedAnchors.contains(i) ? QBrush(blue)
                                                                 : QBrush(Qt::white));
        painter.drawRect(QRectF(p.x() - 2.5, p.y() - 2.5, 5.0, 5.0));
    }
    painter.restore();
}

} // namespace pictura
