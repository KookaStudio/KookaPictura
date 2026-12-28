// Editing a Smart Object that embeds a camera raw file (#1466): the raw dialog
// over the embedded source, then a redevelop of the layer.
#include "import_save_coordinator.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "busy_job.h"
#include "document_registry.h"
#include "pictura_raw_dialog.h"

#include <QtCore/QPointer>

namespace pictura {

bool ImportSaveCoordinator::editRawContents(PictureView& origin, const QString& layerPath)
{
    const QPointer<ImportSaveCoordinator> self(this);
    const QPointer<PictureView> target(&origin);
    const QString layerName = layer_name_for_path(origin, layerPath);
    const quint64 generation = origin.document_generation();

    PictureView scratch;
    if (hooks_.applyColorSettings) {
        hooks_.applyColorSettings(&scratch);
    }
    QString status;
    bool pending = true;
    bool cancelled = false;
    connect(&scratch, &PictureView::openFinished, &scratch,
            [&](const QString& value, const QStringList&, quint32, bool) {
                status = value;
                pending = false;
            });
    const bool decoded = runCancellableJob(
        dialogParent_, tr("Edit Contents"), tr("Decoding raw data…"),
        [&] {
            raw_smart_object_preview_start(scratch, origin, layerPath);
            return true;
        },
        [&] { return pending; }, [] { return -1; },
        [&] {
            cancelled = true;
            pending = false;
            open_cancel(scratch);
        },
        [&] { return status == QLatin1String("raw"); });
    if (!self || cancelled) {
        return false;
    }
    if (!decoded) {
        if (hooks_.showStatus) {
            hooks_.showStatus(tr("Could not edit the smart object contents: %1").arg(status.mid(6)), 0);
        }
        return false;
    }
    PicturaRawDialog dialog(
        &scratch, AcrAsShot{raw_as_shot_temperature(scratch), raw_as_shot_tint(scratch)},
        raw_seed_settings(scratch), dialogParent_, {}, layerName,
        PicturaRawDialog::RawOpenUse::SmartObject);
    if (!runImportDialog(dialog) || !self || !target
        || target->document_generation() != generation) {
        return false;
    }
    if (!applyPicturaRaw(dialogParent_, *target, layerPath, dialog.settingsText())) {
        return false;
    }
    if (self && hooks_.requestRefresh) {
        hooks_.requestRefresh();
    }
    return true;
}

} // namespace pictura
