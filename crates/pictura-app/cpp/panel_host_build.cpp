#include "panel_host.h"
#include "preferences.h"

#include "api/document_api.h"
#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "color_picker_dialog.h"
#include "commands.h"
#include "dialogs.h"
#include "document_registry.h"
#include "document_window.h"
#include "image_view.h"
#include "command_ids.h"
#include "fill_layer_editor.h"
#include "icons.h"
#include "panels/actions_engine_bridge.h"
#include "panels/actions_panel.h"
#include "panels/adjustments_panel.h"
#include "panels/brush_panel.h"
#include "panels/channels_panel.h"
#include "panels/character_panel.h"
#include "panels/character_styles_panel.h"
#include "panels/clone_source_panel.h"
#include "panels/color_panel.h"
#include "panels/files_panel.h"
#include "panels/glyphs_panel.h"
#include "panels/histogram_panel.h"
#include "panels/history_panel.h"
#include "panels/info_panel.h"
#include "panels/layer_comps_panel.h"
#include "panels/layers_panel.h"
#include "panels/measurement_log_panel.h"
#include "panels/navigator_panel.h"
#include "panels/notes_panel.h"
#include "panels/panel_group.h"
#include "panels/paragraph_panel.h"
#include "panels/paragraph_styles_panel.h"
#include "panels/paths_panel.h"
#include "panels/placeholder_panel.h"
#include "panels/properties_panel.h"
#include "panels/styles_panel.h"
#include "panels/swatches_panel.h"
#include "panels/tool_presets_panel.h"
#include "preset_store.h"
#include "session.h"

#include <QtCore/QDebug>
#include <QtCore/QJsonDocument>
#include <QtWidgets/QApplication>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>

