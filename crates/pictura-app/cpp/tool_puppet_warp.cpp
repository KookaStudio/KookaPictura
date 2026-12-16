#include "tools.h"

#include "api/transform_bridge.h"
#include "image_view.h"
#include "puppet_warp_editor.h"
#include "tool_handler.h"

#include <QtCore/QScopedValueRollback>

namespace pictura {

PuppetWarpEditor* ToolController::puppetWarpEditor()
{
    if (!puppetWarp_) {
        puppetWarp_ = new PuppetWarpEditor(this);
    }
    return puppetWarp_;
}

bool ToolController::puppetWarpActive() const
{
    return puppetWarp_ && puppetWarp_->active();
}

bool ToolController::beginPuppetWarp()
{
    PictureView* target = view();
    if (!target || !canvas_ || target != boundView_ || transformPending()
        || canvasBrush_ || canvasSampler_ || temporarySampling_ || !puppet_warp_available(*target)
        || !resolvePendingCrop()) {
        return false;
    }
    if (target != view() || target != boundView_ || !canvas_
        || !puppetWarpEditor()->begin(target, canvas_)) {
        return false;
    }
    if (transformControlsSession() && target->transform_session_active()) {
        target->cancel_transform();
        canvas_->clearTransformPreview();
    }
    clearControlsBox();
    cancelSingleLineMarquee();
    if (ToolHandler* handler = registry_.forTool(active_)) {
        handler->onDeactivate(*this);
    }
    canvas_->clearBrushOutline();
    canvas_->clearSamplingRing();
    canvas_->setPanEnabled(false);
    canvas_->setFocus();
    refreshCursor();
    emit transformChanged();
    return true;
}

bool ToolController::commitPuppetWarp()
{
    if (!puppetWarpActive() || puppetWarpCommitting_) {
        return false;
    }
    refreshPuppetWarpBinding();
    if (!puppetWarpActive()) {
        return false;
    }
    // Creating the history entry can refresh the canvas synchronously.
    const QScopedValueRollback committing(puppetWarpCommitting_, true);
    if (!puppetWarp_->commit()) {
        return false;
    }
    const QString params = puppetWarp_->changed() ? puppetWarp_->recorded() : QString();
    if (!params.isEmpty()) {
        emit puppetWarpCommitted(params);
    }
    cancelPuppetWarp();
    return true;
}

bool ToolController::discardPuppetWarp()
{
    if (!puppetWarpActive()) {
        return false;
    }
    puppetWarp_->end();
    emit puppetWarpEnded();
    return true;
}

bool ToolController::seedPuppetWarp(const QString& params)
{
    return puppetWarpActive() && puppetWarp_->seed(params);
}

void ToolController::cancelPuppetWarp()
{
    if (discardPuppetWarp()) {
        applyToolPolicy();
        emit transformChanged();
    }
}

void ToolController::refreshPuppetWarpBinding()
{
    if (puppetWarpActive() && !puppetWarpCommitting_
        && (boundView_ != view() || !puppetWarp_->current())) {
        cancelPuppetWarp();
    }
}

} // namespace pictura
