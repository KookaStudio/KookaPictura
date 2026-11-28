// While a transform is pending (a modal Free Transform, Transform submenu, or
// Warp session not yet committed), Photoshop refuses document edits and asks
// before a tool switch or a layer change drops the transform (#750, #853,
// #905): the Layer, Image, and Filter menus, the Edit pixel commands, and the
// Layers panel's editing controls are locked, while its layer list stays
// selectable and asks "Apply the transformation?" before the active layer
// moves. The Move tool's controls box is not a transform while idle or mid
// gesture; a released changed gesture becomes pending and locks like the rest.

#include "frame_includes.h"
#include "api/transform_bridge.h"
#include "panels/layers_panel.h"

namespace pictura {

namespace {

bool locksDocumentEdit(const CommandSpec& spec)
{
    if (spec.path.isEmpty()) {
        return false;
    }
    const QString& top = spec.path.first();
    if (top == QLatin1String("Layer") || top == QLatin1String("Image")
        || top == QLatin1String("Filter")) {
        return true;
    }
    if (top == QLatin1String("Type")) {
        const QString group = spec.path.value(1);
        return group == QLatin1String("Anti-Alias") || group == QLatin1String("Orientation")
            || group == QLatin1String("OpenType")
            || spec.id == QLatin1String(command_ids::TypeCreateWorkPath)
            || spec.id == QLatin1String(command_ids::TypeConvertToShape)
            || spec.id == QLatin1String(command_ids::TypeConvertToParagraphText)
            || spec.id == QLatin1String(command_ids::TypeConvertToPointText)
            || spec.id == QLatin1String(command_ids::TypeRasterizeTypeLayer)
            || spec.id == QLatin1String(command_ids::TypeUpdateAllTextLayers)
            || spec.id == QLatin1String(command_ids::TypeReplaceAllMissingFonts)
            || spec.id == QLatin1String(command_ids::TypePasteLoremIpsum)
            || spec.id == QLatin1String(command_ids::TypeWarpText)
            || spec.id == QLatin1String("type.load.default.type.styles");
    }
    return spec.id == QLatin1String(command_ids::EditAssignProfile)
        || spec.id == QLatin1String(command_ids::EditConvertProfile)
        || spec.id == QLatin1String(command_ids::EditCut)
        || spec.id == QLatin1String(command_ids::EditPaste)
        || spec.id == QLatin1String(command_ids::EditPasteInPlace)
        || spec.id == QLatin1String(command_ids::EditPasteInto)
        || spec.id == QLatin1String(command_ids::EditPasteOutside)
        || spec.id == QLatin1String(command_ids::EditClear)
        || spec.id == QLatin1String(command_ids::EditFill)
        || spec.id == QLatin1String(command_ids::EditStroke)
        || spec.id == QLatin1String(command_ids::EditFindAndReplaceText);
}

} // namespace

void PicturaMainWindow::installTransformLock()
{
    if (!tools_ || !commandRegistry()) {
        return;
    }
    commandRegistry()->setBlockedProvider([this](const CommandSpec& spec) {
        if ((spec.id == QLatin1String("edit.puppet.warp")
             || spec.id == QLatin1String("edit.content.aware.scale"))
            && tools_ && tools_->pathTransformContext() != ToolController::PathTransformContext::None) {
            return true;
        }
        if (!transformLocked_) {
            return false;
        }
        if (locksDocumentEdit(spec)) {
            return true;
        }
        if (PictureView* view = activeView(); view && content_aware_active(*view)) {
            if ((!spec.path.isEmpty() && spec.path.first() == QLatin1String("Select"))
                || spec.id == QLatin1String("edit.undo") || spec.id == QLatin1String("edit.redo")) {
                return true;
            }
        }
        if (tools_ && tools_->puppetWarpActive()) {
            return spec.path.value(0) == QLatin1String("Select")
                || (spec.path.value(0) == QLatin1String("Edit")
                    && spec.path.value(1) == QLatin1String("Transform"))
                || spec.id == QLatin1String(command_ids::FilePlace)
                || spec.id == QLatin1String("edit.content.aware.scale")
                || spec.id == QLatin1String(command_ids::EditFreeTransform)
                || spec.id == QLatin1String(command_ids::EditUndo)
                || spec.id == QLatin1String(command_ids::EditRedo)
                || spec.id == QLatin1String(command_ids::EditStepBackward)
                || spec.id == QLatin1String(command_ids::EditStepForward)
                || spec.id == QLatin1String(command_ids::EditFade)
                || spec.id == QLatin1String(command_ids::EditPurgeUndo)
                || spec.id == QLatin1String(command_ids::EditPurgeHistories)
                || spec.id == QLatin1String(command_ids::EditPurgeAll);
        }
        // A pending selection-border transform owns the mask: nothing in the
        // Select menu may rewrite it under the session.
        return tools_ && tools_->transformSelectionTarget() && !spec.path.isEmpty()
            && spec.path.first() == QLatin1String("Select");
    });
    tools_->setTransformDecisionPrompt([this]() { return askApplyTransform(this); });
    tools_->setCropDecisionPrompt([this]() { return askCropImage(this); });
    if (panels_->layersPanel()) {
        // A layer click while a transform is pending runs the same Apply /
        // Cancel / Don't Apply prompt a tool switch does.
        panels_->layersPanel()->setPendingTransformResolver(
            [this]() { return tools_ && tools_->resolvePendingTransform(); });
    }
    connect(tools_, &ToolController::transformChanged, this, [this]() { syncTransformLock(); });
}

void PicturaMainWindow::syncTransformLock()
{
    const bool locked = tools_ && tools_->transformPending();
    if (locked == transformLocked_) {
        return;
    }
    transformLocked_ = locked;
    if (panels_->layersPanel()) {
        // The layer list stays selectable; the panel's editing controls are
        // disabled until the transform is resolved.
        panels_->layersPanel()->setTransformPending(locked);
    }
    if (commandRegistry()) {
        commandRegistry()->refresh();
    }
}

} // namespace pictura
