// The chrome/settings commands that stay owned by the frame. MenuRegistrar
// receives this registration through its registerFrameCommands callback, so
// the menu translation units never name PicturaMainWindow.

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>
#include <QtCore/QCoreApplication>
#include "frame_includes.h"
#include "shortcut_set_controller.h"
#include "export_as_dialog.h"
#include "export_layers_dialog.h"
#include "layer_comps_export.h"
#include "export_paths_dialog.h"
#include "zoomify_dialog.h"
#include "print_dialog.h"
#include "save_for_web_dialog.h"
#include "web_photo_gallery.h"
#include "photomerge_dialog.h"
#include "picture_package.h"

#include "import_save_coordinator.h"
#include "batch_runner.h"
#include "contact_sheet_run.h"
#include "pdf_presentation_run.h"
#include "panels/actions_panel.h"

#include "auto_align_dialog.h"
#include "auto_blend_dialog.h"
#include "busy_job.h"
#include "design_system_dialog.h"
#include "frame_place.h"
#include "frame_update.h"
#include "gpu_probe.h"
#include "load_layers_dialog.h"
#include "merge_to_hdr_dialog.h"
#include "memory_refusal.h"
#include "script_host.h"
#include "plugin_host.h"
#include "statistics_dialog.h"

#include "api/engine_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_api.h"
#include "api/selection_bridge.h"
#include "api/transform_bridge.h"
#include "api/document_api.h"

#include "panels/layers_panel.h"

#include <QtCore/QDir>
#include <QtCore/QJsonValue>
#include <QtCore/QJsonArray>
#include <QtCore/QUrl>
#include <QtGui/QIcon>
#include <QtWidgets/QDialog>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QMessageBox>

