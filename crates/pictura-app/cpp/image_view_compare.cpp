#include "image_view_compare.h"
#include "icons.h"

#include "image_view.h"
#include "quick_compare_bar.h"

#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <cmath>

namespace pictura {
namespace {
    constexpr double kDividerGrab = 6.0;
    constexpr double kClickSlop = 3.0;
    constexpr double kHandleRadius = 6.0;

    void paintLabel(QPainter& painter, const QPointF& topLeft, const QString& text)
    {
        const QFontMetrics fm(painter.font());
        const QRectF box(topLeft, QSizeF(fm.horizontalAdvance(text) + 12, fm.height() + 6));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 160));
        painter.drawRoundedRect(box, 3, 3);
        painter.setPen(Qt::white);
        painter.drawText(box, Qt::AlignCenter, text);
    }
} // namespace

QuickCompare::QuickCompare(ImageView* view)
    : QObject(view)
    , view_(view)
{
}

void QuickCompare::setActive(bool active)
{
    if (active == active_) {
        return;
    }
    active_ = active;
    draggingDivider_ = false;
    pressed_ = false;
    showingAfter_ = false;
    if (active_ && !bar_) {
        bar_ = new QuickCompareBar(view_);
        connect(bar_, &QuickCompareBar::modeChosen, this,
                [this](int mode) { setMode(Mode(mode)); });
        connect(bar_, &QuickCompareBar::showToggleRequested, this,
                [this] { setShowingAfter(!showingAfter_); });
        connect(bar_, &QuickCompareBar::doneRequested, this, &QuickCompare::exitRequested);
    }
    if (bar_) {
        syncBar();
        bar_->setVisible(active_);
        if (active_) {
            bar_->place();
            bar_->raise();
        }
    }
    view_->unsetCursor();
    view_->update();
    emit changed();
}

void QuickCompare::setMode(Mode mode)
{
    if (mode == mode_) {
        return;
    }
    mode_ = mode;
    showingAfter_ = false;
    syncBar();
    view_->update();
    emit changed();
}

void QuickCompare::setDivider(double fraction)
{
    fraction = std::clamp(fraction, 0.0, 1.0);
    if (fraction == divider_) {
        return;
    }
    divider_ = fraction;
    view_->update();
    emit changed();
}

void QuickCompare::setShowingAfter(bool after)
{
    if (after == showingAfter_ || mode_ != Single) {
        return;
    }
    showingAfter_ = after;
    syncBar();
    view_->update();
    emit changed();
}

void QuickCompare::setZoomNavigation(bool zoom)
{
    if (zoom == zoomNavigation_) {
        return;
    }
    zoomNavigation_ = zoom;
    emit changed();
}

QString QuickCompare::singleLabel() const
{
    return showingAfter_ ? tr("After") : tr("Before");
}

double QuickCompare::dividerWidgetPos() const
{
    const double extent = mode_ == TopBottom ? view_->height() : view_->width();
    double pos = divider_ * extent;
    const QRectF doc = view_->documentWidgetRect();
    if (!doc.isEmpty()) {
        pos = mode_ == TopBottom ? std::clamp(pos, doc.top(), doc.bottom())
                                 : std::clamp(pos, doc.left(), doc.right());
    }
    return pos;
}

QRectF QuickCompare::beforeRegion() const
{
    const QRectF all(view_->rect());
    switch (mode_) {
    case LeftRight:
        return QRectF(0.0, 0.0, dividerWidgetPos(), all.height());
    case TopBottom:
        return QRectF(0.0, 0.0, all.width(), dividerWidgetPos());
    case Single:
        break;
    }
    return showingAfter_ ? QRectF() : all;
}

void QuickCompare::paintBefore(QPainter& painter, const QRect& docDevice, const QPixmap& checker)
{
    const QRectF region = active_ ? beforeRegion() : QRectF();
    if (region.isEmpty()) {
        return;
    }
    painter.save();
    // The region is in widget pixels; the painter is in document space, so
    // the clip follows Rotate View and the document clip already set.
    const QTransform toDoc = painter.transform().inverted();
    QPainterPath widgetRegion;
    widgetRegion.addRect(region);
    painter.setClipPath(toDoc.map(widgetRegion), Qt::IntersectClip);
    painter.save();
    painter.resetTransform();
    painter.setBrushOrigin(docDevice.topLeft());
    painter.fillRect(docDevice, checker);
    painter.restore();
    if (crop_) {
        painter.translate(view_->cropContentOffset_);
        const QRectF visible = painter.transform().inverted().mapRect(QRectF(view_->rect()));
        // The coarsest level the canvas presents; a smaller baseline may stop
        // short of it, so step finer until one answers.
        for (int level = std::max(0, view_->presentLevel()); level >= 0; --level) {
            const int step = 1 << level;
            const int left = int(std::floor(std::max(0.0, visible.left()) / step));
            const int top = int(std::floor(std::max(0.0, visible.top()) / step));
            const int right = int(std::ceil(std::max(0.0, visible.right()) / step));
            const int bottom = int(std::ceil(std::max(0.0, visible.bottom()) / step));
            if (right <= left || bottom <= top) {
                break;
            }
            const QImage crop = crop_(level, left, top, right - left, bottom - top);
            if (!crop.isNull()) {
                painter.drawImage(QRectF(left * step, top * step, crop.width() * step,
                                         crop.height() * step),
                                  crop);
                break;
            }
        }
    }
    painter.restore();
}

