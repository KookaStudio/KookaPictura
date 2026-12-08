// Copies dropped from one open document into another: a Layers-panel or
// Move-tool layer drag and a Move-tool drag of selected pixels (#1770). The
// bridge converts them to the target's mode and depth and places them.

#include "frame_transfer.h"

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

bool isOpen(const PicturaMainWindow& frame, const PictureView* view)
{
    for (int i = 0; i < frame.documentCount(); ++i) {
        if (frame.viewAt(i) == view) {
            return true;
        }
    }
    return false;
}

} // namespace

bool PicturaMainWindow::copyLayersFromDocument(const void* source, const QString& dragged,
                                               PictureView* target, DropPlacement placement,
                                               const QPoint& offset)
{
    if (!target) {
        target = activeView();
    }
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
    // The copies land above the target's current layer, read without making
    // it active, so a refused drop switches no document.
    QString refused;
    const QStringList created =
        copy_layers_from_document(*target, *from, paths, layer_selection_anchor(*target),
                                  dragged, placement, offset.x(), offset.y(), refused);
    if (created.isEmpty()) {
        reportTransferRefusal(*this, refused);
        return false;
    }
    activateView(target);
    // The bridge set the target; project it before the timer-driven pass so the
    // panel shows the copies as soon as the drop returns.
    if (panels_ && panels_->layersPanel()) {
        panels_->layersPanel()->refresh();
    }
    refresh();
    return true;
}

bool copySelectionFromDocument(PicturaMainWindow& frame, PictureView* source,
                               PictureView* target, DropPlacement placement,
                               const QPoint& offset)
{
    if (!source || !target || source == target || !isOpen(frame, source)) {
        return false;
    }
    QString refused;
    const QString created =
        copy_selection_from_document(*target, *source, layer_selection_anchor(*target),
                                     placement, offset.x(), offset.y(), refused);
    if (created.isEmpty()) {
        reportTransferRefusal(frame, refused);
        return false;
    }
    frame.activateView(target);
    frame.selectLayerPath(created);
    frame.refresh();
    return true;
}

bool refusesTransfer(PicturaMainWindow& frame, const PictureView& source,
                     const PictureView& target)
{
    const QString refused = copy_refusal(target, source);
    reportTransferRefusal(frame, refused);
    return !refused.isEmpty();
}

void reportTransferRefusal(PicturaMainWindow& frame, const QString& key)
{
    if (key.isEmpty()) {
        return;
    }
    const QString message = key == QLatin1String("conversion")
        ? QObject::tr("Could not copy into this document: the layers could not be converted "
                      "to its color mode.")
        : QObject::tr("Could not copy into this document: a %1 image cannot take layers of "
                      "another mode.")
              .arg(modeLabel(key));
    frame.statusBar()->showMessage(message, 4000);
}

} // namespace pictura