namespace pictura {

QList<PanelGroup*> PanelHost::buildPanels(const SessionState& state, const Preferences& prefs)
{
    buildingPanels_ = true;
    layersPanel_ = new LayersPanel(colorState_, shell_);
    layersPanel_->setObjectName(QStringLiteral("layersPanel"));
    layersPanel_->setCommandRegistry(commands_);

    historyPanel_ = new HistoryPanel(shell_);
    historyPanel_->setObjectName(QStringLiteral("historyPanel"));
    historyPanel_->setCommandRegistry(commands_);

    navigatorPanel_ = new NavigatorPanel(shell_);
    navigatorPanel_->setObjectName(QStringLiteral("navigatorPanel"));
    setPanelMenuHook(QStringLiteral("navigatorPanel"),
                     [this](QMenu* menu) { navigatorPanel_->updatePanelMenu(menu); });

    colorPanel_ = new ColorPanel(colorState_, shell_);
    colorPanel_->setObjectName(QStringLiteral("colorPanel"));

    swatchesPanel_ = new SwatchesPanel(colorState_, shell_);
    swatchesPanel_->setObjectName(QStringLiteral("swatchesPanel"));
    ColorPickerDialog::setDefaultSwatchGrid(swatchesPanel_->grid());
    swatchesPanel_->attachPresetStore(PresetStore::current());
    connect(swatchesPanel_->grid(), &SwatchGrid::foregroundPicked, this, [this](const QColor& color) {
        if (PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr) {
            apply_swatch_to_selected_layers(*view, color.rgba());
        }
    });
    setPanelMenuHook(QStringLiteral("swatchesPanel"),
                     [this](QMenu* menu) { swatchesPanel_->updatePanelMenu(menu); });

    toolPresetsPanel_ = new ToolPresetsPanel(shell_);
    toolPresetsPanel_->setObjectName(QStringLiteral("toolPresetsPanel"));
    toolPresetsPanel_->attachPresetStore(PresetStore::current());
    setPanelMenuHook(QStringLiteral("toolPresetsPanel"),
                     [this](QMenu* menu) { toolPresetsPanel_->updatePanelMenu(menu); });

    infoPanel_ = new InfoPanel(shell_);
    infoPanel_->setObjectName(QStringLiteral("infoPanel"));
    setPanelMenuHook(QStringLiteral("infoPanel"),
                     [this](QMenu* menu) { infoPanel_->updatePanelMenu(menu); });

    histogramPanel_ = new HistogramPanel(shell_);
    histogramPanel_->setObjectName(QStringLiteral("histogramPanel"));
    setPanelMenuHook(QStringLiteral("histogramPanel"),
                     [this](QMenu* menu) { histogramPanel_->updatePanelMenu(menu); });

    gradientsPanel_ = new PlaceholderPanel(QStringLiteral("Gradients"), QString(), shell_);
    gradientsPanel_->setObjectName(QStringLiteral("gradientsPanel"));

    patternsPanel_ = new PlaceholderPanel(QStringLiteral("Patterns"), QString(), shell_);
    patternsPanel_->setObjectName(QStringLiteral("patternsPanel"));

    notesPanel_ = new NotesPanel(shell_);
    notesPanel_->setObjectName(QStringLiteral("notesPanel"));

    propertiesPanel_ = new PropertiesPanel(shell_);
    propertiesPanel_->setObjectName(QStringLiteral("propertiesPanel"));
    propertiesPanel_->setCommandRegistry(commands_);
    propertiesPanel_->dynamicTextForTest()->setCommandRegistry(commands_);
    connect(propertiesPanel_, &PropertiesPanel::adjustmentTargetRequested,
            layersPanel_, &LayersPanel::selectAdjustmentTarget);
    connect(layersPanel_, &LayersPanel::thumbnailActivated,
            propertiesPanel_, &PropertiesPanel::thumbnailActivated);
    connect(propertiesPanel_, &PropertiesPanel::modeRequested, this,
            [this](const QString& mode) {
                if (hooks_.convertImageMode) {
                    hooks_.convertImageMode(mode);
                }
            });
    connect(propertiesPanel_, &PropertiesPanel::depthRequested, this,
            [this](int depth) {
                if (hooks_.convertImageDepth) {
                    hooks_.convertImageDepth(depth);
                }
            });
    setPanelMenuHook(QStringLiteral("propertiesPanel"),
                     [this](QMenu* menu) { propertiesPanel_->updatePanelMenu(menu); });

    adjustmentsPanel_ = new AdjustmentsPanel(shell_);
    adjustmentsPanel_->setObjectName(QStringLiteral("adjustmentsPanel"));
    // The grid is a launcher: an adjustment icon creates the layer (through the
    // New Layer dialog when Alt-clicked), and the engine selects the created
    // layer so the Properties panel opens its controls.
    connect(adjustmentsPanel_, &AdjustmentsPanel::adjustmentRequested, this,
            [this](const QString& kind, bool withDialog) {
                if (!layersPanel_ || !hooks_.activeView || !hooks_.activeView()) {
                    return;
                }
                layersPanel_->createAdjustment(kind, withDialog);
            });
    // Fill icons are the quick-add path: create with defaults, then open the
    // type editor on the new layer.
    connect(adjustmentsPanel_, &AdjustmentsPanel::fillRequested, this,
            [this](const QString& type) {
                PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr;
                if (!view) {
                    return;
                }
                FillLayerCreation created;
                if (!createFillLayerFromDialog(*view, type, colorState_->foreground(), shell_,
                                              false, &created)) {
                    return;
                }
                const char* id = type == QLatin1String("gradient")
                    ? command_ids::LayerNewFillGradient
                    : type == QLatin1String("pattern")
                          ? command_ids::LayerNewFillPattern
                          : command_ids::LayerNewFillSolidColor;
                CommandParams command;
                command.values.insert(QStringLiteral("kind"), created.kind);
                command.values.insert(QStringLiteral("payload"), created.payload);
                command.values.insert(QStringLiteral("name"), created.name);
                command.values.insert(QStringLiteral("color"), created.color);
                command.values.insert(QStringLiteral("blend"), created.blend);
                command.values.insert(QStringLiteral("opacity"), created.opacity);
                command.values.insert(QStringLiteral("clipping"), created.clipping);
                if (commands_) {
                    commands_->recordCommand(QString::fromLatin1(id), command);
                }
            });

    channelsPanel_ = new ChannelsPanel(shell_);
    channelsPanel_->setObjectName(QStringLiteral("channelsPanel"));
    channelsPanel_->setLegacyChannelShortcuts(prefs.legacyChannelShortcuts);
    adjustmentsPanel_->setChannelsPanel(channelsPanel_);
    layersPanel_->setChannelsPanel(channelsPanel_);
    connect(channelsPanel_, &ChannelsPanel::compositeChannelChanged, this, [this]() {
        adjustmentsPanel_->updateSelectiveColorAvailability();
        layersPanel_->updateSelectiveColorAvailability();
        if (commands_) {
            static const QString imageCommand = commandIdForPath(
                {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Selective Color")});
            static const QString layerCommand = commandIdForPath(
                {QStringLiteral("Layer"), QStringLiteral("New Adjustment Layer"), QStringLiteral("Selective Color")});
            commands_->applyState(commands_->action(imageCommand));
            commands_->applyState(commands_->action(layerCommand));
        }
    });
    // Channel visibility follows the active document; the panel resets it on a
    // document switch, so applying it to every window's canvas keeps them in
    // step.
    connect(channelsPanel_, &ChannelsPanel::channelMaskChanged, this, [this](int mask) {
        if (!documents_) {
            return;
        }
        for (const DocWindow* window : documents_->windows()) {
            if (window->canvas) {
                window->canvas->setChannelMask(mask);
            }
        }
    });
    connect(channelsPanel_, &ChannelsPanel::channelTargetChanged, this, [this]() {
        if (commands_) {
            commands_->refresh();
        }
    });
    connect(channelsPanel_, &ChannelsPanel::channelMaskChanged, this, [this](int) {
        if (commands_) {
            commands_->refresh();
        }
    });
    connect(channelsPanel_, &ChannelsPanel::saveOptionsRequested, this, [this]() {
        if (hooks_.saveSelectionOptions) {
            hooks_.saveSelectionOptions();
        }
    });
    connect(channelsPanel_, &ChannelsPanel::alphaVisibilityChanged, this, [this]() {
        if (hooks_.alphaVisibilityChanged) {
            hooks_.alphaVisibilityChanged();
        }
    });
    connect(channelsPanel_, &ChannelsPanel::channelOptionsRequested, this, [this]() {
        if (hooks_.channelOptionsRequested) {
            hooks_.channelOptionsRequested();
        }
    });

    pathsPanel_ = new PathsPanel(shell_);
    pathsPanel_->setObjectName(QStringLiteral("pathsPanel"));
    setPanelMenuHook(QStringLiteral("pathsPanel"),
                     [this](QMenu* menu) { pathsPanel_->updatePanelMenu(menu); });

    layerCompsPanel_ = new LayerCompsPanel(shell_);
    layerCompsPanel_->setObjectName(QStringLiteral("layerCompsPanel"));
    setPanelMenuHook(QStringLiteral("layerCompsPanel"),
                     [this](QMenu* menu) { layerCompsPanel_->updatePanelMenu(menu); });

    buildMeasurementLogFooter();

    actionsPanel_ = new ActionsPanel(shell_);
    actionsPanel_->setObjectName(QStringLiteral("actionsPanel"));
    wireActionsPanel(state);

    // `Styles` takes the former Gradients/Patterns tab slot in the default set.
    stylesPanel_ = new StylesPanel(shell_);
    stylesPanel_->setObjectName(QStringLiteral("stylesPanel"));
    stylesPanel_->attachPresetStore(PresetStore::current());
    setPanelMenuHook(QStringLiteral("stylesPanel"),
                     [this](QMenu* menu) { stylesPanel_->updatePanelMenu(menu); });
    layersPanel_->installStyleDrops();

    filesPanel_ = new FilesPanel(shell_);
    filesPanel_->setObjectName(QStringLiteral("filesPanel"));
    connect(filesPanel_, &FilesPanel::openRequested, this, [this](const QStringList& paths) {
        if (hooks_.openFiles) {
            hooks_.openFiles(paths);
        }
    });
    connect(filesPanel_, &FilesPanel::placeRequested, this, [this](const QStringList& paths) {
        if (hooks_.placeFiles) {
            hooks_.placeFiles(paths);
        }
    });
    connect(filesPanel_, &FilesPanel::openAsSmartObjectRequested, this, [this](const QString& path) {
        if (hooks_.openAsSmartObject) {
            hooks_.openAsSmartObject(path);
        }
    });
    connect(filesPanel_, &FilesPanel::revealRequested, this, [this](const QString& path) {
        if (hooks_.revealInFileManager) {
            hooks_.revealInFileManager(path);
        }
    });
    connect(filesPanel_, &FilesPanel::statusMessage, this, [this](const QString& message) {
        if (hooks_.showStatus) {
            hooks_.showStatus(message, 6000);
        }
    });

    brushPanel_ = new BrushPanel(shell_);
    brushPanel_->setObjectName(QStringLiteral("brushPanel"));
    brushPresetsPanel_ = new QWidget(shell_);
    brushPresetsPanel_->setObjectName(QStringLiteral("brushPresetsPanel"));

    cloneSourcePanel_ = new CloneSourcePanel(shell_);
    cloneSourcePanel_->setObjectName(QStringLiteral("cloneSourcePanel"));

    characterPanel_ = new CharacterPanel(shell_);
    characterPanel_->setObjectName(QStringLiteral("characterPanel"));
    characterPanel_->setShowAsianOptions(prefs.typeShowAsianOptions);
    paragraphPanel_ = new ParagraphPanel(shell_);
    paragraphPanel_->setObjectName(QStringLiteral("paragraphPanel"));
    paragraphPanel_->setCommandRegistry(commands_);
    paragraphPanel_->setMiddleEastern(prefs.typeMiddleEastern);
    characterPanel_->setCommandRegistry(commands_);

    glyphsPanel_ = new GlyphsPanel(shell_);
    glyphsPanel_->setObjectName(QStringLiteral("glyphsPanel"));

    paragraphStylesPanel_ = new ParagraphStylesPanel(shell_);
    paragraphStylesPanel_->setObjectName(QStringLiteral("paragraphStylesPanel"));
    paragraphStylesPanel_->setCommandRegistry(commands_);
    characterStylesPanel_ = new CharacterStylesPanel(shell_);
    characterStylesPanel_->setObjectName(QStringLiteral("characterStylesPanel"));
    characterStylesPanel_->setCommandRegistry(commands_);

    // Content widgets, not docks: the PanelColumn hosts them. Registering the
    // objectNames keeps the Window menu and the duplicate-name guard working.
    registerPanel(layersPanel_, Qt::RightDockWidgetArea);
    registerPanel(historyPanel_, Qt::RightDockWidgetArea);
    registerPanel(navigatorPanel_, Qt::RightDockWidgetArea);
    registerPanel(colorPanel_, Qt::RightDockWidgetArea);
    registerPanel(swatchesPanel_, Qt::RightDockWidgetArea);
    registerPanel(toolPresetsPanel_, Qt::RightDockWidgetArea);
    registerPanel(stylesPanel_, Qt::RightDockWidgetArea);
    registerPanel(infoPanel_, Qt::RightDockWidgetArea);
    registerPanel(histogramPanel_, Qt::RightDockWidgetArea);
    registerPanel(gradientsPanel_, Qt::RightDockWidgetArea);
    registerPanel(patternsPanel_, Qt::RightDockWidgetArea);
    registerPanel(notesPanel_, Qt::RightDockWidgetArea);
    registerPanel(propertiesPanel_, Qt::RightDockWidgetArea);
    registerPanel(adjustmentsPanel_, Qt::RightDockWidgetArea);
    registerPanel(channelsPanel_, Qt::RightDockWidgetArea);
    registerPanel(pathsPanel_, Qt::RightDockWidgetArea);
    registerPanel(layerCompsPanel_, Qt::RightDockWidgetArea);
    registerPanel(actionsPanel_, Qt::RightDockWidgetArea);
    registerPanel(brushPanel_, Qt::RightDockWidgetArea);
    registerPanel(brushPresetsPanel_, Qt::RightDockWidgetArea);
    registerPanel(cloneSourcePanel_, Qt::RightDockWidgetArea);
    registerPanel(characterPanel_, Qt::RightDockWidgetArea);
    registerPanel(paragraphPanel_, Qt::RightDockWidgetArea);
    registerPanel(glyphsPanel_, Qt::RightDockWidgetArea);
    registerPanel(paragraphStylesPanel_, Qt::RightDockWidgetArea);
    registerPanel(characterStylesPanel_, Qt::RightDockWidgetArea);
    registerPanel(filesPanel_, Qt::RightDockWidgetArea);

    // CS6 Essentials groups and order. The tab text is the panel title and the
    // tab icon reuses the panel's `window.panels.<name>` asset.
    auto addPanel = [](PanelGroup* group, QWidget* panel, const QString& title,
                       const QString& iconId) {
        group->addPanel(panel, title, pictura::icon(iconId));
    };
    // A fresh session is regrouped into the Essentials layout right after
    // (applyFreshSessionDefault), so its groups are staged rather than laid out
    // in the column only to be taken apart again.
    const bool freshLayout = !sessionHasPanelLayout(state);
    QList<PanelGroup*> staged;
    auto attachGroup = [this, freshLayout, &staged](PanelGroup* group) {
        if (freshLayout) {
            staged.append(group);
        } else {
            panelColumn_->addGroup(group);
        }
    };

    auto* colorGroup = new PanelGroup(shell_);
    addPanel(colorGroup, colorPanel_, tr("Color"), QString::fromLatin1(command_ids::WindowPanelsColor));
    addPanel(colorGroup, swatchesPanel_, tr("Swatches"),
             QString::fromLatin1(command_ids::WindowPanelsSwatches));
    addPanel(colorGroup, stylesPanel_, tr("Styles"), QStringLiteral("window.panels.styles"));
    attachGroup(colorGroup);

    // Properties folds into the Adjustments group; its tab starts hidden.
    auto* adjustmentsGroup = new PanelGroup(shell_);
    addPanel(adjustmentsGroup, adjustmentsPanel_, tr("Adjustments"),
             QString::fromLatin1(command_ids::WindowPanelsAdjustments));
    addPanel(adjustmentsGroup, propertiesPanel_, tr("Properties"),
             QString::fromLatin1(command_ids::WindowPanelsProperties));
    attachGroup(adjustmentsGroup);

    auto* layersGroup = new PanelGroup(shell_);
    addPanel(layersGroup, layersPanel_, tr("Layers"),
             QString::fromLatin1(command_ids::WindowPanelsLayers));
    addPanel(layersGroup, channelsPanel_, tr("Channels"),
             QString::fromLatin1(command_ids::WindowPanelsChannels));
    addPanel(layersGroup, pathsPanel_, tr("Paths"),
             QString::fromLatin1(command_ids::WindowPanelsPaths));
    attachGroup(layersGroup);

    auto* navigatorGroup = new PanelGroup(shell_);
    addPanel(navigatorGroup, navigatorPanel_, tr("Navigator"),
             QString::fromLatin1(command_ids::WindowPanelsNavigator));
    addPanel(navigatorGroup, histogramPanel_, tr("Histogram"),
             QString::fromLatin1(command_ids::WindowPanelsHistogram));
    addPanel(navigatorGroup, infoPanel_, tr("Info"),
             QString::fromLatin1(command_ids::WindowPanelsInfo));
    attachGroup(navigatorGroup);

    // Iconic single-panel groups.
    auto* historyGroup = new PanelGroup(shell_);
    addPanel(historyGroup, historyPanel_, tr("History"),
             QString::fromLatin1(command_ids::WindowPanelsHistory));
    attachGroup(historyGroup);

    auto* actionsGroup = new PanelGroup(shell_);
    addPanel(actionsGroup, actionsPanel_, tr("Actions"),
             QString::fromLatin1(command_ids::WindowPanelsActions));
    attachGroup(actionsGroup);
    setPanelMenuHook(QStringLiteral("actionsPanel"),
                     [this](QMenu* menu) { actionsPanel_->updatePanelMenu(menu); });
    actionsPanel_->applySessionState(state);
    constexpr int kActionsDefaultRevision = 13;
    if (state.actionsDefaultRevision < kActionsDefaultRevision) {
        if (actionsEngine_) {
            actionsEngine_->upgradeDefaultActions(state.actionsDefaultRevision);
        }
        actionsPanel_->setActionsDefaultRevision(kActionsDefaultRevision);
    }

    // Kept registered and Window-menu reachable, but out of the default groups.
    auto* overflowGroup = new PanelGroup(shell_);
    addPanel(overflowGroup, gradientsPanel_, tr("Gradients"),
             QString::fromLatin1(command_ids::WindowPanelsGradients));
    addPanel(overflowGroup, patternsPanel_, tr("Patterns"),
             QString::fromLatin1(command_ids::WindowPanelsPatterns));
    addPanel(overflowGroup, notesPanel_, tr("Notes"),
             QString::fromLatin1(command_ids::WindowPanelsNotes));
    // The painting panels open from Window > Panels or an options-bar toggle.
    addPanel(overflowGroup, brushPanel_, tr("Brush"),
             QString::fromLatin1(command_ids::WindowPanelsBrush));
    addPanel(overflowGroup, brushPresetsPanel_, tr("Brush Presets"),
             QStringLiteral("window.panels.brush.presets"));
    addPanel(overflowGroup, cloneSourcePanel_, tr("Clone Source"),
             QString::fromLatin1(command_ids::WindowPanelsCloneSource));
    addPanel(overflowGroup, toolPresetsPanel_, tr("Tool Presets"),
             QString::fromLatin1(command_ids::WindowPanelsToolPresets));
    addPanel(overflowGroup, layerCompsPanel_, tr("Layer Comps"),
             QStringLiteral("window.panels.layer.comps"));
    addPanel(overflowGroup, filesPanel_, tr("Files"), QStringLiteral("file.open"));
    attachGroup(overflowGroup);

    // CS6 docks Character and Paragraph as one group, opened from the Window
    // or Type menu or the Type options bar's panel toggle; Glyphs (post-CS6)
    // joins them.
    auto* typeGroup = new PanelGroup(shell_);
    addPanel(typeGroup, characterPanel_, tr("Character"),
             QString::fromLatin1(command_ids::WindowPanelsCharacter));
    setPanelMenuHook(QStringLiteral("characterPanel"),
                     [this](QMenu* menu) { characterPanel_->updatePanelMenu(menu); });
    addPanel(typeGroup, paragraphPanel_, tr("Paragraph"),
             QString::fromLatin1(command_ids::WindowPanelsParagraph));
    setPanelMenuHook(QStringLiteral("paragraphPanel"),
                     [this](QMenu* menu) { paragraphPanel_->updatePanelMenu(menu); });
    addPanel(typeGroup, glyphsPanel_, tr("Glyphs"),
             QString::fromLatin1(command_ids::WindowPanelsGlyphs));
    addPanel(typeGroup, paragraphStylesPanel_, tr("Paragraph Styles"),
             QString::fromLatin1(command_ids::WindowPanelsParagraph));
    addPanel(typeGroup, characterStylesPanel_, tr("Character Styles"),
             QString::fromLatin1(command_ids::WindowPanelsCharacterStyles));
    attachGroup(typeGroup);

    // Default visibility matches the pre-M41 layout: Color/Swatches/Styles,
    // Adjustments, Layers/Channels/Paths and Navigator/Histogram/Info visible;
    // History, Actions and the overflow panels hidden.
    panelColumn_->showPanel(QStringLiteral("historyPanel"), false);
    panelColumn_->showPanel(QStringLiteral("actionsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("propertiesPanel"), false);
    panelColumn_->showPanel(QStringLiteral("gradientsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("patternsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("notesPanel"), false);
    panelColumn_->showPanel(QStringLiteral("brushPanel"), false);
    panelColumn_->showPanel(QStringLiteral("brushPresetsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("cloneSourcePanel"), false);
    panelColumn_->showPanel(QStringLiteral("toolPresetsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("glyphsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("characterPanel"), false);
    panelColumn_->showPanel(QStringLiteral("paragraphPanel"), false);
    panelColumn_->showPanel(QStringLiteral("paragraphStylesPanel"), false);
    panelColumn_->showPanel(QStringLiteral("characterStylesPanel"), false);
    panelColumn_->showPanel(QStringLiteral("layerCompsPanel"), false);
    panelColumn_->showPanel(QStringLiteral("filesPanel"), false);

    // Layers establishes the active target before its dependents read it.
    contents_ = {
        {layersPanel_, "cxx_layersPanel_refresh", true},
        {historyPanel_, "cxx_historyPanel_refresh", true},
        {navigatorPanel_, "cxx_navigatorPanel_refresh"},
        {infoPanel_, "cxx_infoPanel_refresh"},
        {propertiesPanel_, "cxx_propertiesPanel_refresh"},
        {adjustmentsPanel_, "cxx_adjustmentsPanel_refresh"},
        {channelsPanel_, "cxx_channelsPanel_refresh"},
        {characterPanel_, "cxx_characterPanel_refresh"},
        {paragraphPanel_, "cxx_paragraphPanel_refresh"},
        {paragraphStylesPanel_, "cxx_paragraphStylesPanel_refresh"},
        {characterStylesPanel_, "cxx_characterStylesPanel_refresh"},
        {notesPanel_, "cxx_notesPanel_refresh"},
        {pathsPanel_, "cxx_pathsPanel_refresh"},
        {layerCompsPanel_, "cxx_layerCompsPanel_refresh", true},
        {histogramPanel_, "cxx_histogramPanel_refresh"},
        {stylesPanel_, "cxx_stylesPanel_refresh"},
    };
    wireStaticPanels();
    buildingPanels_ = false;
    return staged;
}

void PanelHost::buildMeasurementLogFooter()
{
    if (!documentSplitter_) {
        return;
    }
    footerColumn_ = new PanelColumn(documentSplitter_);
    footerColumn_->setObjectName(QStringLiteral("workspaceFooter"));
    footerColumn_->setHost(this);
    footerColumn_->configureFooter();
    footerColumn_->hide();
    wirePanelColumn(footerColumn_);

    auto* group = new PanelGroup(footerColumn_);
    measurementLogPanel_ = new MeasurementLogPanel(group);
    measurementLogPanel_->setRecordAction(commands_->action(command_ids::ImageAnalysisRecordMeasurements));
    registerPanel(measurementLogPanel_, Qt::BottomDockWidgetArea);
    group->addPanel(measurementLogPanel_, tr("Measurement Log"),
                    pictura::icon(QString::fromLatin1(command_ids::WindowPanelsMeasurementLog)));
    footerColumn_->addGroup(group);
    connect(measurementLogPanel_, &MeasurementLogPanel::autoDisplayChanged,
            this, &PanelHost::requestSessionSave);
    connect(documentSplitter_, &QSplitter::splitterMoved, this, [this] {
        if (footerColumn_->isVisible()) {
            measurementLogHeight_ = footerColumn_->height();
            scheduleSessionSave();
        }
    });
    documentSplitter_->addWidget(footerColumn_);
    panelLayout_.insert(panelColumns().size(), footerColumn_, PanelSide::Right);
    documentSplitter_->setStretchFactor(1, 0);
    footerColumn_->showPanel(measurementLogPanel_->objectName(), false);
}

void PanelHost::wireActionsPanel(const SessionState& state)
{
    if (actionsEngine_) {
        set_active_actions_engine(actionsEngine_);
        actionsPanel_->setEngine(actionsEngine_);
        const bool libraryLoaded = actionsEngine_->loadLibrary();
        const QString libraryError = actionsEngine_->lastError();
        if (!libraryLoaded || !libraryError.isEmpty()) {
            const QString message =
                libraryError.isEmpty()
                    ? tr("The Actions library could not be loaded.")
                    : tr("The Actions library could not be loaded: %1").arg(libraryError);
            qWarning().noquote() << message;
            if (hooks_.showStatus) {
                hooks_.showStatus(message, 10000);
            }
        }
        connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
            if (actionsEngine_) {
                actionsEngine_->saveLibrary();
            }
        });
    }
    actionsPanel_->setRegistry(commands_);
    actionsPanel_->setPathSelectionProvider([this]() -> QString {
        if (!pathsPanel_ || !pathsPanel_->listForTest()) {
            return QString();
        }
        QListWidgetItem* item = pathsPanel_->listForTest()->currentItem();
        return item ? item->text() : QString();
    });
    actionsPanel_->setStopHandler([this](const QString& message, bool allowContinue) {
        QMessageBox box(QMessageBox::Information, tr("Stop"), message, QMessageBox::NoButton,
                        shell_);
        QPushButton* proceed =
            box.addButton(allowContinue ? tr("Continue") : tr("OK"), QMessageBox::AcceptRole);
        box.addButton(tr("Cancel"), QMessageBox::RejectRole);
        box.setDefaultButton(proceed);
        runDialog(box, shell_);
        return box.clickedButton() == proceed;
    });
    actionsPanel_->setToolStepExecutor([this](const QJsonObject& payload) {
        PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr;
        if (!view || !view->has_document()) {
            return false;
        }
        const QString json =
            QString::fromUtf8(QJsonDocument(payload).toJson(QJsonDocument::Compact));
        return pictura::replay_tool_stroke(*view, json);
    });
    actionsPanel_->setDocumentFactsProvider([this]() {
        ActionsPanel::DocumentFacts facts;
        PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr;
        if (!view || !view->has_document()) {
            return facts;
        }
        facts.present = true;
        facts.square = view->document_width() == view->document_height();
        facts.mode = image_mode(*view);
        facts.hasSelection = view->has_selection();
        return facts;
    });
    actionsPanel_->setPathStepExecutor([this](const QString& name) {
        PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr;
        if (!view || !view->has_document()) {
            return false;
        }
        const int count = paths_saved_count(*view);
        for (int i = 0; i < count; ++i) {
            if (paths_saved_name(*view, i) == name) {
                return paths_set_active(*view, i);
            }
        }
        return false;
    });
    connect(actionsPanel_, &ActionsPanel::errorOccurred, this, [this](const QString& message) {
        if (hooks_.showStatus) {
            hooks_.showStatus(message, 8000);
        }
    });
    connect(actionsPanel_, &ActionsPanel::functionKeyWarning, this,
            [this](const QString& message) {
                if (hooks_.showStatus) {
                    hooks_.showStatus(message, 8000);
                }
            });
}

void PanelHost::wireStaticPanels()
{
    // Layers row content edit: make the clicked row current, then open the fill
    // editor or the Layer Content Options command.
    connect(layersPanel_, &LayersPanel::editContentRequested, this, [this](const QString& path) {
        PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr;
        if (layersPanel_ && !path.isEmpty() && view) {
            layersPanel_->selectPaths(QStringList{path}, path);
        }
        if (view && layer_is_editable_fill(*view, path)) {
            openFillLayerEditor(*view, path, shell_);
            return;
        }
        if (commands_) {
            commands_->dispatch(QString::fromLatin1(command_ids::LayerContentOptions));
        }
    });
    // Edit Smart Filter… on a filter row reopens that filter's own dialog.
    connect(layersPanel_, &LayersPanel::smartFilterEditRequested, this,
            [this](const QString& path, int index) {
                PictureView* view = hooks_.activeView ? hooks_.activeView() : nullptr;
                if (!view || !commands_) {
                    return;
                }
                if (layersPanel_) {
                    layersPanel_->selectPaths(QStringList{path}, path);
                }
                switch (layer_smart_filter_edit_kind(*view, path, index)) {
                case 1:
                    commands_->dispatch(QString::fromLatin1(command_ids::FilterPicturaRaw));
                    break;
                case 2:
                    commands_->dispatch(QString::fromLatin1(command_ids::FilterLensCorrection));
                    break;
                case 3:
                case 4:
                case 5:
                    if (hooks_.editSmartFilter) {
                        hooks_.editSmartFilter(path, index);
                    }
                    break;
                default:
                    break;
                }
            });

    connect(layersPanel_, &LayersPanel::editTargetChanged, this,
            &PanelHost::layerEditTargetChanged);
    connect(layersPanel_, &LayersPanel::selectionChanged, this, [this] {
        // A bind or full pass already visits every dependent in target order.
        if (refreshingDock_) {
            registryRefreshPending_ = true;
            emit layerSelectionChanged();
            return;
        }
        if (propertiesPanel_) {
            propertiesPanel_->refresh();
        }
        if (infoPanel_) {
            infoPanel_->refresh();
        }
        if (commands_ && (!contentInvalidated_ || !layersPanel_->refreshInProgress())) {
            // A user selection updates enablement even just after an edit.
            commands_->refresh();
        }
        // The type panels follow the active layer; selection does not bump the
        // view's `changed`, so refresh them here rather than from the timer.
        if (characterPanel_) {
            characterPanel_->refresh();
        }
        if (paragraphPanel_) {
            paragraphPanel_->refresh();
        }
        if (paragraphStylesPanel_) {
            paragraphStylesPanel_->refresh();
        }
        if (characterStylesPanel_) {
            characterStylesPanel_->refresh();
        }
        if (histogramPanel_ && !histogramPanel_->refreshPending()) {
            histogramPanel_->activeLayerChanged();
        }
        if (pathsPanel_) {
            pathsPanel_->refresh();
        }
        emit layerSelectionChanged();
    });
}

} // namespace pictura
