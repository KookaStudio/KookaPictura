// The Edit > Preferences leaves and the dialog they open, lifted out of
// frame.cpp / menu_registrar.cpp to keep them within their size budgets.

#include "frame_includes.h"
#include "import_save_coordinator.h"
#include "menu_set_controller.h"
#include "panels/character_panel.h"
#include "panels/paragraph_panel.h"
#include "accessibility.h"
#include "agent_control.h"
#include "canvas_preferences.h"
#include "api/engine_bridge.h"
#include "api/paint_bridge.h"
#include "api/type_api.h"
#include "frame_update.h"
#include "font_combo.h"
#include "localization.h"
#include "menu_registrar.h"
#include "panels/actions_engine_bridge.h"
#include "preferences_agent_page.h"
#include "preferences_plugins_page.h"
#include "plugin_host.h"
#include "settings_backup.h"
#include "status_readouts.h"
#include "type_key_filter.h"
#include "update_preferences_page.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QStandardPaths>
#include <QtCore/QTimer>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QStatusBar>

namespace pictura {

void PicturaMainWindow::restoreHistoryLog(const Preferences& prefs)
{
    historyLog_ = {
        prefs.historyLogEnabled
            && (prefs.historyLogDestination == 0 || !prefs.historyLogPath.isEmpty()),
        prefs.historyLogDestination,
        prefs.historyLogVerbosity,
        prefs.historyLogPath,
    };
    history_log_configure(historyLog_.enabled, historyLog_.destination,
                          historyLog_.verbosity, historyLog_.path);
    auto* notices = new QTimer(this);
    connect(notices, &QTimer::timeout, this, [this] {
        const QString notice = history_log_take_notice();
        if (!notice.isEmpty()) {
            statusBar()->showMessage(notice, 8000);
        }
    });
    notices->start(250);
}

// The implemented Preferences leaves; the other CS6 panes stay disabled and
// are no-ops (their command-tree enablement is unchanged).
void PicturaMainWindow::registerPreferenceHandlers()
{
    commandRegistry()->setHandler(command_ids::EditPreferencesGeneral,
                          [this]() { showPreferences(PreferencesDialog::kGeneral); });
    commandRegistry()->setHandler(command_ids::EditPreferencesInterface,
                          [this]() { showPreferences(PreferencesDialog::kInterface); });
    commandRegistry()->setHandler(command_ids::EditPreferencesFileHandling,
                          [this]() { showPreferences(PreferencesDialog::kFileHandling); });
    commandRegistry()->setHandler(command_ids::EditPreferencesPerformance,
                          [this]() { showPreferences(PreferencesDialog::kPerformance); });
    commandRegistry()->setHandler(command_ids::EditPreferencesTransparencyGamut,
                          [this]() { showPreferences(PreferencesDialog::kTransparencyGamut); });
    commandRegistry()->setHandler(command_ids::EditPreferencesUnits,
                          [this]() { showPreferences(PreferencesDialog::kUnits); });
    commandRegistry()->setHandler(command_ids::EditPreferencesGuides,
                          [this]() { showPreferences(PreferencesDialog::kGuides); });
    commandRegistry()->setHandler(command_ids::EditPreferencesType,
                          [this]() { showPreferences(PreferencesDialog::kType); });
    commandRegistry()->setHandler(command_ids::EditPreferencesAgentControl,
                          [this]() { showPreferences(PreferencesDialog::kAgentControl); });
    commandRegistry()->setHandler(command_ids::EditPreferencesPlugins,
                          [this]() { showPreferences(PreferencesDialog::kPlugins); });
    // Only an interactive window has one, parented to the frame. A recursive
    // search walks every widget on each command refresh (#1151).
    commandRegistry()->setEnabledProvider(command_ids::EditPreferencesAgentControl, [this]() {
        return findChild<AgentControl*>(QString(), Qt::FindDirectChildrenOnly) != nullptr;
    });
}

void PicturaMainWindow::showPreferences(const QString& page)
{
    if (!preferencesDialog_) {
        preferencesDialog_ = new PreferencesDialog(this);
        connect(preferencesDialog_, &PreferencesDialog::colourCuesChanged, this,
                &PicturaMainWindow::refreshProofState);
        connect(preferencesDialog_, &PreferencesDialog::gamutWarningAppearanceChanged, this,
                [this](int rgb, int opacity) {
                    const auto before = loadPreferences();
                    auto after = before;
                    after.gamutWarningRgb = rgb;
                    after.gamutWarningOpacity = opacity;
                    if (savePreferences(before, after)) {
                        gamutWarningRgb_ = rgb;
                        gamutWarningOpacity_ = opacity;
                        refreshProofState();
                    }
                    preferencesDialog_->setGamutWarningAppearance(
                        gamutWarningRgb_, gamutWarningOpacity_);
                });
        preferencesDialog_->setHistoryLogSettings(historyLog_);
        connect(preferencesDialog_, &PreferencesDialog::historyLogChanged, this,
                [this](const HistoryLogSettings& settings) {
                    historyLog_ = settings;
                    history_log_configure(settings.enabled, settings.destination,
                                          settings.verbosity, settings.path);
                    saveSession();
                });

        const QString savedLanguage = loadPreferences().uiLanguage;
        preferencesDialog_->setLanguageChoices(savedLanguage);
        preferencesDialog_->setLanguageRestartPending(false);
        connect(preferencesDialog_, &PreferencesDialog::languageSelected, this,
                [this](const QString& selection) {
            const auto restoreChoices = [this] {
                preferencesDialog_->setLanguageChoices(loadPreferences().uiLanguage);
                preferencesDialog_->setLanguageRestartPending(false);
            };
            PreparedUiTranslation prepared = prepareUiTranslation(selection);
            const auto before = loadPreferences();
            if (!prepared.ok) {
                restoreChoices();
                preferencesDialog_->showLanguageStatus(prepared.error);
                return;
            }
            auto after = before;
            after.uiLanguage = selection;
            if (!savePreferences(before, after)) {
                restoreChoices();
                preferencesDialog_->showLanguageStatus(QCoreApplication::translate(
                    "PicturaFiles", "The language selection could not be saved."));
                return;
            }
            if (!applyPreparedUiTranslation(std::move(prepared))) {
                savePreferences(after, before);
                restoreChoices();
                preferencesDialog_->showLanguageStatus(QCoreApplication::translate(
                    "PicturaFiles", "The selected language could not be loaded."));
                return;
            }
            preferencesDialog_->setLanguageRestartPending(false);
            preferencesDialog_->showLanguageStatus({});
        });
        connect(preferencesDialog_, &PreferencesDialog::importTranslationRequested, this, [this] {
            const QString path = getOpenFileName(
                preferencesDialog_,
                QCoreApplication::translate("PicturaFiles", "Import Translation"),
                QString(),
                {QCoreApplication::translate("PicturaFiles", "Qt Linguist translations")
                     + QStringLiteral(" (*.ts)")});
            if (path.isEmpty()) {
                return;
            }
            QString error;
            if (importUiTranslation(path, &error).isEmpty()) {
                preferencesDialog_->showLanguageStatus(error);
                return;
            }
            preferencesDialog_->setLanguageChoices(loadPreferences().uiLanguage);
            preferencesDialog_->showLanguageStatus(QCoreApplication::translate(
                "PicturaFiles", "Translation imported. Select it to use it."));
        });
        preferencesDialog_->setShiftKeyForToolSwitch(useShiftKeyForToolSwitch_);
        preferencesDialog_->setOpenDocumentsAsTabs(openDocumentsAsTabs_);
        preferencesDialog_->setShowMenuColors(menuSets_->customization().showColours());
        preferencesDialog_->setFloatingDocumentDocking(floatingDocumentDocking_);
        preferencesDialog_->setZoomResizesWindows(zoomResizesWindows_);
        preferencesDialog_->setFlickPanning(flickPanning_, gpuCompute_ && gpuAvailable_);
        preferencesDialog_->setAutoCollapseIconic(panels_->panelColumn()->autoCollapseIconic());
        preferencesDialog_->setAutoShowHidden(panels_->panelColumn()->autoShowHidden());
        preferencesDialog_->setBrightnessLevel(brightnessLevel_);
        preferencesDialog_->setThemeFamily(themeFamily_);
        preferencesDialog_->setUiScalePercent(uiScalePercent_);
        preferencesDialog_->setPickerChoice(pickerChoice_);
        preferencesDialog_->setGpuCompute(gpuCompute_);
        preferencesDialog_->setMemoryUsagePercent(memory_usage_percent());
        preferencesDialog_->setMemoryCeiling(readMemory().ceiling);
        preferencesDialog_->setHistoryStates(history_states());
        preferencesDialog_->setCacheLevels(cache_levels());
        preferencesDialog_->setScratchVolumes(
            scratch_volumes().split(QLatin1Char('\n'), Qt::SkipEmptyParts));
        {
            PictureView probe;
            preferencesDialog_->setGpuAdapter(probe.gpu_adapter_info().value(0));
        }
        preferencesDialog_->setGpuComputeEnabled(gpuCandidatesAvailable_);
        preferencesDialog_->setTypePlaceholderText(!tools_ || tools_->typePlaceholderText());
        preferencesDialog_->setTypeShowAsianOptions(typePrefs_.showAsianOptions);
        preferencesDialog_->setTypeMiddleEastern(typePrefs_.middleEastern);
        preferencesDialog_->setTypeMissingGlyphProtection(typePrefs_.missingGlyphProtection);
        preferencesDialog_->setTypeUseSmartQuotes(typePrefs_.useSmartQuotes);
        preferencesDialog_->setTypeShowFontNamesInEnglish(typePrefs_.showFontNamesInEnglish);
        preferencesDialog_->setTypeUseEscKeyToCommit(typePrefs_.useEscKeyToCommit);
        if (auto* agent = findChild<AgentControl*>(QString(), Qt::FindDirectChildrenOnly)) {
            preferencesDialog_->addPage(PreferencesDialog::kAgentControl,
                                        new AgentControlPage(agent));
        }
        preferencesDialog_->addPage(PreferencesDialog::kUpdates,
                                    makeUpdatePreferencesPage(*this, preferencesDialog_));
        if (auto* page = preferencesDialog_->pluginsPage()) {
            page->setAdditionalFolder(loadPreferences().additionalPluginsFolder);
            connect(page, &PluginsPreferencesPage::folderChanged, this,
                    [this, page](const QString& folder) {
                        const auto before = loadPreferences();
                        auto after = before;
                        after.additionalPluginsFolder = folder;
                        if (!savePreferences(before, after)) {
                            page->setAdditionalFolder(before.additionalPluginsFolder);
                            pluginHost_->showErrorBanner(
                                tr("The Additional Plug-ins Folder could not be saved."));
                            return;
                        }
                        pluginHost_->configure(after);
                    });
            connect(page, &PluginsPreferencesPage::reloadRequested, this,
                    [this] { pluginHost_->reload(); });
            connect(page, &PluginsPreferencesPage::manageRequested, this,
                    [this] { pluginHost_->openManagerDialog(); });
        }
        connect(preferencesDialog_, &PreferencesDialog::paneSettingsChanged, this,
                &PicturaMainWindow::applyPaneSettings);
        connectRecoveryPreferences(preferencesDialog_);
        connectGuidePreferences(preferencesDialog_);
        connect(preferencesDialog_, &PreferencesDialog::exportSettingsRequested, this, [this]() {
            if (panels_->actionsEngine()) {
                panels_->actionsEngine()->saveLibrary();
            }
            saveSession();
            QString selected;
            const QStringList filters{tr("Pictura Settings (*.json)"), tr("All Files (*)")};
            QString directory = rememberedFileDialogDirectory();
            if (directory.isEmpty()) {
                directory = QStandardPaths::writableLocation(
                    QStandardPaths::DocumentsLocation);
            }
            if (directory.isEmpty()) {
                directory = QDir::homePath();
            }
            QString path = getSaveFileName(this, tr("Export Settings"),
                                           directory + QStringLiteral("/pictura.json"),
                                           filters, &selected);
            if (path.isEmpty()) {
                return;
            }
            if (!path.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
                path += QStringLiteral(".json");
            }
            QString error;
            if (!pictura::exportSettingsFile(path, &error)) {
                QMessageBox::warning(
                    this, tr("Export Settings"),
                    error.isEmpty() ? tr("The settings could not be exported.") : error);
            }
        });
        connect(preferencesDialog_, &PreferencesDialog::importSettingsRequested, this, [this]() {
            if (panels_->actionsEngine()) {
                panels_->actionsEngine()->saveLibrary();
            }
            saveSession();
            const QStringList filters{tr("Pictura Settings (*.json)"), tr("All Files (*)")};
            const QString path =
                getOpenFileName(this, tr("Import Settings"), QString(), filters);
            if (path.isEmpty()) {
                return;
            }
            QString error;
            if (!pictura::importSettingsFile(path, this, &error)) {
                QMessageBox::warning(
                    this, tr("Import Settings"),
                    error.isEmpty() ? tr("The settings could not be imported.") : error);
            }
        });
        connect(preferencesDialog_, &PreferencesDialog::useShiftKeyForToolSwitchChanged,
                this, [this](bool on) {
                    useShiftKeyForToolSwitch_ = on;
                    if (toolbox_) {
                        toolbox_->setShiftKeyForToolSwitch(on);
                    }
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::showMenuColorsChanged, this,
                [this](bool on) {
                    menuSets_->setShowColours(on);
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::openDocumentsAsTabsChanged, this,
                [this](bool on) {
                    openDocumentsAsTabs_ = on;
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::floatingDocumentDockingChanged, this,
                [this](bool on) {
                    floatingDocumentDocking_ = on;
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::zoomResizesWindowsChanged, this,
                [this](bool on) {
                    zoomResizesWindows_ = on;
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::flickPanningChanged, this,
                [this](int mode) {
                    flickPanning_ = mode;
                    applyFlickPanning();
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::autoCollapseIconicChanged, this,
                [this](bool on) { panels_->panelColumn()->setAutoCollapseIconic(on); });
        connect(preferencesDialog_, &PreferencesDialog::autoShowHiddenChanged, this,
                [this](bool on) { panels_->panelColumn()->setAutoShowHidden(on); });
        connect(preferencesDialog_, &PreferencesDialog::brightnessLevelChanged, this,
                [this](int level) {
                    setBrightnessLevel(level);
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::themeFamilyChanged, this,
                [this](int family) { setThemeFamily(family); });
        connect(preferencesDialog_, &PreferencesDialog::uiScalePercentChanged, this,
                [this](int percent) { setUiScalePercent(percent); });
        connect(preferencesDialog_, &PreferencesDialog::pickerChoiceChanged, this,
                [this](int choice) {
                    pickerChoice_ = choice == 1 ? 1 : 0;
                    ColorPickerDialog::setPickerPreference(pickerChoice_);
                    for (const DocEntry* entry : documents_->docs()) {
                        if (entry && entry->view) {
                            pictura::set_picker_choice(*entry->view, pickerChoice_);
                        }
                    }
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::gpuComputeChanged, this,
                &PicturaMainWindow::applyGpuComputePreference);
        connect(preferencesDialog_, &PreferencesDialog::memoryUsagePercentChanged, this,
                [this](int percent) {
                    set_memory_usage_percent(percent);
                    preferencesDialog_->setMemoryCeiling(readMemory().ceiling);
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::historyStatesChanged, this,
                [this](int states) {
                    set_history_states(states);
                    for (const DocEntry* entry : documents_->docs()) {
                        if (entry && entry->view) {
                            apply_history_states(*entry->view);
                        }
                    }
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::cacheLevelsChanged, this,
                [this](int levels) {
                    set_cache_levels(levels);
                    for (const DocEntry* entry : documents_->docs()) {
                        if (entry) {
                            forEachCanvas(*entry, [](ImageView* canvas) { canvas->update(); });
                        }
                    }
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::scratchVolumesChanged, this,
                [this](const QStringList& volumes) {
                    set_scratch_volumes(volumes.join(QLatin1Char('\n')));
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::typePlaceholderTextChanged, this,
                [this](bool on) {
                    if (tools_) {
                        tools_->setTypePlaceholderText(on);
                    }
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::typeShowAsianOptionsChanged, this,
                [this](bool on) { setTypeShowAsianOptions(on); });
        connect(preferencesDialog_, &PreferencesDialog::typeMiddleEasternChanged, this,
                [this](bool on) { setTypeMiddleEastern(on); });
        connect(preferencesDialog_, &PreferencesDialog::typeMissingGlyphProtectionChanged, this,
                [this](bool on) {
                    typePrefs_.missingGlyphProtection = on;
                    pictura::type_api::setMissingGlyphProtection(on);
                    for (const DocEntry* entry : documents_->docs()) {
                        if (entry && entry->view) {
                            pictura::type_api::refreshMissingGlyphProtection(*entry->view);
                        }
                    }
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::typeUseSmartQuotesChanged, this,
                [this](bool on) {
                    typePrefs_.useSmartQuotes = on;
                    pictura::setUseSmartQuotes(on);
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::typeShowFontNamesInEnglishChanged, this,
                [this](bool on) {
                    typePrefs_.showFontNamesInEnglish = on;
                    pictura::setShowFontNamesInEnglish(on);
                    saveSession();
                });
        connect(preferencesDialog_, &PreferencesDialog::typeUseEscKeyToCommitChanged, this,
                [this](bool on) {
                    typePrefs_.useEscKeyToCommit = on;
                    pictura::setEscKeyCommitsText(on);
                    saveSession();
                });
    }
    if (auto* page = preferencesDialog_->pluginsPage()) {
        page->setAdditionalFolder(loadPreferences().additionalPluginsFolder);
    }
    preferencesDialog_->setGamutWarningAppearance(gamutWarningRgb_, gamutWarningOpacity_);
    preferencesDialog_->openOn(page);
}

void PicturaMainWindow::applyPaneSettings()
{
    const Preferences prefs = loadPreferences();
    accessibility::configure(prefs);
    configureCanvasPreferences(prefs);
    Theme::setTextDropShadows(prefs.textDropShadows);
    importSave_->setAutoUpdateDocuments(prefs.autoUpdateDocuments);
    const auto before = screenModeColors_;
    screenModeColors_ = preferredCanvasColors(prefs);
    if (screenModeColors_ != before) {
        canvasColorIndex_ = 0;
    }
    for (const DocWindow* window : documents_->windows()) {
        if (window->canvas) {
            window->canvas->setCanvasColor(
                canvasColorForIndex(screenMode_ == ScreenMode::Standard ? canvasColorIndex_ : 0));
            window->canvas->update();
        }
    }
    if (recentFiles().size() > prefs.recentFileCount) {
        setRecentFiles(recentFiles());
    }
    if (optionsBar_) {
        optionsBar_->refreshDocumentFacts();
    }
    if (panels_ && panels_->characterPanel()) {
        panels_->characterPanel()->refresh();
    }
}

void PicturaMainWindow::wireTypeRuntime(MenuRegistrar::Runtime& runtime)
{
    runtime.typeShowAsianOptions = [this]() { return typePrefs_.showAsianOptions; };
    runtime.setTypeShowAsianOptions = [this](bool on) { setTypeShowAsianOptions(on); };
    runtime.typeMiddleEastern = [this]() { return typePrefs_.middleEastern; };
    runtime.setTypeMiddleEastern = [this](bool on) { setTypeMiddleEastern(on); };
    runtime.fontPreviewSize = [this]() { return fontPreviewSize_; };
    runtime.setFontPreviewSize = [this](int size) { setFontPreviewSize(size); };
    runtime.typeDefaultsJson = [this]() { return typeDefaultsJson_; };
    runtime.setTypeDefaultsJson
        = [this](const QString& json) { typeDefaultsJson_ = json; saveSession(); };
}

void PicturaMainWindow::loadTypePreferences(const Preferences& prefs)
{
    applyTextGamma(prefs.textGammaEnabled, prefs.textGamma);
    typePrefs_.showAsianOptions = prefs.typeShowAsianOptions;
    typePrefs_.middleEastern = prefs.typeMiddleEastern;
    fontPreviewSize_ = prefs.fontPreviewSize;
    pictura::setFontPreviewSize(fontPreviewSize_);
    typeDefaultsJson_ = prefs.typeDefaults;
    typePrefs_.missingGlyphProtection = prefs.typeMissingGlyphProtection;
    type_api::setMissingGlyphProtection(typePrefs_.missingGlyphProtection);
    typePrefs_.useSmartQuotes = prefs.typeUseSmartQuotes;
    pictura::setUseSmartQuotes(typePrefs_.useSmartQuotes);
    typePrefs_.showFontNamesInEnglish = prefs.typeShowFontNamesInEnglish;
    pictura::setShowFontNamesInEnglish(typePrefs_.showFontNamesInEnglish);
    typePrefs_.useEscKeyToCommit = prefs.typeUseEscKeyToCommit;
    pictura::setEscKeyCommitsText(typePrefs_.useEscKeyToCommit);
}

void PicturaMainWindow::setTypeShowAsianOptions(bool on)
{
    typePrefs_.showAsianOptions = on;
    if (preferencesDialog_) {
        preferencesDialog_->setTypeShowAsianOptions(on);
    }
    if (panels_ && panels_->characterPanel()) {
        panels_->characterPanel()->setShowAsianOptions(on);
    }
    saveSession();
}

void PicturaMainWindow::setTypeMiddleEastern(bool on)
{
    typePrefs_.middleEastern = on;
    if (preferencesDialog_) {
        preferencesDialog_->setTypeMiddleEastern(on);
    }
    if (panels_ && panels_->paragraphPanel()) {
        panels_->paragraphPanel()->setMiddleEastern(on);
    }
    saveSession();
}

void PicturaMainWindow::setFontPreviewSize(int size)
{
    fontPreviewSize_ = qBound(0, size, 5);
    pictura::setFontPreviewSize(fontPreviewSize_);
    saveSession();
}

} // namespace pictura
