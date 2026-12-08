// Copies dropped from one open document into another: a Layers-panel or
// Move-tool layer drag and a Move-tool drag of selected pixels (#1770). The
// bridge converts them to the target's mode and depth and places them.

#include "frame_includes.h"
#include "file_drop_router.h"
#include "panels/layers_panel.h"

#include "api/engine_bridge.h"
#include "api/layers_bridge.h"

#include <QtWidgets/QStatusBar>

namespace pictura {

namespace {

QString modeLabel(const QString& key)
{
    if (key == QLatin1String("bitmap")) {
        return QObject::tr("Bitmap");
    }
    if (key == QLatin1String("indexed")) {
        return QObject::tr("Indexed Color");
    }
    if (key == QLatin1String("duotone")) {
        return QObject::tr("Duotone");
    }
    if (key == QLatin1String("multichannel")) {
        return QObject::tr("Multichannel");
    }
    return key;
}

} // namespace

bool PicturaMainWindow::copyLayersFromDocument(const void* source, const QString& dragged)
{
    return copyLayersFromDocument(source, dragged, activeView(), DropPlacement::Keep, QPoint());
}

bool PicturaMainWindow::copyLayersFromDocument(const void* source, const QString& dragged,
                                               PictureView* target, DropPlacement placement,
                                               const QPoint& offset)
{
    PictureView* from = nullptr;
    for (const DocEntry* entry : documents_->docs()) {
        if (entry->view == source) {
            from = entry->view;
        }
    }
    // The bridge holds the source shared and the target exclusive, so the two
    // must be different documents.
    if (!target || !from || from == target || dragged.isEmpty()) {
        return false;
    }
    const QStringList paths = layerDragCopyPaths(selected_layer_paths(*from), dragged);
    if (paths.isEmpty()) {
        return false;
    }
    // The copies land above the target's current layer, so it is read active.
    activateView(target);
    QString refusedMode;
    const QStringList created =
        copy_layers_from_document(*target, *from, paths, layerAnchor(), dragged, placement,
                                  offset.x(), offset.y(), refusedMode);
    if (created.isEmpty()) {
        reportTransferRefusal(refusedMode);
        return false;
    }
    // The bridge set the target; project it before the timer-driven pass so the
    // panel shows the copies as soon as the drop returns.
    if (panels_ && panels_->layersPanel()) {
        panels_->layersPanel()->refresh();
    }
    refresh();
    return true;
}

bool PicturaMainWindow::copySelectionFromDocument(PictureView* source, PictureView* target,
                                                  DropPlacement placement, const QPoint& offset)
{
    if (!source || !target || source == target || documents_->indexOfView(source) < 0) {
        return false;
    }
    activateView(target);
    QString refusedMode;
    const QString created = copy_selection_from_document(*target, *source, layerAnchor(),
                                                         placement, offset.x(), offset.y(),
                                                         refusedMode);
    if (created.isEmpty()) {
        reportTransferRefusal(refusedMode);
        return false;
    }
    if (panels_ && panels_->layersPanel()) {
        panels_->layersPanel()->refresh();
    }
    refresh();
    return true;
}

void PicturaMainWindow::reportTransferRefusal(const QString& mode)
{
    if (mode.isEmpty()) {
        return;
    }
    statusBar()->showMessage(
        tr("Could not copy into this document: a %1 image cannot take layers of another mode.")
            .arg(modeLabel(mode)),
        4000);
}

} // namespace pictura
