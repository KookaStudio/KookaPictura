#include "awa_detail.h"

#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QPixmap>

#include <cmath>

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
}

void AwaDetail::showAt(const QPointF& display, bool preview, const QList<AwaOverlayPath>& overlay)
{
    const double dpr = devicePixelRatioF();
    const QPointF origin(display.x() - width() / 2.0, display.y() - height() / 2.0);
    image_ = awa_render(origin.x(), origin.y(), dpr, static_cast<int>(std::ceil(width() * dpr)),
                        static_cast<int>(std::ceil(height() * dpr)), preview);
    image_.setDevicePixelRatio(dpr);
    if (!image_.isNull() && !overlay.isEmpty()) {
        // At 100% a display pixel is a logical pixel of the image. Aliased,
        // so each constraint keeps its exact state colour.
        QPainter painter(&image_);
        painter.translate(-origin);
        painter.setBrush(Qt::NoBrush);
        for (const AwaOverlayPath& shape : overlay) {
            QPen pen(shape.color, 2.0);
            pen.setCosmetic(true);
            painter.setPen(pen);
            painter.drawPath(shape.path);
        }
    }
    update();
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