namespace pictura {

namespace {

bool isPhotoshopPdfSave(const CommandParams& params)
{
    const QString as = params.values.value(QStringLiteral("as")).toString().trimmed();
    return as.compare(QStringLiteral("Photoshop PDF"), Qt::CaseInsensitive) == 0
           || as.compare(QStringLiteral("PDF"), Qt::CaseInsensitive) == 0
           || as.compare(QStringLiteral("PDP"), Qt::CaseInsensitive) == 0;
}

void cropAndStraightenPhotos(PicturaMainWindow& frame)
{
    auto* source = frame.activeView();
    if (!source || !source->has_document()) {
        return;
    }
    const bool selected = QApplication::keyboardModifiers().testFlag(Qt::AltModifier);
    const auto result = scan_photos_prepare(*source, selected, -1);
    const QString error = scan_photos_error(*result);
    if (!error.isEmpty()) {
        QMessageBox::warning(&frame, QObject::tr("Crop And Straighten Photos"), error);
        return;
    }
    std::vector<std::unique_ptr<PictureView>> staged;
    for (uint32_t i = 0; i < scan_photos_count(*result); ++i) {
        auto view = std::make_unique<PictureView>(&frame);
        if (!scan_photos_install(*result, i, *view)) {
            QMessageBox::warning(&frame, QObject::tr("Crop And Straighten Photos"),
                                 QObject::tr("Could not create the photo documents."));
            return;
        }
        staged.push_back(std::move(view));
    }
    for (auto& view : staged) {
        frame.addDocument(view.release(), QString());
    }
}

void showConditionalModeChange(PicturaMainWindow& frame)
{
    auto* panel = frame.actionsPanel();
    if (!panel || !panel->isRecording()) {
        return;
    }
    QDialog dialog(&frame);
    dialog.setObjectName(QStringLiteral("conditionalModeDialog"));
    dialog.setWindowTitle(QObject::tr("Conditional Mode Change"));
    auto* layout = new QVBoxLayout(&dialog);
    auto* group = new QGroupBox(QObject::tr("Source Modes"), &dialog);
    auto* modesLayout = new QVBoxLayout(group);
    const std::pair<const char*, const char*> modes[] = {
        {"bitmap", "Bitmap"}, {"grayscale", "Grayscale"}, {"duotone", "Duotone"},
        {"indexed", "Indexed Color"}, {"rgb", "RGB Color"}, {"cmyk", "CMYK Color"},
        {"lab", "Lab Color"}, {"multichannel", "Multichannel"},
    };
    QList<QCheckBox*> sources;
    for (const auto& [id, label] : modes) {
        auto* box = new QCheckBox(QObject::tr(label), group);
        box->setObjectName(QStringLiteral("conditionalSource_") + QString::fromLatin1(id));
        box->setChecked(true);
        modesLayout->addWidget(box);
        sources.append(box);
    }
    layout->addWidget(group);
    auto* form = new QFormLayout;
    auto* target = new QComboBox(&dialog);
    target->setObjectName(QStringLiteral("conditionalTarget"));
    for (const auto& [id, label] : modes) {
        if (QLatin1String(id) != QLatin1String("duotone")) {
            target->addItem(QObject::tr(label), QString::fromLatin1(id));
        }
    }
    form->addRow(QObject::tr("Target Mode:"), target);
    layout->addLayout(form);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);
    if (runDialog(dialog, &frame) != QDialog::Accepted || !panel->isRecording()) {
        return;
    }
    QJsonArray selected;
    for (int i = 0; i < sources.size(); ++i) {
        if (sources.at(i)->isChecked()) {
            selected.append(QString::fromLatin1(modes[i].first));
        }
    }
    CommandParams params;
    params.values.insert(QStringLiteral("source_modes"), selected);
    params.values.insert(QStringLiteral("target_mode"), target->currentData().toString());
    frame.registry()->recordCommand(QStringLiteral("file.automate.conditional.mode.change"), params);
}

void showLoadLayersDialog(PicturaMainWindow& frame)
{
    QStringList openPaths;
    for (int index = 0; index < frame.documentCount(); ++index) {
        const QString path = frame.documentPath(index);
        if (!path.isEmpty()) {
            openPaths.append(path);
        }
    }
    LoadLayersDialog dialog(openPaths, documentDirectory(frame.activeFilePath()), &frame);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    auto* view = new PictureView(&frame);
    const QStringList failures =
        document_api::loadFilesIntoStack(*view, dialog.paths(), dialog.alignImages(),
                                         dialog.createSmartObject());
    if (!view->has_document()) {
        delete view;
        if (!reportMemoryRefusal(&frame, PicturaMainWindow::tr("load the files"))) {
            QMessageBox::warning(&frame, PicturaMainWindow::tr("Load Files into Stack"),
                                 PicturaMainWindow::tr(
                                     "None of the selected files could be loaded."));
        }
        return;
    }
    frame.addDocument(view, QString());
    if (dialog.createSmartObject()) {
        const layers_api::Snapshot snapshot = layers_api::snapshot(*view, 0, false);
        const bool combined =
            snapshot.rows.size() == 1 && snapshot.rows.first().smartObject;
        if (!combined) {
            frame.statusBar()->showMessage(
                PicturaMainWindow::tr("The layers could not be combined into a smart object."),
                5000);
        }
    }
    if (!failures.isEmpty()) {
        QStringList names;
        names.reserve(failures.size());
        for (const QString& path : failures) {
            names.append(QFileInfo(path).fileName());
        }
        QMessageBox::warning(
            &frame, PicturaMainWindow::tr("Load Files into Stack"),
            PicturaMainWindow::tr("Could not load the following files:\n%1")
                .arg(names.join(QLatin1Char('\n'))));
    }
}

void showStatisticsDialog(PicturaMainWindow& frame)
{
    QStringList openPaths;
    bool hasUnsavedOpenDocuments = false;
    for (int index = 0; index < frame.documentCount(); ++index) {
        const QString path = frame.documentPath(index);
        if (path.isEmpty() || frame.isDocumentDirty(index)) {
            hasUnsavedOpenDocuments = true;
            continue;
        }
        openPaths.append(path);
    }

    SessionState state = pictura::loadSession();
    const QJsonObject remembered = state.statisticsOptions;
    const int initialMode = remembered.value(QStringLiteral("mode")).toInt(3);
    const bool initialAlign = remembered.value(QStringLiteral("align")).toBool(false);

    StatisticsDialog dialog(openPaths, hasUnsavedOpenDocuments, initialMode, initialAlign,
                            documentDirectory(frame.activeFilePath()), &frame);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QJsonObject chosen;
    chosen.insert(QStringLiteral("mode"), dialog.stackModeCode());
    chosen.insert(QStringLiteral("align"), dialog.alignImages());
    state.statisticsOptions = chosen;
    pictura::saveSession(state);

    const QStringList paths = dialog.paths();
    auto* view = new PictureView(&frame);
    const QStringList failures =
        document_api::loadFilesIntoStack(*view, paths, dialog.alignImages(), true);
    const auto loaded = paths.size() - failures.size();
    QStringList failedNames;
    failedNames.reserve(failures.size());
    for (const QString& path : failures) {
        failedNames.append(QFileInfo(path).fileName());
    }
    const auto reportFailures = [&frame, &failedNames]() {
        if (failedNames.isEmpty()) {
            return;
        }
        QMessageBox::warning(
            &frame, PicturaMainWindow::tr("Statistics"),
            PicturaMainWindow::tr("Could not read the following files:\n%1")
                .arg(failedNames.join(QLatin1Char('\n'))));
    };
    if (loaded < 2 || !view->has_document()) {
        delete view;
        if (reportMemoryRefusal(&frame, PicturaMainWindow::tr("merge the files"))) {
            return;
        }
        QMessageBox::warning(
            &frame, PicturaMainWindow::tr("Statistics"),
            PicturaMainWindow::tr("Statistics needs at least two readable files."));
        reportFailures();
        return;
    }

    const auto rows = layers_api::snapshot(*view, 0, false).rows;
    const bool applied = !rows.isEmpty()
        && set_smart_object_stack_mode(*view, rows.first().path, dialog.stackModeCode());
    if (!applied) {
        delete view;
        QMessageBox::warning(
            &frame, PicturaMainWindow::tr("Statistics"),
            PicturaMainWindow::tr("The layers could not be combined into a smart object."));
        reportFailures();
        return;
    }

    frame.addDocument(view, QString());
    reportFailures();
}

} // namespace

