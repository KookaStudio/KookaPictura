#include "acr/acr_controls.h"
#include "acr/acr_preview_pane.h"
#include "brush_tip_preview.h"
#include "accessibility.h"
#include "blend_if_slider.h"
#include "canvas_size_dialog.h"
#include "gradient_editor_dialog.h"
#include "panels/color_range_bar.h"
#include "panels/navigator_panel.h"
#include "color_picker_dialog.h"
#include "gradient_noise_page.h"
#include "panels/angle_dial.h"
#include "panels/color_panel.h"
#include "panels/histogram_view.h"
#include "panels/swatches_panel.h"
#include "tab_spinner.h"
#include "toolbox.h"

#include <algorithm>
#include <iterator>
#include <QtCore/QCoreApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QScrollArea>

namespace pictura {

// Each grip applies different window bounds and minimum-size rules. Send a
// complete drag through that grip without moving the system pointer.
bool accessibility::resizeGrip(QWidget* grip, QKeyEvent* event)
{
    const auto delta = arrowDelta(event) * 100;
    if (delta.isNull())
        return false;
    const QPointF local = grip->rect().center();
    const QPointF global = grip->mapToGlobal(local);
    QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent move(QEvent::MouseMove, local + delta, global + delta, Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, local, global + delta, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(grip, &press);
    QCoreApplication::sendEvent(grip, &move);
    QCoreApplication::sendEvent(grip, &release);
    return true;
}

void BrushTipPreview::keyPressEvent(QKeyEvent* event)
{
    const auto delta = accessibility::arrowDelta(event);
    if (delta.isNull())
        return QWidget::keyPressEvent(event);
    move(pos() + (delta * 100).toPoint());
    clampToParent();
}

void AcrPreviewPane::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space) {
        if (!event->isAutoRepeat()) {
            temporaryHand_ = true;
            handDragged_ = false;
            setCursor(Qt::OpenHandCursor);
        }
        return;
    }
    const QRect area = imageRect_.intersected(viewport(false));
    const auto delta = accessibility::arrowDelta(event);
    const bool activate = event->key() == Qt::Key_Return;
    if (area.isEmpty() || (delta.isNull() && !activate))
        return QWidget::keyPressEvent(event);
    QPoint point = keyboardPoint_.value_or(area.center()) + (delta * 100).toPoint();
    point.setX(qBound(area.left(), point.x(), area.right()));
    point.setY(qBound(area.top(), point.y(), area.bottom()));
    keyboardPoint_ = point;
    update();
    int r, g, b;
    if (imageColorAt(point, &r, &g, &b))
        setAccessibleDescription(tr("x %1, y %2, RGB %3, %4, %5. Space starts or finishes a gesture.")
            .arg(point.x() - imageRect_.x()).arg(point.y() - imageRect_.y()).arg(r).arg(g).arg(b));

    if (activate && tool_ == AcrTool::Zoom) {
        stepZoom(event->modifiers().testFlag(Qt::AltModifier) ? -1 : 1, QPointF(point));
        return;
    }
    // Reuse the active tool's normal sampling, panning and drag rules.
    const bool dragging = panning_ || gestureActive_;
    const auto type = activate ? (dragging ? QEvent::MouseButtonRelease : QEvent::MouseButtonPress)
                               : QEvent::MouseMove;
    QMouseEvent pointer(type, QPointF(point), QPointF(mapToGlobal(point)),
                        activate ? Qt::LeftButton : Qt::NoButton,
                        dragging != activate ? Qt::LeftButton : Qt::NoButton, event->modifiers());
    if (!activate)
        mouseMoveEvent(&pointer);
    else if (dragging)
        mouseReleaseEvent(&pointer);
    else
        mousePressEvent(&pointer);
}


void AnchorSelector::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Left: setAnchor(x_ - 1, y_); return;
    case Qt::Key_Right: setAnchor(x_ + 1, y_); return;
    case Qt::Key_Up: setAnchor(x_, y_ - 1); return;
    case Qt::Key_Down: setAnchor(x_, y_ + 1); return;
    default: QWidget::keyPressEvent(event);
    }
}

