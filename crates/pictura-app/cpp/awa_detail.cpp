#include "awa_detail.h"
#include "filter_workspace_profile.h"

#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QPixmap>

#include <cmath>
#include <utility>

#include "api/filters_bridge.h"

namespace pictura {

const QBrush& awaCheckerBrush()
{
    static const QBrush brush = [] {
        QPixmap tile(16, 16);
        tile.fill(Qt::white);
        QPainter p(&tile);
        p.fillRect(0, 0, 8, 8, QColor(0xcc, 0xcc, 0xcc));
        p.fillRect(8, 8, 8, 8, QColor(0xcc, 0xcc, 0xcc));
        return QBrush(tile);
    }();
    return brush;
}

AwaDetail::AwaDetail(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("awaDetail"));
    setFixedSize(256, 192);
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (!active_) { return; }
        QImage next = awa_render_take(1);
        if (next.isNull()) { return; }
        next.setDevicePixelRatio(requestedDpr_);
        if (!requestedOverlay_.isEmpty()) {
            const FilterWorkspaceStage profile("awa-detail-draw", requestedOverlay_.size());
            QPainter painter(&next);
            painter.translate(-requestedOrigin_);
            painter.setBrush(Qt::NoBrush);
            for (const AwaOverlayPath& shape : requestedOverlay_) {
                QPen pen(shape.color, 2.0);
                pen.setCosmetic(true);
                painter.setPen(pen);
                painter.drawPath(shape.path);
            }
        }
        image_ = std::move(next);
        update();
    });
    timer->start(16);
}

void AwaDetail::showAt(const QPointF& display, bool preview, const QList<AwaOverlayPath>& overlay)
{
    requestedDpr_ = devicePixelRatioF();
    requestedOrigin_ = QPointF(display.x() - width() / 2.0, display.y() - height() / 2.0);
    requestedOverlay_ = overlay;
    image_ = QImage();
    update();
    awa_render_start(1, requestedOrigin_.x(), requestedOrigin_.y(), requestedDpr_,
                     static_cast<int>(std::ceil(width() * requestedDpr_)),
                     static_cast<int>(std::ceil(height() * requestedDpr_)), preview, false);
}

void AwaDetail::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), awaCheckerBrush());
    if (!image_.isNull()) {
        painter.drawImage(QPointF(0, 0), image_);
    }
    painter.setPen(palette().color(QPalette::Mid));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
}

} // namespace pictura

#include "moc_awa_detail.cpp"
