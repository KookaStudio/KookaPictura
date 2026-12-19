#include "notification_status_bar.h"

#include <QtGui/QFontMetricsF>
#include <QtGui/QHelpEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOption>
#include <QtWidgets/QToolTip>

#include <cmath>

namespace pictura {

NotificationStatusBar::NotificationStatusBar(QWidget* parent)
    : QStatusBar(parent)
{
    // Hover tracking only swaps the cursor over the close control.
    setMouseTracking(true);
    connect(this, &QStatusBar::messageChanged, this, [this](const QString& message) {
        if (message.isEmpty()) {
            unsetCursor();
        }
    });
}

void NotificationStatusBar::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    // The banner owns the message: draw the themed panel, then the pill and its
    // text once. The base paintEvent would draw the message text a second time
    // across the whole bar, including the readouts the message is replacing.
    QPainter painter(this);
    QStyleOption option;
    option.initFrom(this);
    style()->drawPrimitive(QStyle::PE_PanelStatusBar, &option, &painter, this);

    const QString message = currentMessage();
    if (message.isEmpty()) {
        return;
    }

    const QRect rect = messageRect();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(QPen(QColor(0xd4, 0xb1, 0x06), 1));
    painter.setBrush(QColor(0xff, 0xf3, 0xb0));
    painter.drawRoundedRect(rect.adjusted(0, 2, 0, -2), 4, 4);
    const QColor ink(0x20, 0x18, 0x00);
    const QRect close = closeRect();
    const QRect textRect(rect.left() + 6, rect.top(), qMax(0, close.left() - 4 - rect.left() - 6),
                         rect.height());
    painter.setPen(ink);
    painter.drawText(textRect, Qt::AlignLeading | Qt::AlignVCenter | Qt::TextSingleLine,
                     fontMetrics().elidedText(message, Qt::ElideRight, textRect.width()));

    const QRectF cross(QRectF(close).center() - QPointF(4, 4), QSizeF(8, 8));
    painter.setPen(QPen(ink, 1.5, Qt::SolidLine, Qt::RoundCap));
    painter.drawLine(cross.topLeft(), cross.bottomRight());
    painter.drawLine(cross.topRight(), cross.bottomLeft());
}

QRect NotificationStatusBar::closeRect() const
{
    const QRect banner = messageRect();
    const int side = qMin(qMax(0, banner.height() - 4), banner.width());
    return QRect(banner.right() - side - 1, banner.top() + (banner.height() - side) / 2, side,
                 side);
}

void NotificationStatusBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && !currentMessage().isEmpty()
        && closeRect().contains(event->position().toPoint())) {
        clearMessage();
        event->accept();
        return;
    }
    QStatusBar::mousePressEvent(event);
}

void NotificationStatusBar::mouseMoveEvent(QMouseEvent* event)
{
    const bool overClose = !currentMessage().isEmpty()
                           && closeRect().contains(event->position().toPoint());
    if (overClose) {
        setCursor(Qt::PointingHandCursor);
    } else {
        unsetCursor();
    }
    QStatusBar::mouseMoveEvent(event);
}

bool NotificationStatusBar::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        if (!currentMessage().isEmpty() && closeRect().contains(help->pos())) {
            QToolTip::showText(help->globalPos(), tr("Close"), this, closeRect());
        } else {
            QToolTip::hideText();
            event->ignore();
        }
        return true;
    }
    return QStatusBar::event(event);
}

QRect NotificationStatusBar::messageRect() const
{
    const int left = 6;
    int right = width() - 12;
    // Direct children only: a readout's internal widget has its own coordinate
    // space and would collapse the banner.
    for (QWidget* child : findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        if (!child->isVisible()) {
            continue;
        }
        const int x = child->geometry().x();
        if (x > 0) {
            right = qMin(right, x - 2);
        }
    }
    const int available = qMax(0, right - left);
    const QString message = currentMessage();
    if (message.isEmpty()) {
        return QRect(left, 0, available, height());
    }

    const int side = qMin(qMax(0, height() - 4), available);
    // Round the fractional advance up: elidedText lays out the message at the
    // precise advance, so the integer horizontalAdvance can be a pixel short.
    const int textWidth
        = static_cast<int>(std::ceil(QFontMetricsF(font()).horizontalAdvance(message)));
    // 6 px text inset, 4 px gap before the close control, the 2 px right inset,
    // and the control itself: the banner ends where the text needs it to.
    const int wanted = 6 + textWidth + 4 + 2 + side;
    return QRect(left, 0, qMin(available, wanted), height());
}

} // namespace pictura

#include "moc_notification_status_bar.cpp"