void NavigatorThumbnail::keyPressEvent(QKeyEvent* event)
{
    if (!hasImage() || !centerRequested_)
        return QWidget::keyPressEvent(event);
    QPointF target = proxyImageRect().center();
    const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
    switch (event->key()) {
    case Qt::Key_Left: target.rx() -= step; break;
    case Qt::Key_Right: target.rx() += step; break;
    case Qt::Key_Up: target.ry() -= step; break;
    case Qt::Key_Down: target.ry() += step; break;
    default: return QWidget::keyPressEvent(event);
    }
    const auto size = documentSize();
    target.setX(qBound(0.0, target.x(), double(size.width())));
    target.setY(qBound(0.0, target.y(), double(size.height())));
    setAccessibleDescription(tr("Center %1, %2").arg(target.x()).arg(target.y()));
    centerRequested_(target);
}

void GradientSwatch::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return)
        emit clicked();
    else
        QWidget::keyPressEvent(event);
}

void GradientStopBar::keyPressEvent(QKeyEvent* event)
{
    const int index = kind_ == StopKind::Color ? selected_ : selectedOpacity_;
    switch (event->key()) {
    case Qt::Key_Up: selectOpacity(qMax(0, index)); return;
    case Qt::Key_Down: select(qMax(0, index)); return;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        const int next = qMax(0, index + (event->key() == Qt::Key_Left ? -1 : 1));
        if (kind_ == StopKind::Color)
            select(next);
        else
            selectOpacity(next);
        return;
    }
    default: QWidget::keyPressEvent(event);
    }
}

void ColorRangeBar::keyPressEvent(QKeyEvent* event)
{
    if (!editable_ || band_.size() != 4 || drag_ != Drag::None)
        return QWidget::keyPressEvent(event);
    if (event->key() == Qt::Key_Up || event->key() == Qt::Key_Down) {
        keyboardHandle_ = (keyboardHandle_ + (event->key() == Qt::Key_Up ? 1 : 4)) % 5;
        describeBand();
        update();
        return;
    }
    if (event->key() != Qt::Key_Left && event->key() != Qt::Key_Right)
        return QWidget::keyPressEvent(event);
    constexpr Drag modes[] = {Drag::Move, Drag::OuterLeft, Drag::InnerLeft, Drag::InnerRight, Drag::OuterRight};
    const int step = event->key() == Qt::Key_Left ? -1 : 1;
    emit gestureStarted();
    adjustBand(modes[keyboardHandle_], band_, 0, step);
    emit gestureEnded();
}

void SwatchGrid::keyPressEvent(QKeyEvent* event)
{
    const auto& layout = layoutFor(width());
    QList<LayoutItem> visible;
    int position = -1;
    for (const auto& cell : layout) {
        if (cell.swatch < 0)
            continue;
        if (cell.swatch == current_)
            position = int(visible.size());
        visible.append(cell);
    }
    const int columns = gridLayout() ? qMax(1, columnsForWidth(width())) : 1;
    const int last = int(visible.size()) - 1;
    if (last < 0)
        return QWidget::keyPressEvent(event);
    switch (event->key()) {
    case Qt::Key_Home: position = 0; break;
    case Qt::Key_End: position = last; break;
    case Qt::Key_Left: --position; break;
    case Qt::Key_Right: ++position; break;
    case Qt::Key_Up: position -= columns; break;
    case Qt::Key_Down: position += columns; break;
    case Qt::Key_Space:
    case Qt::Key_Return:
        if (position >= 0) {
            const QColor color = swatches_.at(current_).color;
            if (event->modifiers().testFlag(Qt::ControlModifier))
                emit backgroundPicked(color);
            else
                emit foregroundPicked(color);
        }
        return;
    default: return QWidget::keyPressEvent(event);
    }
    const auto cell = visible.at(qBound(0, position, last));
    selectColor(cell.swatch, {});
    for (auto* parent = parentWidget(); parent; parent = parent->parentWidget()) {
        if (auto* scroll = qobject_cast<QScrollArea*>(parent)) {
            scroll->ensureVisible(cell.rect.center().x(), cell.rect.center().y());
            break;
        }
    }
}

void HistogramView::keyPressEvent(QKeyEvent* event)
{
    if (!interactive_)
        return QWidget::keyPressEvent(event);
    switch (event->key()) {
    case Qt::Key_Space: emit uncachedRefreshRequested(); return;
    case Qt::Key_Home: point(0, 0); return;
    case Qt::Key_End: point(255, 255); return;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        const int level = qBound(0, last_ + (event->key() == Qt::Key_Left ? -1 : 1), 255);
        point(level, level);
        return;
    }
    default: return QWidget::keyPressEvent(event);
    }
}

