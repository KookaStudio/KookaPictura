#include "vp_canvas.h"

#include <QtCore/QTimer>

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
    if (floatPress_) {
        const FloatPress press = *std::exchange(floatPress_, std::nullopt);
        if (press.mode != Mode::Marquee) {
            gestureStarted = beginToolGesture(press.mode, press.point, press.modifiers);
        }
        if (gestureStarted) {
            drag_ = Drag::Tool;
            dragMode_ = press.mode;
        }
    }
    refreshAll();
    replayingFloatInput_ = true;
    replayFloatInput();
}

void VpCanvas::replayFloatInput()
{
    if (!replayingFloatInput_) { return; }
    if (floatInput_.isEmpty()) {
        replayingFloatInput_ = false;
        if (floatInputReplayed) { floatInputReplayed(); }
        return;
    }
    const FloatInput input = floatInput_.takeFirst();
    if (drag_ == Drag::Tool) {
        if (input.released) {
            releaseToolGesture();
        } else {
            moveToolGesture(input.point, input.shift);
        }
    }
    QTimer::singleShot(0, this, [this] { replayFloatInput(); });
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
