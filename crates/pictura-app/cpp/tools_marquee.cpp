// Marquee/lasso geometry and overlay helpers for ToolController. Split from
// tools.cpp to keep each translation unit under the size cap.

#include "tools.h"

#include "icons.h"
#include "image_view.h"
#include "native_window_macos.h"
#include "selection_geometry.h"

#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtGui/QCursor>
#include <QtGui/QGuiApplication>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <cmath>

namespace pictura {

bool activePixelLocked(PictureView* view)
{
    if (!view) {
        return false;
    }
    return (layer_lock_path(*view, view->active_layer_path()) & 0x02) != 0;
}

bool ToolController::temporaryEyedropperOwnsPointer(Qt::KeyboardModifiers mods) const
{
    return temporarySampling_ || (canvas_ && temporaryEyedropperTool()
        && mods.testFlag(Qt::AltModifier) && !dragging_ && !canvasBrush_ && !canvasSampler_
        && !canvas_->spacePanForTest() && !transformSessionActive() && !sliceEditingBlocked());
}

bool ToolController::cloneSamplingOwnsPointer(Qt::KeyboardModifiers mods) const
{
    return mods.testFlag(Qt::AltModifier) && !dragging_
        && (active_ == ToolId::CloneStamp
            || (active_ == ToolId::HealingBrush
                && optionsFor<HealingGroup>(ToolId::HealingBrush)->get().source == 0));
}

void ToolController::refreshCursor()
{
    refreshCursor(QGuiApplication::queryKeyboardModifiers());
}

void ToolController::refreshCursor(Qt::KeyboardModifiers mods)
{
    if (!canvas_) {
        return;
    }
    if (!canvasSampler_) {
        native_window::resetCursor();
    }
    if (brushSizeHudActive()) {
        return canvas_->setCursor(Qt::BlankCursor);
    }
    // A held Space owns the cursor: the transient hand override must win over
    // every tool, hover, and sampler update until it is released.
    if (canvas_->spacePanForTest()) {
        return canvas_->setCursor(pictura::cursor(canvas_->isPanning() ? Qt::ClosedHandCursor : Qt::OpenHandCursor));
    }
    if (puppetWarpActive() || canvasBrush_) {
        return canvas_->setCursor(pictura::cursor(Qt::CrossCursor));
    }
    if (canvasSampler_) {
        const ToolInfo& info = toolInfo(ToolId::Eyedropper);
        const QCursor c = cursor(toolCursorId(ToolId::Eyedropper, Qt::NoModifier), info.hotspotX,
                                 info.hotspotY);
        canvas_->setCursor(c.pixmap().isNull() ? pictura::cursor(info.cursor) : c);
        native_window::applyCursor(canvas_);
        return;
    }
    PictureView* hoverView = view();
    if (hoverView && quick_mask_active(*hoverView)
        && (isBrushTool(active_) || active_ == ToolId::PaintBucket || active_ == ToolId::Gradient)
        && layer_selection_anchor(*hoverView).isEmpty()) {
        return canvas_->setCursor(pictura::cursor(Qt::ForbiddenCursor));
    }
    const bool ctrlPreview = isSelectionTool(active_) && hoverView
        && mods.testFlag(Qt::ControlModifier) && hoverView->has_selection();
    // An in-progress combine drag keeps the cursor captured at press for the
    // whole gesture, even after the live modifier is released.
    if (isSelectionTool(active_) && dragging_ && !movingSelection_) {
        const ToolInfo& info = toolInfo(active_);
        const QCursor c = cursor(dragCursorId(), info.hotspotX, info.hotspotY);
        if (!c.pixmap().isNull()) {
            return canvas_->setCursor(c);
        }
    }
    // A combine modifier (Shift/Alt) hands the cursor back to the tool's
    // add/remove assets; hovering without a drag still offers move-selection.
    if (hoverCursorId(active_, mods, movingSelection_ || cursorOverSelection_, ctrlPreview)
        == QStringLiteral("cursor.moveSelection")) {
        const QCursor c = cursor(QStringLiteral("cursor.moveSelection"), 2, 2);
        if (!c.pixmap().isNull()) {
            return canvas_->setCursor(c);
        }
    }
    if (isBrushTool(active_)) {
        // The transient Alt eyedropper wins over the blank paint cursor and the
        // invisible/locked refusal (tool-framework cursor precedence).
        if (cloneSamplingOwnsPointer(mods)) {
            return canvas_->setCursor(pictura::cursor(Qt::CrossCursor));
        }
        if (temporaryEyedropperOwnsPointer(mods)) {
            const ToolInfo& info = toolInfo(ToolId::Eyedropper);
            const QCursor c =
                cursor(toolCursorId(ToolId::Eyedropper, mods), info.hotspotX, info.hotspotY);
            return canvas_->setCursor(c.pixmap().isNull() ? pictura::cursor(info.cursor) : c);
        }
        if (hoverView
            && (activePixelLocked(hoverView) || !hoverView->active_layer_visible())) {
            return canvas_->setCursor(pictura::cursor(Qt::ForbiddenCursor));
        }
        // The drawn brush-size ring is the pointer affordance; hide the OS
        // cursor rather than scaling a pixmap with the brush.
        return canvas_->setCursor(Qt::BlankCursor);
    }
    // A handler that owns a pointer-driven cursor (Crop) reports the state
    // cursor for the live pointer; otherwise the tool's static cursor is used.
    if (ToolHandler* h = registry_.forTool(active_)) {
        const QPoint local = canvas_->mapFromGlobal(QCursor::pos());
        QCursor hover;
        if (h->hoverCursor(*this, canvas_->widgetToImage(QPointF(local)), mods, hover)) {
            return canvas_->setCursor(hover);
        }
    }
    const ToolInfo& info = toolInfo(active_);
    ToolHandler* h = registry_.forTool(active_);
    cursorVariant_ = h ? h->cursorVariant() : QString();
    const QCursor toolCursor =
        cursor(toolCursorId(active_, mods) + cursorVariant_, info.hotspotX, info.hotspotY);
    canvas_->setCursor(toolCursor.pixmap().isNull() ? pictura::cursor(info.cursor) : toolCursor);
}

namespace {

// The synthetic modifier set that selects a combine mode's cursor asset, so a
// locked drag mode can reuse `toolCursorId` while live keys are ignored.
Qt::KeyboardModifiers modsForSelectionMode(SelectionMode mode)
{
    switch (mode) {
    case SelectionMode::Add:
        return Qt::ShiftModifier;
    case SelectionMode::Subtract:
        return Qt::AltModifier;
    case SelectionMode::Intersect:
        return Qt::ShiftModifier | Qt::AltModifier;
    case SelectionMode::New:
        break;
    }
    return Qt::NoModifier;
}

} // namespace

QString ToolController::hoverCursorId(ToolId id, Qt::KeyboardModifiers mods, bool overSelection,
                                      bool ctrlPreview)
{
    if (isSelectionTool(id) && !mods.testFlag(Qt::ShiftModifier)
        && !mods.testFlag(Qt::AltModifier) && (overSelection || ctrlPreview)) {
        return QStringLiteral("cursor.moveSelection");
    }
    return toolCursorId(id, mods);
}

QString ToolController::dragCursorId() const
{
    return toolCursorId(active_, modsForSelectionMode(dragMode_));
}

QString ToolController::cursorIdForModifiersForTest(ToolId id, int mods) const
{
    return toolCursorId(id, Qt::KeyboardModifiers(mods));
}

SelectionMode ToolController::selectionModeForModifiers(SelectionMode base,
                                                        Qt::KeyboardModifiers mods,
                                                        bool hasExistingSelection)
{
    const bool shift = mods.testFlag(Qt::ShiftModifier);
    const bool alt = mods.testFlag(Qt::AltModifier);
    if (!shift && !alt) {
        return base;
    }
    if (!hasExistingSelection) {
        return SelectionMode::New;
    }
    if (shift && alt) {
        return SelectionMode::Intersect;
    }
    if (shift) {
        return SelectionMode::Add;
    }
    return SelectionMode::Subtract;
}

QRect ToolController::marqueeRectForTest(const QPointF& a, const QPointF& b, int mods,
                                         bool mirror) const
{
    const SelectionOptions* selection = optionsFor<SelectionOptions>(ToolId::Marquee);
    return marqueeDragRect(a, b, Qt::KeyboardModifiers(mods), mirror, selection->marqueeStyle(),
                           selection->fixedRatioWidth(), selection->fixedRatioHeight(),
                           selection->fixedSizeWidth(), selection->fixedSizeHeight());
}

void ToolController::setCanvasBrush(CanvasBrushHandler handler)
{
    canvasBrush_ = std::move(handler);
    canvasBrushDragging_ = false;
    if (!canvas_) {
        return;
    }
    if (canvasBrush_) {
        // The Hand tool would otherwise pan instead of letting the brush stroke.
        canvas_->setPanEnabled(false);
        canvas_->setCursor(pictura::cursor(Qt::CrossCursor));
        return;
    }
    canvas_->clearBrushOutline();
    applyToolPolicy();
    refreshCursor();
}

void ToolController::updateBrushOutline(const QPointF& imagePos)
{
    if (!canvas_) {
        return;
    }
    if (transformSessionActive() || puppetWarpActive() || !isBrushTool(active_)
        || temporaryEyedropperOwnsPointer(outlineModifiers_)
        || cloneSamplingOwnsPointer(outlineModifiers_)) {
        canvas_->clearBrushOutline();
        return;
    }
    if (active_ == ToolId::Eraser && eraserBlockMode()) {
        // The Block's cursor is a square of the size the block erases.
        canvas_->setBlockOutline(eraser_block_side_doc_px(canvas_->zoom()), imagePos);
        return;
    }
    canvas_->setBrushOutline(paint_->size(), imagePos, active_ == ToolId::BackgroundEraser);
}

void ToolController::refreshBrushOutline()
{
    if (!canvas_ || !isBrushTool(active_)) {
        return;
    }
    if (outlinePointerInside_) {
        updateBrushOutline(canvas_->widgetToImage(outlinePointerWidgetPos_));
        return;
    }
    if (brushPickerOpen_) {
        updateBrushOutline(brushPreviewImagePos());
        return;
    }
    canvas_->clearBrushOutline();
}

QPointF ToolController::brushPreviewImagePos() const
{
    if (lastHoverValid_) {
        return lastHoverImagePos_;
    }
    return canvas_->widgetToImage(canvas_->rect().center());
}

void ToolController::setBrushPickerOpen(bool open)
{
    if (brushPickerOpen_ == open) {
        return;
    }
    brushPickerOpen_ = open;
    if (open) {
        refreshBrushOutline();
    } else if (canvas_) {
        canvas_->clearBrushOutline();
    }
}

bool ToolController::eraserBlockMode() const
{
    const EraserGroup* group = optionsFor<EraserGroup>(ToolId::Eraser);
    if (!group || group->get().mode != 2) {
        return false;
    }
    // A mask erase paints the mask's coverage with the brush tip, so the
    // Block's square is not in effect there and the ring stays a circle.
    PictureView* v = view();
    return !v || mask_edit_target_get(*v).isEmpty();
}

} // namespace pictura
