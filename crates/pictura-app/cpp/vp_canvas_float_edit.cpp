#include "vp_canvas.h"

#include <QtCore/QTimer>
#include <QtGui/QMouseEvent>

#include <utility>

#include "api/filters_bridge.h"
#include "filter_workspace_profile.h"

namespace pictura {

void VpCanvas::suspendFloatEdit()
{
    floatEditPending_ = true;
}

bool VpCanvas::deferFloatGesture(Mode mode, const QPointF& point, Qt::KeyboardModifiers mods)
{
    const bool alt = mods & Qt::AltModifier;
    const bool marquee = mode == Mode::Marquee;
    const bool composites = marquee ? vp_marquee_composites_float(point.x(), point.y(), alt)
        : ((mode == Mode::Brush || (mode == Mode::Stamp && !alt && vp_has_stamp_source()))
           && vp_has_float());
    if (!composites) { return false; }
    if (floatGestureRequested && floatGestureRequested(point, mods, marquee)) {
        floatPress_ = FloatPress{mode, point, mods};
    }
    return true;
}

void VpCanvas::completeFloatEdit(bool gestureStarted)
{
    floatEditPending_ = false;
    floatMarqueePending_ = floatPress_ && floatPress_->mode == Mode::Marquee;
    const bool stroke = floatPress_ && floatPress_->mode != Mode::Marquee;
    if (floatPress_) {
        const FloatPress press = *std::exchange(floatPress_, std::nullopt);
        dragMode_ = press.mode;
        if (stroke) {
            gestureStarted = beginToolGesture(press.mode, press.point, press.modifiers);
        }
        if (gestureStarted) {
            drag_ = Drag::Tool;
        }
    }
    refreshAll(!stroke);
    replayingFloatInput_ = true;
    replayFloatInput();
}

void VpCanvas::queueFloatPress(QMouseEvent* event, bool doubleClick)
{
    if (event->button() != Qt::LeftButton || (!floatPress_ && !replayingFloatInput_)
        || acceptsFloatInput()) { return; }
    const Mode mode = floatPress_ ? floatPress_->mode : dragMode_;
    const auto kind = doubleClick && mode == Mode::Marquee ? FloatInput::SelectPlane : FloatInput::Press;
    floatInput_.append(FloatInput{kind, toDocument(event->position()), event->modifiers()});
}

bool VpCanvas::acceptsFloatInput() const
{
    if (!floatInput_.isEmpty()) {
        const auto last = floatInput_.constLast().kind;
        return last == FloatInput::Press || last == FloatInput::Move;
    }
    return floatPress_.has_value() || (replayingFloatInput_ && drag_ == Drag::Tool);
}

void VpCanvas::replayFloatInput()
{
    if (!replayingFloatInput_) { return; }
    if (!floatInput_.isEmpty()) {
        const FloatInput input = floatInput_.takeFirst();
        switch (input.kind) {
        case FloatInput::SelectPlane:
            vp_select_plane(input.point.x(), input.point.y());
            changed();
            break;
        case FloatInput::Press:
            if (deferFloatGesture(dragMode_, input.point, input.modifiers)) {
                if (floatEditPending_) {
                    replayingFloatInput_ = false;
                    return;
                }
            } else {
                if (beginToolGesture(dragMode_, input.point, input.modifiers)) {
                    drag_ = Drag::Tool;
                }
                changed(dragMode_ != Mode::Brush && dragMode_ != Mode::Stamp);
            }
            break;
        case FloatInput::Release:
            if (drag_ == Drag::Tool) { releaseToolGesture(); }
            break;
        case FloatInput::Move:
            if (drag_ == Drag::Tool) {
                moveToolGesture(input.point, input.modifiers.testFlag(Qt::ShiftModifier));
            }
            break;
        }
    }
    if (!floatInput_.isEmpty()) {
        QTimer::singleShot(0, this, [this] { replayFloatInput(); });
        return;
    }
    replayingFloatInput_ = false;
    if (std::exchange(deferredZoomRelease_, false)) {
        restoreTemporaryZoom();
    }
    if (floatInputReplayed) { floatInputReplayed(); }
}

void VpCanvas::moveToolGesture(const QPointF& point, bool shift)
{
    FilterWorkspaceStage profile("vp-tool-drag", static_cast<int>(dragMode_), "tool");
    switch (dragMode_) {
    case Mode::Marquee:
        vp_marquee_drag(point.x(), point.y(), shift);
        break;
    case Mode::Transform:
        vp_transform_drag(point.x(), point.y(), shift);
        break;
    default:
        vp_stroke_drag(point.x(), point.y());
        break;
    }
    profile.finish();
    changed(dragMode_ != Mode::Brush && dragMode_ != Mode::Stamp);
}

void VpCanvas::releaseToolGesture()
{
    FilterWorkspaceStage profile("vp-tool-release", static_cast<int>(dragMode_), "tool");
    vp_gesture_release();
    profile.finish();
    changed(dragMode_ != Mode::Brush && dragMode_ != Mode::Stamp);
    drag_ = Drag::None;
    updateCursor();
}

} // namespace pictura
