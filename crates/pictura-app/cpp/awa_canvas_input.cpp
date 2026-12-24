#include "awa_canvas.h"
#include "icons.h"

#include <QtCore/QLineF>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QMenu>

#include <cmath>
#include <utility>

#include "api/filters_bridge.h"

namespace pictura {
namespace {
constexpr double kConstraintHit = 5.0;
}

void AwaCanvas::requestSelection(const QPointF& pos, Mode mode, bool menu, const QPoint& global)
{
    selectionPress_ = {};
    selectionPress_.mode = mode;
    selectionPress_.widget = pos;
    selectionPress_.display = toDisplay(pos);
    selectionPress_.global = global;
    selectionPress_.menu = menu;
    selectionHit_ = awa_selection_start(selectionPress_.display.x(), selectionPress_.display.y(),
        displayedPreview_, menu ? -1 : selected_, showConstraints_,
        kConstraintHit / zoom_, (kConstraintHit + 1.0) / zoom_);
    inputFailed_ = selectionHit_ == 0;
    update();
}

void AwaCanvas::cancelPolygonSelection()
{
    if (selectionHit_ != 0 && selectionPress_.mode == Mode::Polygon && !selectionPress_.menu) {
        awa_input_cancel(selectionHit_);
        selectionHit_ = 0;
    }
}

bool AwaCanvas::processSelection()
{
    if (selectionHit_ == 0 || drag_ == Drag::Pan) { return false; }
    const int status = awa_selection_status(selectionHit_);
    if (status == 0) { return false; }
    const auto hit = awa_selection_take(selectionHit_);
    const SelectionPress press = selectionPress_;
    selectionHit_ = 0;
    if (status < 0) {
        inputFailed_ = true;
        pendingAccept_ = {};
        polygonClicks_.clear();
        update();
        return false;
    }
    if (hit.size() == 2) {
        polygonClicks_.clear();
        select(hit[0]);
        if (press.menu) {
            auto* menu = constraintMenu(hit[0], this);
            connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
            menu->popup(press.global);
        } else if (hit[1] >= 0) {
            handle_ = hit[1];
            drag_ = press.released ? Drag::None : Drag::Handle;
            if (press.moved || press.released) {
                requestHandleHit(toWidget(press.latestDisplay), press.released);
            }
        }
    } else if (!press.menu && press.mode == Mode::Polygon) {
        select(-1);
        polygonClicks_.prepend({press.widget, press.display});
        processPolygonClicks();
    } else if (!press.menu) {
        select(-1);
        drag_ = press.released ? Drag::None : Drag::Line;
        pressWidget_ = press.widget;
        lineStartPending_ = true;
        lineEndValid_ = false;
        lineQueued_ = press.moved || press.released;
        lineQueuedFinal_ = press.released;
        lineQueuedDisplay_ = press.latestDisplay;
        lineReleaseWidget_ = press.latestWidget;
        lineReleaseModifiers_ = press.modifiers;
        requestLineHit(press.display, true, false);
    }
    if (!hasPendingInput() && pendingAccept_) {
        auto accept = std::move(pendingAccept_);
        pendingAccept_ = {};
        accept();
        return true;
    }
    return false;
}

void AwaCanvas::mousePressEvent(QMouseEvent* event)
{
    setFocus(Qt::MouseFocusReason);
    const QPointF pos = event->position();
    const Mode mode = event->button() == Qt::MiddleButton ? Mode::Hand : effectiveMode();
    if (selectionHit_ != 0 && mode != Mode::Hand && mode != Mode::Zoom) {
        if (event->button() == Qt::LeftButton && mode == Mode::Polygon
            && selectionPress_.mode == Mode::Polygon && !selectionPress_.menu) {
            polygonClicks_.append({pos, toDisplay(pos)});
        }
        return;
    }
    const bool queuedPolygon = event->button() == Qt::LeftButton && mode == Mode::Polygon
        && (polygonHit_ != 0 || !polygonClicks_.isEmpty())
        && dragHit_ == 0 && lineHit_ == 0 && drag_ == Drag::None;
    if ((viewPending_ || previewFailed_ || hasPendingInput() || !awa_workspace_ready())
        && mode != Mode::Hand && mode != Mode::Zoom && !queuedPolygon) {
        return;
    }
    if (event->button() == Qt::RightButton) {
        if (mode == Mode::Zoom) {
            showZoomMenu(event->globalPosition().toPoint());
            return;
        }
        if (showConstraints_) { requestSelection(pos, mode, true, event->globalPosition().toPoint()); }
        return;
    }
    if (mode == Mode::Hand) {
        drag_ = Drag::Pan;
        panButton_ = event->button();
        pressWidget_ = pos;
        panOffset_ = offset_;
        setCursor(pictura::cursor(Qt::ClosedHandCursor));
        return;
    }
    if (event->button() != Qt::LeftButton) {
        return;
    }
    switch (mode) {
    case Mode::Zoom:
        zoomAbout(zoom_ * ((event->modifiers() & Qt::AltModifier) ? 0.5 : 2.0), pos);
        return;
    case Mode::Move: {
        drag_ = Drag::Move;
        pressWidget_ = pos;
        moveStart_.clear();
        for (double v : awa_offset()) {
            moveStart_.append(v);
        }
        return;
    }
    case Mode::Constraint:
    case Mode::Polygon:
    case Mode::Hand:
        break;
    }
    if (corners_.isEmpty() && !queuedPolygon && selected_ >= 0 && selected_ < shapes_.size()
        && !shapes_.at(selected_).polygon) {
        bool overEndpoint = false;
        for (const QPointF& point : shapes_.at(selected_).points) {
            if (QLineF(toWidget(point), pos).length() <= kConstraintHit + 1.0) { overEndpoint = true; break; }
        }
        const int rotation = overEndpoint ? -1 : rotationHandleAt(pos);
        QPointF a;
        QPointF b;
        if (rotation >= 0 && chord(selected_, &a, &b)) {
            drag_ = Drag::Rotate;
            rotateCentre_ = (a + b) / 2.0;
            rotateRadius_ = QLineF(a, b).length() / 2.0;
            rotateTurn_ = rotation == 0 ? M_PI : 0.0;
            return;
        }
    }
    if (corners_.isEmpty() && !queuedPolygon && (showConstraints_ || selected_ >= 0)) {
        requestSelection(pos, mode, false, {});
    } else if (mode == Mode::Polygon) {
        select(-1);
        addCorner(pos);
    } else {
        select(-1);
        drag_ = Drag::Line;
        pressWidget_ = pos;
        lineStartPending_ = true;
        lineQueued_ = false;
        lineEndValid_ = false;
        requestLineHit(toDisplay(pos), true, false);
    }
}

void AwaCanvas::mouseMoveEvent(QMouseEvent* event)
{
    const QPointF pos = event->position();
    hover_ = pos;
    hovering_ = true;
    if (selectionHit_ != 0 && !selectionPress_.menu && drag_ != Drag::Pan
        && (event->buttons() & Qt::LeftButton) && !selectionPress_.released) {
        selectionPress_.moved = true;
        selectionPress_.latestWidget = pos;
        selectionPress_.latestDisplay = toDisplay(pos);
        return;
    }
    if (!viewPending_ && !previewFailed_ && hoverMoved) {
        hoverMoved(toDisplay(pos));
    }
    switch (drag_) {
    case Drag::Pan:
        offset_ = panOffset_ + (pos - pressWidget_);
        viewChanged();
        return;
    case Drag::Line:
        if (lineStartPending_) {
            lineQueued_ = true;
            lineQueuedFinal_ = false;
            lineQueuedDisplay_ = toDisplay(pos);
        } else {
            requestLineHit(toDisplay(pos), false, false);
        }
        update();
        return;
    case Drag::Handle:
        requestHandleHit(pos, false);
        return;
    case Drag::Rotate: {
        const QPointF d = toDisplay(pos) - rotateCentre_;
        if (std::hypot(d.x(), d.y()) > 1e-6) {
            awa_rotate(selected_, std::atan2(d.y(), d.x()) + rotateTurn_, sHeld_);
            refreshAll();
        }
        return;
    }
    case Drag::Move: {
        if (moveStart_.size() == 2) {
            const QPointF d = (pos - pressWidget_) / zoom_;
            awa_set_offset(moveStart_.at(0) + d.x(), moveStart_.at(1) + d.y());
            refreshAll();
        }
        return;
    }
    case Drag::None:
        if (!corners_.isEmpty() && !viewPending_ && !previewFailed_ && polygonHit_ == 0 && polygonClicks_.isEmpty()) {
            const QPointF display = toDisplay(pos);
            hoverLayerValid_ = false;
            hoverHit_ = awa_hit_start(display.x(), display.y(), displayedPreview_);
            update();
        }
        return;
    }
}

void AwaCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (drag_ == Drag::Pan && event->button() == panButton_) {
        drag_ = Drag::None;
        panButton_ = Qt::NoButton;
        updateCursor();
        return;
    }
    if (selectionHit_ != 0 && !selectionPress_.menu && event->button() == Qt::LeftButton) {
        if (!selectionPress_.released) {
            selectionPress_.released = true;
            selectionPress_.latestWidget = event->position();
            selectionPress_.latestDisplay = toDisplay(event->position());
            selectionPress_.modifiers = event->modifiers();
        }
        return;
    }
    if (drag_ == Drag::Pan) { return; }
    const Drag drag = drag_;
    drag_ = Drag::None;
    if (drag == Drag::Rotate) {
        update();
        if (pendingAccept_) {
            auto accept = std::move(pendingAccept_);
            pendingAccept_ = {};
            accept();
            return;
        }
    }
    if (drag == Drag::Handle) {
        requestHandleHit(event->position(), true);
    }
    if (drag == Drag::Line) {
        lineReleaseWidget_ = event->position();
        lineReleaseModifiers_ = event->modifiers();
        if (lineStartPending_) {
            lineQueued_ = true;
            lineQueuedFinal_ = true;
            lineQueuedDisplay_ = toDisplay(event->position());
        } else {
            requestLineHit(toDisplay(event->position()), false, true);
        }
        update();
    }
    updateCursor();
}

