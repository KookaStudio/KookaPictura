#include "api/engine_bridge.h"
#include "api/document_api.h"
#include "api/document_bridge.h"
#include "busy_job.h"
#include "frame.h"
#include "image_processor_dialog.h"
#include "image_processor_profile_dialog.h"
#include "pictura_raw_dialog.h"
#include "import_save_coordinator.h"
#include "panel_host.h"
#include "panels/actions_engine_bridge.h"
#include "panels/actions_panel.h"

#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QScopeGuard>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QStatusBar>

namespace pictura {
namespace {

QString settingsJson(const QJsonObject& settings)
{
    return QString::fromUtf8(QJsonDocument(settings).toJson(QJsonDocument::Compact));
}

} // namespace

QString ActionsEngineBridge::validateImageProcessor(const QString& settings) const
{
    return engine_ ? engine_->image_processor_validate(settings) : tr("Image Processor is unavailable.");
}

QStringList ActionsEngineBridge::imageProcessorRawPaths(const QString& source, QString* error)
{
    if (!engine_) {
        *error = tr("Image Processor is unavailable.");
        return {};
    }
    const auto paths = engine_->image_processor_raw_paths(source);
    *error = engine_->last_error();
    return paths;
}

QString ActionsEngineBridge::addImageProcessorOpenSource(const PictureView& view, const QString& name)
{
    return engine_ ? engine_->image_processor_add_open(view, name) : tr("Image Processor is unavailable.");
}

void ActionsEngineBridge::clearImageProcessorOpenSources()
{
    if (engine_) engine_->image_processor_clear_open();
}

bool ActionsEngineBridge::startImageProcessor(const QString& settings, int rawStore,
                                               const QString& rawSettings, const QString& profile)
{
    return engine_ && engine_->image_processor_start(settings, rawStore, rawSettings, profile);
}

bool ActionsEngineBridge::imageProcessorRunning() const
{
    return engine_ && engine_->image_processor_running();
}

void ActionsEngineBridge::cancelImageProcessor()
{
    if (engine_) engine_->image_processor_cancel();
}

QString ActionsEngineBridge::finishImageProcessor()
{
    return engine_ ? engine_->image_processor_finish() : QString{};
}

void PicturaMainWindow::showImageProcessor()
{
    const QPointer<ActionsEngineBridge> engine = panels_ ? panels_->actionsEngine() : nullptr;
    if (!engine) return;

    const QPointer<PicturaMainWindow> owner(this);
    QPointer<ImageProcessorDialog> dialog = new ImageProcessorDialog(this);
    const auto deleteDialog = qScopeGuard([&] { delete dialog.data(); });
    if (auto* panel = actionsPanel()) dialog->setActionLibrary(panel->actionLibraryNames());
    dialog->setRunValidator([engine, owner](const QJsonObject& settings) -> QString {
        const bool folder = settings.value(QStringLiteral("source")).toInt() == 1;
        if (folder && !QFileInfo(settings.value(QStringLiteral("processorSourceFolder")).toString()).isDir()) {
            return tr("Choose an existing source folder.");
        }
        if (!folder && (!owner || owner->documentCount() == 0)) {
            return tr("Open at least one source document or choose Folder.");
        }
        if (!QFileInfo(settings.value(QStringLiteral("processorDestination")).toString()).isDir()) {
            return tr("Choose an existing save location.");
        }
        return engine ? engine->validateImageProcessor(settingsJson(settings))
                      : tr("Image Processor is unavailable.");
    });
    if (dialog->exec() != QDialog::Accepted || !owner || !dialog) return;
    auto options = dialog->settings();
    const bool folder = options.value(QStringLiteral("source")).toInt() == 1;
    if (!folder) options[QStringLiteral("processorRawSettings")] = false;
    const auto settings = settingsJson(options);
    if (!engine) return;
    engine->clearImageProcessorOpenSources();
    const auto clearSources = qScopeGuard([&] {
        if (engine) engine->clearImageProcessorOpenSources();
    });
    QStringList refusedSources;
    if (!folder) {
        if (documentCount() > 32) {
            QMessageBox::warning(this, tr("Image Processor"), tr("Choose at most 32 open documents."));
            return;
        }
        int admitted = 0;
        for (int index = 0; index < documentCount(); ++index) {
            auto* view = viewAt(index);
            if (!view || !view->has_document()) continue;
            const auto path = document_api::filePath(*view);
            const auto name = path.isEmpty() ? documentName(index) : QFileInfo(path).fileName();
            const auto error = engine->addImageProcessorOpenSource(*view, name);
            if (error.isEmpty()) ++admitted;
            else refusedSources.append(tr("%1: %2").arg(name, error));
        }
        if (admitted == 0) {
            QMessageBox::warning(this, tr("Image Processor"),
                refusedSources.isEmpty() ? tr("No eligible open documents.") : refusedSources.join(QLatin1Char('\n')));
            return;
        }
    }
    const int rawStore = importSave_ ? importSave_->rawSettingsStore() : 0;
    QString initialRawSettings;
    QString initialProfile;
    if (options.value(QStringLiteral("processorRawSettings")).toBool() && engine) {
        const auto source = options.value(QStringLiteral("processorSourceFolder")).toString();
        QString scanError;
        const auto candidates = engine->imageProcessorRawPaths(source, &scanError);
        if (!scanError.isEmpty()) {
            QMessageBox::warning(this, tr("Image Processor"), scanError);
            return;
        }
        for (const auto& path : candidates) {
            PictureView scratch;
            applyColorSettings(&scratch);
            QString status;
            bool pending = true;
            bool aborted = false;
            connect(&scratch, &PictureView::openFinished, &scratch,
                    [&](const QString& value, const QStringList&, quint32, bool) {
                status = value;
                pending = false;
            });
            const bool decoded = runCancellableJob(
                this, tr("Image Processor"), tr("Preparing first Camera Raw image…"),
                [&] { image_processor_raw_preview_start(scratch, path, rawStore); return true; },
                [&] { return pending; }, [] { return -1; },
                [&] {
                    aborted = true;
                    pending = false;
                    open_cancel(scratch);
                },
                [&] { return status == QLatin1String("raw"); });
            if (!owner || aborted) return;
            if (!decoded) continue;
            const AcrAsShot asShot{raw_as_shot_temperature(scratch), raw_as_shot_tint(scratch)};
            QPointer<PicturaRawDialog> preview = new PicturaRawDialog(
                &scratch, asShot, raw_seed_settings(scratch), this, {}, {}, PicturaRawDialog::RawOpenUse::ProcessorSettings);
            const auto deletePreview = qScopeGuard([&] { delete preview.data(); });
            while (owner && preview) {
                if (preview->exec() != QDialog::Accepted || !owner || !preview) return;
                initialRawSettings = preview->settingsText();
                const auto error = image_processor_raw_validate(scratch, initialRawSettings);
                if (error.isEmpty()) break;
                QMessageBox::warning(this, tr("Image Processor"), error);
            }
            if (!owner || !preview) return;
            break;
        }
        QPointer<ImageProcessorProfileDialog> profile = new ImageProcessorProfileDialog(this);
        const auto deleteProfile = qScopeGuard([&] { delete profile.data(); });
        if (profile->exec() != QDialog::Accepted || !owner || !profile) return;
        initialProfile = profile->profileId();
    }

    bool cancelled = false;
    QJsonObject result;
    const bool finished = runCancellableJob(
        this, tr("Image Processor"), tr("Processing images…"),
        [&] { return engine && engine->startImageProcessor(settings, rawStore, initialRawSettings, initialProfile); },
        [engine] { return engine && engine->imageProcessorRunning(); },
        [] { return -1; },
        [&] {
            cancelled = true;
            if (engine) engine->cancelImageProcessor();
        },
        [&] {
            if (!engine) return false;
            result = QJsonDocument::fromJson(engine->finishImageProcessor().toUtf8()).object();
            return true;
        });
    if (!owner) return;
    if (!finished) {
        const auto error = engine ? engine->lastError() : QString{};
        QMessageBox::warning(this, tr("Image Processor"),
                             error.isEmpty() ? tr("Could not start Image Processor.") : error);
        return;
    }
    const auto outputs = result.value(QStringLiteral("outputs")).toArray().size();
    const QString saved = tr("Saved %n image(s).", nullptr, static_cast<int>(outputs));
    if (cancelled) {
        statusBar()->showMessage(tr("Image Processor cancelled.") + QLatin1Char(' ') + saved, 5000);
        return;
    }
    QStringList messages = refusedSources;
    if (!result.value(QStringLiteral("ok")).toBool()) {
        const auto error = result.value(QStringLiteral("error")).toString();
        messages.append(error.isEmpty() ? tr("Processing failed.") : error);
    }
    const auto warning = result.value(QStringLiteral("warning")).toString();
    if (!warning.isEmpty()) messages.append(warning);
    if (!messages.isEmpty()) {
        if (outputs > 0) messages.append(saved);
        QMessageBox::warning(this, tr("Image Processor"), messages.join(QLatin1Char('\n')));
    } else {
        statusBar()->showMessage(saved, 5000);
    }
}

} // namespace pictura