void AngleDial::keyPressEvent(QKeyEvent* event)
{
    const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
    switch (event->key()) {
    case Qt::Key_Left:
    case Qt::Key_Down: setAngle(angle_ - step); break;
    case Qt::Key_Right:
    case Qt::Key_Up: setAngle(angle_ + step); break;
    default: return QWidget::keyPressEvent(event);
    }
    emit angleChanged(angle_);
    emit released();
}

void AcrRangeSlider::keyPressEvent(QKeyEvent* event)
{
    if (event->key() != Qt::Key_Left && event->key() != Qt::Key_Right)
        return QWidget::keyPressEvent(event);
    const double step = (event->key() == Qt::Key_Left ? -1 : 1) * (decimals_ ? 0.1 : 1.0);
    if (event->modifiers().testFlag(Qt::ShiftModifier))
        editLimit(false,hi_+step);
    else
        editLimit(true,lo_+step);
    emit valueChanged();
}

void ChannelRangeSlider::keyPressEvent(QKeyEvent* event)
{
    if (event->key() != Qt::Key_Left && event->key() != Qt::Key_Right)
        return QWidget::keyPressEvent(event);
    const int step = event->key() == Qt::Key_Left ? -1 : 1;
    if (event->modifiers().testFlag(Qt::ShiftModifier))
        setRange(low_, qMax(low_, high_ + step));
    else
        setRange(qMin(high_, low_ + step), high_);
    emit rangeChanged(low_, high_);
}

void BlendIfSlider::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Up: handle_ = (handle_ + 1) % 4; break;
    case Qt::Key_Down: handle_ = (handle_ + 3) % 4; break;
    case Qt::Key_Left:
    case Qt::Key_Right: {
        std::sort(std::begin(values_), std::end(values_));
        const int step = event->key() == Qt::Key_Left ? -1 : 1;
        values_[handle_] = qBound(handle_ == 0 ? 0 : values_[handle_ - 1],
                                 values_[handle_] + step,
                                 handle_ == 3 ? 255 : values_[handle_ + 1]);
        emit rangeChanged(blackWord(), whiteWord());
        break;
    }
    default: return QWidget::keyPressEvent(event);
    }
    setAccessibleDescription(tr("Handle %1 of 4, value %2").arg(handle_ + 1).arg(values_[handle_]));
    update();
}

void ForegroundBackgroundWidget::keyPressEvent(QKeyEvent* event)
{
    if (!state_)
        return QWidget::keyPressEvent(event);
    switch (event->key()) {
    case Qt::Key_Left: state_->setForegroundActive(true); return;
    case Qt::Key_Right: state_->setForegroundActive(false); return;
    case Qt::Key_Space:
    case Qt::Key_Return: {
        const bool front = state_->foregroundActive();
        state_->openColorPicker(front, this, front ? tr("Foreground Color") : tr("Background Color"));
        emit clicked();
        return;
    }
    default: return QWidget::keyPressEvent(event);
    }
}

void TabSpinner::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return)
        emit cancelRequested();
    else
        QWidget::keyPressEvent(event);
}

// ColorCompare
// ===========================================================================

ColorCompare::ColorCompare(QWidget* parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Restore original color"));
    setFixedSize(60, 52);
    setToolTip(tr("Click the lower swatch to restore the original color"));
}

QSize ColorCompare::sizeHint() const
{
    return QSize(60, 52);
}

void ColorCompare::setCurrentColor(const QColor& color)
{
    m_current = color;
    setAccessibleDescription(tr("Current %1, original %2").arg(m_current.name(), m_original.name()));
    update();
}

void ColorCompare::setOriginalColor(const QColor& color)
{
    m_original = color;
    setAccessibleDescription(tr("Current %1, original %2").arg(m_current.name(), m_original.name()));
    update();
}

void ColorCompare::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const int half = height() / 2;
    p.fillRect(QRect(0, 0, width(), half), m_current);
    p.fillRect(QRect(0, half, width(), height() - half), m_original);

    p.setPen(palette().color(QPalette::WindowText));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void ColorCompare::mousePressEvent(QMouseEvent* event)
{
    if (event->pos().y() >= height() / 2) {
        emit originalClicked();
    }
}

// ===========================================================================

void ColorCompare::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return)
        emit originalClicked();
    else
        QWidget::keyPressEvent(event);
}

} // namespace pictura