void AwaCanvas::wheelEvent(QWheelEvent* event)
{
    const QPoint delta = event->angleDelta();
    if (event->modifiers() & Qt::ControlModifier) {
        zoomAbout(zoom_ * (delta.y() > 0 ? 1.25 : 0.8), event->position());
    } else {
        const bool sideways = event->modifiers() & Qt::ShiftModifier;
        offset_ += sideways ? QPointF(delta.y() / 2.0, 0) : QPointF(delta.x() / 2.0, delta.y() / 2.0);
        viewChanged();
    }
    event->accept();
}

void AwaCanvas::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Space:
        if (!event->isAutoRepeat()) {
            spaceHeld_ = true;
            updateCursor();
        }
        return;
    case Qt::Key_S:
        if (!event->isAutoRepeat()) { sHeld_ = true; }
        return;
    case Qt::Key_Delete:
    case Qt::Key_Backspace:
        if (selected_ >= 0) {
            awa_input_cancel(selectionHit_);
            awa_input_cancel(dragHit_);
            selectionHit_ = 0;
            pendingHandle_ = false;
            dragHit_ = 0;
            inputFailed_ = false;
            pendingAccept_ = {};
            drag_ = Drag::None;
            awa_remove(selected_);
            selected_ = -1;
            refreshAll();
        }
        return;
    case Qt::Key_E:
        if (!corners_.isEmpty()) {
            removeLastCorner();
            return;
        }
        break;
    case Qt::Key_Escape:
        if (!corners_.isEmpty() || polygonHit_ != 0 || !polygonClicks_.isEmpty()
            || (selectionHit_ != 0 && selectionPress_.mode == Mode::Polygon && !selectionPress_.menu)) {
            auto accept = std::move(pendingAccept_);
            pendingAccept_ = {};
            cancelPolygon();
            if (accept) { accept(); }
            return;
        }
        break;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void AwaCanvas::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = false;
        updateCursor();
        return;
    }
    if (event->key() == Qt::Key_S && !event->isAutoRepeat()) {
        sHeld_ = false;
        return;
    }
    QWidget::keyReleaseEvent(event);
}

} // namespace pictura