void QuickCompare::paintChrome(QPainter& painter)
{
    if (!active_) {
        return;
    }
    painter.save();
    painter.resetTransform();
    painter.setClipping(false);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QFont font = painter.font();
    font.setPointSize(9);
    painter.setFont(font);
    const QPointF margin(8.0, 8.0);
    if (mode_ == Single) {
        paintLabel(painter, margin, singleLabel());
        painter.restore();
        return;
    }
    const double at = std::round(dividerWidgetPos()) + 0.5;
    const bool vertical = mode_ == LeftRight;
    // Span only the document where it is visible, so the line and its handle
    // never reach into the empty canvas margin.
    const QRectF doc = view_->documentWidgetRect();
    const QRectF visibleDoc = doc.intersected(QRectF(view_->rect()));
    const QRectF span = doc.isEmpty() ? QRectF(view_->rect())
                         : visibleDoc.isEmpty() ? doc
                                                : visibleDoc;
    const QLineF line = vertical ? QLineF(at, span.top(), at, span.bottom())
                                 : QLineF(span.left(), at, span.right(), at);
    painter.setPen(QPen(QColor(0, 0, 0, 90), 3.0));
    painter.drawLine(line);
    painter.setPen(QPen(Qt::white, 1.0));
    painter.drawLine(line);
    painter.setPen(QPen(QColor(0, 0, 0, 110), 1.0));
    painter.setBrush(Qt::white);
    painter.drawEllipse(line.center(), kHandleRadius, kHandleRadius);
    paintLabel(painter, margin, tr("Before"));
    const QFontMetrics fm(painter.font());
    const QPointF after = vertical
        ? QPointF(view_->width() - fm.horizontalAdvance(tr("After")) - 12 - margin.x(), margin.y())
        : QPointF(margin.x(), at + margin.y());
    paintLabel(painter, after, tr("After"));
    painter.restore();
}

bool QuickCompare::nearDivider(const QPointF& pos) const
{
    if (mode_ == Single) {
        return false;
    }
    // The grab zone covers the drawn line, not the whole canvas strip.
    const QRectF doc = view_->documentWidgetRect();
    if (!doc.isEmpty()) {
        const double across = mode_ == LeftRight ? pos.y() : pos.x();
        const double lo = mode_ == LeftRight ? doc.top() : doc.left();
        const double hi = mode_ == LeftRight ? doc.bottom() : doc.right();
        if (across < lo || across > hi) {
            return false;
        }
    }
    const double along = mode_ == LeftRight ? pos.x() : pos.y();
    return std::abs(along - dividerWidgetPos()) <= kDividerGrab;
}

void QuickCompare::updateCursor(const QPointF& pos)
{
    if (draggingDivider_ || nearDivider(pos)) {
        view_->setCursor(pictura::cursor(mode_ == LeftRight ? Qt::SplitHCursor : Qt::SplitVCursor));
    } else if (view_->panning_) {
        view_->setCursor(pictura::cursor(Qt::ClosedHandCursor));
    } else {
        view_->setCursor(pictura::cursor(zoomNavigation_ ? Qt::CrossCursor : Qt::OpenHandCursor));
    }
}

bool QuickCompare::mousePress(QMouseEvent* event)
{
    if (!active_) {
        return false;
    }
    // Middle-button and Space panning keep their own paths.
    if (event->button() == Qt::MiddleButton
        || (event->button() == Qt::LeftButton && view_->spacePan_)) {
        return false;
    }
    if (event->button() != Qt::LeftButton) {
        return true;
    }
    const QPointF pos = event->position();
    pressed_ = true;
    pressMoved_ = false;
    pressPos_ = pos;
    if (nearDivider(pos)) {
        draggingDivider_ = true;
    } else if (!zoomNavigation_) {
        view_->beginPan(pos);
    }
    updateCursor(pos);
    return true;
}

bool QuickCompare::mouseMove(QMouseEvent* event)
{
    if (!active_) {
        return false;
    }
    const QPointF pos = event->position();
    if (pressed_ && QLineF(pos, pressPos_).length() > kClickSlop) {
        pressMoved_ = true;
    }
    if (draggingDivider_) {
        const double extent = mode_ == LeftRight ? view_->width() : view_->height();
        setDivider(extent > 0 ? (mode_ == LeftRight ? pos.x() : pos.y()) / extent : 0.5);
        return true;
    }
    if (view_->panning_) {
        // The canvas's own pan path moves the view; no tool hears it.
        return false;
    }
    updateCursor(pos);
    return true;
}

bool QuickCompare::mouseRelease(QMouseEvent* event)
{
    if (!active_) {
        return false;
    }
    if (event->button() != Qt::LeftButton) {
        return event->button() != Qt::MiddleButton;
    }
    const QPointF pos = event->position();
    const bool click = pressed_ && !pressMoved_ && !draggingDivider_;
    pressed_ = false;
    draggingDivider_ = false;
    view_->panning_ = false;
    if (click && mode_ == Single) {
        setShowingAfter(!showingAfter_);
    } else if (click && zoomNavigation_) {
        const bool out = event->modifiers().testFlag(Qt::AltModifier);
        view_->setZoom(view_->zoom() * (out ? 0.5 : 2.0),
                       view_->viewRotation().inverted().map(pos));
    }
    updateCursor(pos);
    return true;
}

bool QuickCompare::keyPress(QKeyEvent* event)
{
    if (!active_) {
        return false;
    }
    const int key = event->key();
    if (key == Qt::Key_Escape || key == Qt::Key_Return || key == Qt::Key_Enter) {
        emit exitRequested();
        return true;
    }
    return false;
}

void QuickCompare::viewResized()
{
    if (bar_ && active_) {
        bar_->place();
    }
}

void QuickCompare::syncBar()
{
    if (bar_) {
        bar_->sync(int(mode_), showingAfter_);
    }
}

} // namespace pictura

#include "moc_image_view_compare.cpp"
