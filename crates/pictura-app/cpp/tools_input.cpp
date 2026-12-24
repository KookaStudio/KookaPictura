#include "tools.h"

#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"
#include "image_view.h"
#include "puppet_warp_editor.h"
#include "tool_handler.h"

#include <QtCore/QScopeGuard>
#include <QtGui/QGuiApplication>

#include <algorithm>
#include <cmath>

namespace pictura {

void ToolController::setPressure(double pressure)
{
    pressure_ = std::clamp(pressure, 0.0, 1.0);
}

void ToolController::setPointerPose(double tiltX, double tiltY, double rotation, double wheel)
{
    tiltX_ = std::clamp(tiltX, -90.0, 90.0);
    tiltY_ = std::clamp(tiltY, -90.0, 90.0);
    rotation_ = std::fmod(rotation, 360.0);
    if (rotation_ < 0.0) {
        rotation_ += 360.0;
    }
    wheel_ = std::clamp(wheel, 0.0, 1.0);
}

void ToolController::bindCanvas(ImageView* canvas)
{
    // A deactivating tool's commit refreshes the frame, which binds again
    // (#1980). The outer call carries the newer intent; replaying the nested
    // one could rebind a canvas that is being destroyed.
    if (unbinding_) {
        return;
    }
    // A document switch or mode conversion can make the active tool
    // unavailable; Move is always allowed.
    if (!toolAllowedForDocument(active_, view())) {
        setActiveTool(ToolId::Move);
    }
    if (PictureView* v = view()) {
        path_set_selection_focus(*v, active_ == ToolId::PathSelection || active_ == ToolId::DirectSelection);
    }
    if (canvas_ == canvas) {
        if (boundView_ != view()) {
            cancelHudColorPicker();
        }
        refreshPuppetWarpBinding();
        boundView_ = view();
        if (puppetWarpActive()) {
            return;
        }
        // The canvas pointer is unchanged, but the active layer's visibility or
        // identity may have changed under it; re-assert the cursor without
        // waiting for the next mouse move.
        if (!transformSessionActive()) {
            refreshCursor();
        }
        if (ToolHandler* h = registry_.forTool(active_)) {
            h->onDocumentRefreshed(*this);
        }
        refreshAnnotations();
        refreshCloneOverlay();
        // Every refresh reaches here: keep the Move tool's controls box on the
        // active layer (or rebuild it after a content change).
        syncTransformControls();
        return;
    }
    unbindCanvas();
    canvas_ = canvas;
    boundView_ = view();
    // The current note belongs to the previous document.
    setCurrentNote(-1);
    if (!canvas_) {
        return;
    }
    bindHudColorPicker();
    connect(canvas_, &ImageView::mousePressed, this, &ToolController::handlePressed);
    connect(canvas_, &ImageView::mouseDoubleClicked, this, [this](const QPointF& pos, int mods, bool* handled) {
        if (puppetWarpActive()) {
            *handled = true;
            return;
        }
        if (ToolHandler* h = registry_.forTool(active_); h && !sliceEditingBlocked()) {
            *handled = h->onDoubleClick(*this, pos, Qt::KeyboardModifiers(mods));
        }
    });
    tabletPressureAvailable_ = false;
    tabletWheelAvailable_ = false;
    pressure_ = 1.0;
    eraserWheel_ = 1.0;
    connect(canvas_, &ImageView::pointerPressure, this, &ToolController::setPressure);
    connect(canvas_, &ImageView::pointerTabletSizeInputsAvailable, this,
            [this](bool pressure, bool wheel) {
        if (tabletPressureAvailable_ != pressure || tabletWheelAvailable_ != wheel) {
            tabletPressureAvailable_ = pressure;
            tabletWheelAvailable_ = wheel;
            emit tabletSizeInputChanged();
        }
    });
    connect(canvas_, &ImageView::pointerPose, this, &ToolController::setPointerPose);
    connect(canvas_, &ImageView::pointerEraserWheel, this, [this](double wheel) { eraserWheel_ = wheel; });
    connect(canvas_, &ImageView::pointerModifiersChanged, this, [this](int modifiers) {
        const auto mods = Qt::KeyboardModifiers(modifiers);
        if (outlineModifiers_ != mods) {
            outlineModifiers_ = mods;
            refreshCursor(mods);
        }
    });
    connect(canvas_, &ImageView::mouseMoved, this, &ToolController::handleMoved);
    connect(canvas_, &ImageView::modifierKeyChanged, this, &ToolController::handleModifiers);
    connect(canvas_, &ImageView::mouseReleased, this, &ToolController::handleReleased);
    connect(canvas_, &ImageView::pointerGestureFocusLost, this, &ToolController::cancelSingleLineMarquee);
    connect(canvas_, &ImageView::pointerGestureFocusLost, this, [this] {
        if (temporarySampling_) {
            temporarySampling_ = false;
            registry_.forTool(ToolId::Eyedropper)->onSessionCancelled(*this);
            ignoreReleaseUntilPress();
        }
        outlinePointerInside_ = false;
        outlineModifiers_ = Qt::NoModifier;
        clonePointerValid_ = false;
        clearCloneOverlaySource();
        if (canvas_) canvas_->clearBrushOutline();
        refreshCursor(outlineModifiers_);
    });
    connect(canvas_, &ImageView::mouseLeft, this, [this] { outlinePointerInside_ = false; });
    // The canvas clears its outline on leave before this runs; a pinned picker
    // preview re-asserts it at the retained position.
    connect(canvas_, &ImageView::mouseLeft, this, [this] {
        if (brushPickerOpen_) {
            refreshBrushOutline();
        }
    });
    connect(canvas_, &ImageView::pointerGestureFocusLost, this, [this]() {
        if (puppetWarpActive()) {
            puppetWarp_->focusLost();
        }
    });
    connect(canvas_, &ImageView::mouseMoved, this, [this](const QPointF& p) {
        clonePointer_ = p; clonePointerValid_ = true; refreshCloneOverlay();
    });
    connect(canvas_, &ImageView::mousePressed, this, [this](const QPointF& p, int, int) {
        clonePointer_ = p; clonePointerValid_ = true; refreshCloneOverlay();
    });
    connect(canvas_, &ImageView::mouseReleased, this, [this](const QPointF& p) {
        // A release after leave or deactivation must not revive the donor.
        if (!clonePointerValid_) return;
        clonePointer_ = p;
        refreshCloneOverlay();
    });
    connect(canvas_, &ImageView::panFeedbackChanged, this, [this](std::optional<QPointF> pos) {
        if (active_ != ToolId::CloneStamp && active_ != ToolId::HealingBrush) return;
        if (pos && clonePointerValid_) {
            outlinePointerWidgetPos_ = *pos;
            outlinePointerInside_ = canvas_->rect().contains(pos->toPoint());
            clonePointerValid_ = outlinePointerInside_;
        }
        if (!canvas_->panHidesBrush() && clonePointerValid_) {
            clonePointer_ = canvas_->widgetToImage(outlinePointerWidgetPos_);
            refreshBrushOutline();
            refreshCursor(outlineModifiers_);
        }
        refreshCloneOverlay();
    });
    connect(canvas_, &ImageView::mouseLeft, this, [this] {
        clonePointerValid_ = false; refreshCloneOverlay();
    });
    connect(canvas_, &ImageView::viewChanged, this, [this] {
        if (clonePointerValid_ && outlinePointerInside_) {
            clonePointer_ = canvas_->widgetToImage(outlinePointerWidgetPos_);
        }
        refreshCloneOverlay();
    });
    connect(canvas_, &ImageView::transformCommitRequested, this,
            &ToolController::commitFreeTransform);
    connect(canvas_, &ImageView::transformCancelRequested, this,
            &ToolController::cancelFreeTransform);
    // The Eraser's Block cursor is sized in document pixels, so a zoom change
    // resizes it.
    connect(canvas_, &ImageView::viewChanged, this, [this] { refreshBrushOutline(); });
    applyToolPolicy();
    if (ToolHandler* h = registry_.forTool(active_)) {
        h->onDocumentRefreshed(*this);
    }
    refreshAnnotations();
}

bool ToolController::applyBrushShortcut(int key, quint32 nativeScanCode, bool shift)
{
    PictureView* v = view();
    if (!v) {
        return false;
    }
    if (active_ == ToolId::MagneticLasso) {
        // `[` / `]` step the detection width by 1 px (Shift has no meaning here).
        const int step = v->brush_shortcut_delta(key, nativeScanCode, false, true);
        if (step == 0) {
            return false;
        }
        selection_->setMagneticWidth(selection_->magneticWidth() + (step > 0 ? 1 : -1));
        return true;
    }
    if (active_ == ToolId::FreeformPen && pen_->get().magnetic) {
        const int step = v->brush_shortcut_delta(key, nativeScanCode, false, true);
        if (step == 0) {
            return false;
        }
        PenOptions options = pen_->get();
        options.magneticWidth = std::clamp(options.magneticWidth + (step > 0 ? 1 : -1), 1, 256);
        pen_->set(options);
        return true;
    }
    const bool paint = isBrushTool(active_);
    const int delta = v->brush_shortcut_delta(key, nativeScanCode, shift, paint);
    if (delta == 0) {
        return false;
    }
    // Magnitude 1 is a diameter step, magnitude 5 a hardness step.
    if (std::abs(delta) >= 5) {
        adjustBrushHardness(delta);
    } else {
        adjustBrushSize(delta);
    }
    return true;
}

void ToolController::refreshModifierCursor(Qt::KeyboardModifiers mods)
{
    // Alt may reach the frame directly or bubble up after a canvas key event.
    if (cloneSamplingOwnsPointer(mods) != cloneSamplingOwnsPointer(outlineModifiers_)) {
        outlineModifiers_ = mods;
        refreshBrushOutline();
        refreshCloneOverlay();
    }
    refreshCursor(mods);
}

void ToolController::handleModifiers(int modifiers)
{
    emit modifiersChanged(modifiers);
    const auto mods = Qt::KeyboardModifiers(modifiers);
    if (puppetWarpActive()) {
        outlineModifiers_ = mods;
        puppetWarp_->modifiers(outlineModifiers_);
        return;
    }
    refreshModifierCursor(mods);
    outlineModifiers_ = mods;
    if (outlinePointerInside_ && canvas_) updateBrushOutline(canvas_->widgetToImage(outlinePointerWidgetPos_));
    if (transformSessionActive()) {
        PictureView* v = view();
        if (v && canvas_ && v->transform_drag_handle() >= 0) {
            dragTransform(*v, transformDragPos_, outlineModifiers_);
        }
        return;
    }
    if (canvasBrush_ || canvasSampler_ || movingSelection_) {
        return;
    }
    if (ToolHandler* h = registry_.forTool(active_)) {
        h->onModifiers(*this, Qt::KeyboardModifiers(modifiers));
    }
}

void ToolController::handleReleased(const QPointF& imagePos)
{
    // Every release path ends the gesture readout, after the handler's own.
    const auto endGesture = qScopeGuard([this] { setGestureReadout({}); });
    if (puppetWarpActive()) {
        if (canvas_ && !canvas_->nonLeftReleaseWhileLeftHeld()) {
            puppetWarp_->release(imagePos);
        }
        return;
    }
    if (ignoreRelease_ || ignoreSingleLineRelease()) {
        return;
    }
    if (temporarySampling_) {
        if (canvas_ && canvas_->nonLeftReleaseWhileLeftHeld()) {
            refreshCursor(outlineModifiers_);
            return;
        }
        if (canvas_) {
            outlinePointerWidgetPos_ = canvas_->imageToWidget(imagePos);
            outlinePointerInside_ = canvas_->rect().contains(outlinePointerWidgetPos_.toPoint());
        }
        temporarySampling_ = false;
        registry_.forTool(ToolId::Eyedropper)->onRelease(*this, imagePos, Qt::NoModifier);
        refreshCursor(outlineModifiers_);
        refreshBrushOutline();
        return;
    }
    if (canvasBrush_) {
        canvasBrushDragging_ = false;
        canvasBrush_(CanvasBrushPhase::Release, imagePos,
                     QGuiApplication::queryKeyboardModifiers());
        return;
    }
    if (canvasSampler_) {
        canvasSampling_ = false;
        return;
    }
    if (transformSessionActive()) {
        PictureView* v = view();
        if (v && v->transform_drag_handle() >= 0) {
            transformSnap_ = false;
            v->transform_release();
            if (canvas_) {
                canvas_->clearSmartGuides();
                canvas_->clearDragSizeHint();
                // The released anchor's handles go back to near-pointer.
                if (transform_warp_active(*v)) {
                    canvas_->setTransformWarp(transform_api::warpOverlay(*v));
                }
            }
            if (transformControlsSession()) {
                if (transform_is_identity(*v)) {
                    // A press/release (or a drag that returned to the start)
                    // changed nothing: drop the session and restore the box.
                    cancelFreeTransform();
                } else {
                    promoteControlsTransform(*v);
                }
            }
        }
        return;
    }
    if (guideDrag_ >= 0) {
        releaseGuide(imagePos);
        return;
    }
    if (movingSelection_) {
        dragging_ = false;
        releaseSelectionMove(imagePos);
        return;
    }
    if (ToolHandler* h = registry_.forTool(active_); h && !sliceEditingBlocked()) {
        h->onRelease(*this, imagePos, QGuiApplication::queryKeyboardModifiers());
        if (active_ == ToolId::PathSelection || active_ == ToolId::DirectSelection) {
            emit pathTransformContextChanged();
        }
        if (h->pointerCursor() || h->cursorVariant() != cursorVariant_) {
            refreshCursor();
        }
    }
    // A suspended controls box (an inside/outside Move drag) returns here, even
    // when the drag changed nothing.
    syncTransformControls();
}

} // namespace pictura