void PicturaMainWindow::registerFrameCommands(CommandRegistry& registry)
{
    registry.setHandler(command_ids::FileNew, [this]() { showNewDocumentDialog(); });
    registry.setHandler(command_ids::FileOpen, [this]() { showOpenDialog(); });
    registry.setHandler(command_ids::FileBrowse, [this]() {
        QString folder = documentDirectory(activeFilePath());
        if (folder.isEmpty()) {
            folder = QDir::homePath();
        }
        openExternalUrl(QUrl::fromLocalFile(folder));
    });
    registry.setHandler(command_ids::FileOpenAs, [this]() { showOpenAsDialog(); });
    registry.setHandler(command_ids::FileOpenAsSmartObject, [this]() {
        const QString path = getOpenFileName(this, tr("Open As Smart Object"),
                                             documentDirectory(activeFilePath()),
                                             openFileFilters());
        if (!path.isEmpty()) {
            startOpenAsSmartObjectPath(path);
        }
    });
    registry.setHandler(command_ids::FilePlace, [this]() {
        PictureView* view = activeView();
        if (!view || !view->has_document() || view->transform_session_active()) {
            return;
        }
        const QStringList paths = getOpenFileNames(this, tr("Place"),
                                                   documentDirectory(activeFilePath()),
                                                   openFileFilters());
        if (paths.isEmpty()) {
            return;
        }
        placeDocuments(*this, paths);
    });

    registry.setHandler(command_ids::FileInfo, [this]() { showFileInfo(); });

    registry.setHandler(command_ids::FileSave, [this]() { importSave_->saveActive(true, true); });
    registry.setContextHandler(command_ids::FileSaveAs, [this](const CommandContext& context) {
        const bool replay = context.mode == CommandMode::Modal;
        const bool saved = replay && isPhotoshopPdfSave(context.params)
            ? importSave_->saveAsPhotoshopPdfWithDialog(context.params.values)
            : importSave_->saveAsWithDialog(true);
        if (replay) {
            if (context.applied) {
                *context.applied = saved;
            }
            if (saved && context.outParams) {
                *context.outParams = context.params;
            }
        }
    });
    registry.setHandler(command_ids::FileSaveCopy, [this]() { saveCopyWithDialog(); });
    wirePdfCommands();
    registry.setHandler(command_ids::FileExportAs,
                        [this]() { exportAsFromView(this, activeView()); });
    registry.setHandler(command_ids::FileExportZoomify,
                        [this]() { zoomifyExportFromView(this, activeView()); });
    registry.setHandler(command_ids::FileExportPathsToIllustrator,
                        [this]() { exportPathsFromView(this, activeView()); });
    registry.setHandler(command_ids::FileScriptsExportLayersToFiles,
                        [this]() { exportLayersFromView(this, activeView()); });
    const char* const compIds[] = {command_ids::FileScriptsLayerCompsToFiles,
                                   command_ids::FileScriptsLayerCompsToPdf};
    for (const char* id : compIds) {
        const QString command = QString::fromLatin1(id);
        const bool pdf = command == QLatin1String(command_ids::FileScriptsLayerCompsToPdf);
        registry.setImplemented(command, true);
        registry.setHandler(command, [this, pdf] {
            pdf ? exportLayerCompsPdfFromView(this, activeView())
                : exportLayerCompsFromView(this, activeView());
        });
        registry.setEnabledProvider(command, [this] {
            return activeView() && activeView()->has_document();
        });
    }
    registry.setHandler(command_ids::FileScriptsLoadFilesIntoStack,
                        [this]() { showLoadLayersDialog(*this); });
    registry.setHandler(QStringLiteral("file.scripts.browse"), [this] { scriptHost_->browse(); });
    registry.setHandler(QStringLiteral("file.scripts.script.events.manager"),
                        [this] { scriptHost_->showEvents(); });
    registry.setHandler(command_ids::FileScriptsStatistics,
                        [this]() { showStatisticsDialog(*this); });
    // File > Print… and Print One Copy (WF-013).
    const char* const printIds[] = {command_ids::FilePrint, command_ids::FilePrintOneCopy};
    for (int i = 0; i < 2; ++i) {
        const QString id = QString::fromLatin1(printIds[i]);
        const bool once = i == 1;
        registry.setImplemented(id, true);
        registry.setHandler(id, [this, once]() {
            once ? printOneCopyFromView(this, activeView()) : printFromView(this, activeView());
        });
        registry.setEnabledProvider(
            id, [this]() { return activeView() && activeView()->has_document(); });
    }
    registry.setHandler(command_ids::FileSaveForWeb, [this]() {
        QString notice;
        saveForWebFromView(this, activeView(), documentName(activeDocumentIndex()), &notice);
        if (!notice.isEmpty()) {
            statusBar()->showMessage(notice, 8000);
        }
    });
    registry.setHandler(command_ids::FileQuickExportPng,
                        [this]() { quickExportPngFromView(this, activeView()); });
    registry.setHandler(command_ids::FileRevert, [this]() {
        const int index = activeDocumentIndex();
        PictureView* view = activeView();
        if (!view) {
            return;
        }
        importSave_->resolvePendingSave(view);
        if (index < 0 || document_api::filePath(*view).isEmpty()) {
            return;
        }
        if (isDocumentDirty(index) || importSave_->saveResolutionNeedsPrompt(view)) {
            switch (askUnsaved(this, documentName(index))) {
            case UnsavedChoice::Cancel:
                return;
            case UnsavedChoice::Save:
                setActiveDocumentIndex(index);
                if (!saveActive() || isDocumentDirty(index)) {
                    return;
                }
                break;
            case UnsavedChoice::Discard:
                break;
            }
        }
        revertActive();
    });
    registry.setHandler(command_ids::FileClose,
                        [this]() { closeWindow(documents_->activeWindow(), true); });
    registry.setHandler(command_ids::FileCloseAll, [this]() {
        for (int i = documents_->docs().size() - 1; i >= 0; --i) {
            if (!closeDocument(i, true)) {
                break;
            }
        }
    });
    registry.setHandler(command_ids::FileExit, [this]() {
        for (int i = documents_->docs().size() - 1; i >= 0; --i) {
            if (!closeDocument(i, true)) {
                break;
            }
        }
        if (documentCount() == 0) {
            qApp->quit();
        }
    });

    auto hasDocument = [this]() { return documentCount() > 0; };
    for (const char* id : {command_ids::FileSave, command_ids::FileSaveAs,
                           command_ids::FileSaveCopy, command_ids::FileExportAs,
                           command_ids::FileQuickExportPng,
                           command_ids::FileExportZoomify,
                           command_ids::FileExportPathsToIllustrator,
                           command_ids::FileScriptsExportLayersToFiles,
                           command_ids::FileScriptsLayerCompsToFiles,
                           command_ids::FileScriptsLayerCompsToPdf,
                           command_ids::FileSaveForWeb, command_ids::FileClose,
                           command_ids::FileCloseAll, command_ids::FileInfo}) {
        registry.setEnabledProvider(id, hasDocument);
    }
    for (const char* id : {command_ids::FileSave, command_ids::FileSaveAs}) {
        registry.setEnabledProvider(id, [this]() {
            PictureView* view = activeView();
            return view && view->has_document() && pictura::compatibility_reason(*view).isEmpty();
        });
    }
    registry.setEnabledProvider(command_ids::FilePlace, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && !view->transform_session_active();
    });
    registry.setEnabledProvider(command_ids::FileRevert, [this]() {
        PictureView* view = activeView();
        // A raster/smart-object import keeps the source path only on the tab;
        // its document path stays empty (Save must still ask where to write).
        return view && !document_api::filePath(*view).isEmpty();
    });

    wireColorManagementMenu();

    registry.setHandler(command_ids::ViewZoomIn, [this]() {
        if (ImageView* canvas = imageView()) {
            canvas->zoomIn();
            if (zoomResizesWindows_) {
                documents_->resizeWindowToFit(documents_->windowOfCanvas(canvas));
            }
        }
    });
    registry.setHandler(command_ids::ViewZoomOut, [this]() {
        if (ImageView* canvas = imageView()) {
            canvas->zoomOut();
            if (zoomResizesWindows_) {
                documents_->resizeWindowToFit(documents_->windowOfCanvas(canvas));
            }
        }
    });
    registry.setHandler(command_ids::ViewFitOnScreen, [this]() {
        if (ImageView* canvas = imageView()) {
            canvas->fitOnScreen();
        }
    });
    registry.setHandler(command_ids::ViewActualPixels, [this]() {
        if (ImageView* canvas = imageView()) {
            canvas->actualPixels();
        }
    });

    registry.setHandler(command_ids::ViewScreenModeStandard,
                        [this]() { requestScreenMode(ScreenMode::Standard); });
    registry.setHandler(command_ids::ViewScreenModeFullWithMenuBar,
                        [this]() { requestScreenMode(ScreenMode::FullWithMenuBar); });
    registry.setHandler(command_ids::ViewScreenModeFull,
                        [this]() { requestScreenMode(ScreenMode::Full); });
    registry.setCheckedProvider(command_ids::ViewScreenModeStandard,
                                [this]() { return screenMode_ == ScreenMode::Standard; });
    registry.setCheckedProvider(command_ids::ViewScreenModeFullWithMenuBar,
                                [this]() { return screenMode_ == ScreenMode::FullWithMenuBar; });
    registry.setCheckedProvider(command_ids::ViewScreenModeFull,
                                [this]() { return screenMode_ == ScreenMode::Full; });

    registry.setHandler(command_ids::ViewOptions, [this, &registry]() {
        QAction* action = registry.action(command_ids::ViewOptions);
        if (optionsBar_ && action) {
            optionsBar_->setVisible(action->isChecked());
            layoutWorkspaceFrame();
        }
    });
    registry.setCheckedProvider(command_ids::ViewOptions,
                                [this]() { return optionsBar_ && optionsBar_->isVisible(); });

    registry.setHandler(command_ids::ViewToolHints, [this, &registry]() {
        const QAction* action = registry.action(command_ids::ViewToolHints);
        hintsVisible_ = action && action->isChecked();
        updateStatus();
    });
    registry.setCheckedProvider(command_ids::ViewToolHints, [this]() { return hintsVisible_; });

    registry.setHandler(command_ids::ViewFreePan, [this, &registry]() {
        freePan_ = !freePan_;
        for (const DocWindow* window : documents_->windows()) {
            if (window->canvas) {
                window->canvas->setFreePan(freePan_);
            }
        }
        saveSession();
        registry.refresh();
    });
    registry.setCheckedProvider(command_ids::ViewFreePan, [this]() { return freePan_; });

    registry.setHandler(command_ids::ViewSnapCanvasToWorkspace, [this, &registry]() {
        snapCanvasToWorkspace_ = !snapCanvasToWorkspace_;
        for (const DocWindow* window : documents_->windows()) {
            if (window->canvas) {
                window->canvas->setSnapToWorkspace(snapCanvasToWorkspace_);
            }
        }
        saveSession();
        registry.refresh();
    });
    registry.setCheckedProvider(command_ids::ViewSnapCanvasToWorkspace,
                                [this]() { return snapCanvasToWorkspace_; });

    const auto stepUiScale = [this](int direction) {
        const QVector<int> choices = Theme::uiScaleChoices();
        int index = choices.indexOf(uiScalePercent_);
        if (index < 0) {
            index = choices.indexOf(Theme::kDefaultUiScalePercent);
        }
        setUiScalePercent(choices.at(qBound(0, index + direction, choices.size() - 1)));
    };
    registry.setHandler(command_ids::WindowUiEnlarge, [stepUiScale]() { stepUiScale(1); });
    registry.setHandler(command_ids::WindowUiDecrease, [stepUiScale]() { stepUiScale(-1); });
    registry.setHandler(command_ids::WindowUiReset,
                        [this]() { setUiScalePercent(Theme::kDefaultUiScalePercent); });
    registry.setEnabledProvider(command_ids::WindowUiEnlarge,
                                [this]() { return uiScalePercent_ < Theme::kUiScaleMaxPercent; });
    registry.setEnabledProvider(command_ids::WindowUiDecrease,
                                [this]() { return uiScalePercent_ > Theme::kUiScaleMinPercent; });
    registry.setEnabledProvider(command_ids::WindowUiReset,
                                [this]() { return uiScalePercent_ != Theme::kDefaultUiScalePercent; });
    registry.setLabelProvider(command_ids::WindowUiSize,
                              [this]() {
        return QCoreApplication::translate("PicturaCommands", "UI Size: %1%").arg(uiScalePercent_);
    });

    registerPreferenceHandlers();
    registerUpdateHandlers(*this);
    shortcutSets_->registerHandlers(registry);
    registerGuideHandlers();
    registerViewHandlers();
    registerProofHandlers();
    registerSearchHandlers();

    registry.setHandler(command_ids::HelpSystemInfo, [this]() { showSystemInfo(); });
    registry.setHandler(command_ids::HelpSubmitIssue, [this]() { submitIssue(); });

    registry.setHandler(command_ids::HelpAboutPlugin, [this]() { pluginHost_->openAboutDialog(); });
    registry.setHandler(command_ids::HelpAbout, [this]() {
        PictureView probe;
        const QString diagnostics = aboutText(activeBackendLabel(gpuCompute_), probe.gpu_adapter_info());
        const QString text =
            tr("Kooka Pictura — an open-source layered image editor for Linux, written in Rust "
               "and Qt.\n\n"
               "Licensed under the GNU GPL v3.0 or later. Built with Qt 6 (LGPLv3) and "
               "open-source Rust crates; see THIRD-PARTY-LICENSES.\n\n"
               "%1\n\n"
               "Adobe, Photoshop, and Camera Raw are trademarks of Adobe Inc.; "
               "Kooka Pictura is not affiliated with or endorsed by Adobe.")
                .arg(diagnostics)
            + QStringLiteral("\n\n") + aboutVersionText();

        const QString objectName = QStringLiteral("aboutPicturaDialog");
        if (auto* dialog = findChild<QMessageBox*>(objectName); dialog && dialog->isVisible()) {
            dialog->setText(text);
            dialog->raise();
            dialog->activateWindow();
            return;
        }

        auto* dialog = new QMessageBox(QMessageBox::Information, tr("About Kooka Pictura"),
                                       QString(), QMessageBox::Ok, this);
        dialog->setObjectName(objectName);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setTextFormat(Qt::PlainText);
        dialog->setText(text);
        const QIcon icon = dialog->windowIcon();
        if (!icon.isNull()) {
            dialog->setIconPixmap(icon.pixmap(icon.actualSize(QSize(64, 64))));
        }
#ifdef Q_OS_MACOS
        dialog->setModal(false);
        dialog->show();
#else
        dialog->exec();
#endif
    });

    // Help > Developer > Design System…: the in-app storybook over the real UI.
    registry.setHandler(command_ids::HelpDeveloperDesignSystem,
                        [this]() { showDesignSystemDialog(); });

    // Flip the real state, not the action's check mark: a scripted dispatch never
    // toggles the action, and the menu re-reads the check from the provider.
    registry.setHandler(command_ids::HelpDeveloperDebugToolset,
                        [this]() { setDebugToolsetEnabled(!debugToolsetEnabled()); });
    registry.setCheckedProvider(command_ids::HelpDeveloperDebugToolset,
                                [this]() { return debugToolsetEnabled(); });

    registry.setExecutor(command_ids::FileSave, [this](const CommandParams& params) {
        const auto redirected = batch().saveRedirect();
        return saveActiveAsWithRememberedOptions(
            redirected.value_or(params.values.value(QStringLiteral("in")).toString()));
    });
    registry.setExecutor(command_ids::FileSaveAs, [this](const CommandParams& params) {
        QString path = params.values.value(QStringLiteral("in")).toString();
        if (const auto redirected =
                batch().saveAsRedirect(params.values.value(QStringLiteral("as")).toString(), path)) {
            if (redirected->isEmpty()) {
                return false;
            }
            path = *redirected;
        }
        if (path.isEmpty()) {
            if (isPhotoshopPdfSave(params)) {
                return importSave_->saveAsPhotoshopPdfWithDialog(params.values);
            }
            return false;
        }
        return saveActiveAsWithRememberedOptions(
            path, params.values.value(QStringLiteral("options")).toObject());
    });
    // A recorded Open replays without the open-options dialogs and waits for
    // the document, so the next step runs on it.
    registry.setExecutor(command_ids::FileOpen, [this](const CommandParams& params) {
        const QString path = params.values.value(QStringLiteral("path")).toString();
        if (path.isEmpty() || !QFileInfo(path).isFile()) {
            return false;
        }
        return openDocumentAtPathOutcome(path, false) == OpenOutcome::Opened;
    });
    registry.setHandler(command_ids::FileAutomateMergeToHdrPro,
                        [this]() { showMergeToHdrDialog(*this); });
    const QString imageProcessor = QStringLiteral("file.scripts.image.processor");
    registry.setImplemented(imageProcessor, true);
    registry.setHandler(imageProcessor, [this]() { showImageProcessor(); });
    const QString contactSheet = QStringLiteral("file.automate.contact.sheet.ii");
    registry.setImplemented(contactSheet, true);
    registry.setHandler(contactSheet, [this]() { showContactSheet(*this); });
    const QString pdfPresentation = QStringLiteral("file.automate.pdf.presentation");
    registry.setImplemented(pdfPresentation, true);
    registry.setHandler(pdfPresentation, [this]() { showPdfPresentation(*this); });
    const QString photomerge = QStringLiteral("file.automate.photomerge");
    registry.setImplemented(photomerge, true);
    registry.setHandler(photomerge, [this]() { pictura::showPhotomergeDialog(*this); });
    const QString picturePackage = QStringLiteral("file.automate.picture.package");
    registry.setImplemented(picturePackage, true);
    registry.setHandler(picturePackage, [this]() { pictura::showPicturePackage(*this); });
    const QString webPhotoGallery = QStringLiteral("file.automate.web.photo.gallery");
    registry.setImplemented(webPhotoGallery, true);
    registry.setHandler(webPhotoGallery, [this]() { pictura::showWebPhotoGallery(*this); });
    const QString cropPhotos = QStringLiteral("file.automate.crop.and.straighten.photos");
    registry.setImplemented(cropPhotos, true);
    registry.setHandler(cropPhotos, [this]() { cropAndStraightenPhotos(*this); });
    registry.setEnabledProvider(cropPhotos, [this]() {
        return activeView() && activeView()->has_document();
    });
    const QString conditionalMode = QStringLiteral("file.automate.conditional.mode.change");
    registry.setImplemented(conditionalMode, true);
    registry.setHandler(conditionalMode, [this]() { showConditionalModeChange(*this); });
    registry.setEnabledProvider(conditionalMode, [this]() {
        return actionsPanel() && actionsPanel()->isRecording();
    });
    registry.setHandler(command_ids::FileAutomateBatch, [this]() { batch().showDialog(); });
    const QString createDroplet = QStringLiteral("file.automate.create.droplet");
    registry.setHandler(createDroplet, [this]() { batch().showDropletDialog(); });
    const auto canPlayAnAction = [this]() {
        ActionsPanel* panel = actionsPanel();
        if (!panel || panel->isPlaying() || panel->isRecording() || batch().running()) {
            return false;
        }
        for (const auto& set : panel->actionLibraryNames()) {
            if (!set.second.isEmpty()) {
                return true;
            }
        }
        return false;
    };
    registry.setEnabledProvider(command_ids::FileAutomateBatch, canPlayAnAction);
    registry.setEnabledProvider(createDroplet, canPlayAnAction);
}

void PicturaMainWindow::showDesignSystemDialog()
{
    if (!designSystemDialog_) {
        designSystemDialog_ = new DesignSystemDialog(this);
    }
    designSystemDialog_->show();
    designSystemDialog_->raise();
    designSystemDialog_->activateWindow();
}

bool runAutoAlign(PicturaMainWindow& window, int projection, bool vignette, bool geometric)
{
    PictureView* view = window.activeView();
    auto* panel = window.findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view || !panel) {
        return false;
    }
    const QStringList paths = window.selectedLayerPaths();
    QStringList moved;
    const bool committed = runCancellableJob(
        &window, PicturaMainWindow::tr("Auto-Align Layers"),
        PicturaMainWindow::tr("Aligning layers…"),
        [&] { return auto_align_start(*view, paths, projection, vignette, geometric); },
        [&] { return auto_align_running(*view); },
        [&] { return auto_align_progress(*view); },
        [&] { auto_align_cancel(*view); },
        [&] {
            moved = auto_align_finish(*view);
            return !moved.isEmpty();
        });
    if (committed) {
        window.selectLayerPath(moved.last());
        panel->selectPaths(moved, moved.last());
    }
    if (const QString notice = auto_align_notice(*view); !notice.isEmpty()) {
        window.statusBar()->showMessage(notice, 8000);
    }
    return committed;
}

bool runAutoBlend(PicturaMainWindow& window, bool stackImages, bool seamless,
                  bool fillTransparent)
{
    PictureView* view = window.activeView();
    auto* panel = window.findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view || !panel) {
        return false;
    }
    const QStringList paths = window.selectedLayerPaths();
    QStringList blended;
    const bool committed = runCancellableJob(
        &window, PicturaMainWindow::tr("Auto-Blend Layers"),
        PicturaMainWindow::tr("Blending layers…"),
        [&] { return auto_blend_start(*view, paths, stackImages, seamless, fillTransparent); },
        [&] { return auto_blend_running(*view); },
        [&] { return auto_blend_progress(*view); },
        [&] { auto_blend_cancel(*view); },
        [&] {
            blended = auto_blend_finish(*view);
            return !blended.isEmpty();
        });
    if (committed) {
        window.selectLayerPath(blended.last());
        panel->selectPaths(blended, blended.last());
    }
    if (const QString notice = auto_blend_error(*view); !notice.isEmpty()) {
        window.statusBar()->showMessage(notice, 8000);
    }
    return committed;
}

} // namespace pictura
