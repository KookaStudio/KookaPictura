#include "menu_registrar.h"
#include <QtCore/QCoreApplication>
#include <QtWidgets/QApplication>

#include "menu_registrar_internal.h"

#include "panel_host.h"

#include "commands.h"
#include "document_command.h"

#include "api/engine_bridge.h"
#include "api/history_api.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"

#include "panels/actions_panel.h"
#include "panels/channels_panel.h"
#include "panels/color_panel.h"
#include "panels/character_panel.h"
#include "panels/history_panel.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "panels/layers_panel.h"
#include "panels/paragraph_panel.h"
#include "panels/properties_panel.h"
#include "panels/swatches_panel.h"

namespace pictura {

void MenuRegistrar::wirePanelMenuCommands()
{
    // Enable and Disable follow the mask state, and Apply needs a layer that
    // renders from its own pixels (not a smart object, group, or adjustment).
    commands_->setEnabledProvider(command_ids::LayerMaskEnable, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        return view && !path.isEmpty() && layer_mask_present_path(*view, path)
            && layer_mask_disabled_path(*view, path);
    });
    commands_->setEnabledProvider(command_ids::LayerMaskDisable, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        return view && !path.isEmpty() && layer_mask_present_path(*view, path)
            && !layer_mask_disabled_path(*view, path);
    });
    commands_->setEnabledProvider(command_ids::LayerMaskApply, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !layer_mask_present(*view)) {
            return false;
        }
        const auto row = pictura::layers_api::rowForPath(*view, path);
        return row.kind != QLatin1String("group") && row.kind != QLatin1String("adjustment")
            && !row.smartObject && !view->layer_is_fill_content(path);
    });

    commands_->setHandler(command_ids::LayerFlattenImage, [this]() {
        PictureView* view = activeView();
        if (view && view->has_document()
            && runDocumentCommand(dialogParent(), *view, tr("Flatten Image"),
                                  [view] { view->flatten_image(); })) {
            commands_->recordCommand(command_ids::LayerFlattenImage, CommandParams{});
        }
    });
    commands_->setEnabledProvider(command_ids::LayerFlattenImage,
                                  [this]() { return activeView() && activeView()->has_document(); });

    // The Layers row menu's immediate create and move commands. They act on
    // the anchor the right-click wrote, not on a dialog.
    commands_->setHandler(command_ids::PanelLayersNewLayer, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->createLayerAtAnchor();
        }
    });
    commands_->setHandler(command_ids::PanelLayersNewGroup, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->createGroupAtAnchor();
        }
    });
    commands_->setHandler(command_ids::PanelLayersNewGroupFromLayers, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->openGroupFromLayersDialog();
        }
    });
    commands_->setHandler(command_ids::PanelChannelsDuplicateChannel, [this]() {
        if (runtime_.openDuplicateChannelDialog) {
            runtime_.openDuplicateChannelDialog();
        }
    });
    commands_->setEnabledProvider(command_ids::PanelChannelsDuplicateChannel, [this]() {
        return panels_ && panels_->channelsPanel()
            && panels_->channelsPanel()->canDuplicateCurrent();
    });
    commands_->setHandler(command_ids::PanelChannelsChannelOptions, [this]() {
        if (runtime_.openChannelOptionsDialog) {
            runtime_.openChannelOptionsDialog();
        }
    });
    commands_->setEnabledProvider(command_ids::PanelChannelsChannelOptions, [this]() {
        PictureView* view = activeView();
        if (!panels_ || !panels_->channelsPanel() || !view || !view->has_document()) {
            return false;
        }
        const int alpha =
            panels_->channelsPanel()->alphaIndexAt(panels_->channelsPanel()->currentRow());
        return alpha >= 0 && !channels_alpha_is_spot(*view, alpha);
    });
    commands_->setExecutor(QStringLiteral("panel.channels.select"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Select Channel needs an active document"));
            return false;
        }
        const QString channel =
            params.values.value(QStringLiteral("channel")).toString(QStringLiteral("rgb"));
        if (!channels_select(*view, channel)) {
            commands_->refuseReplay(tr("Channel \"%1\" does not exist").arg(channel));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("panel.channels.duplicate"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Duplicate Channel needs an active document"));
            return false;
        }
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!channels_duplicate_active(*view, name)) {
            commands_->refuseReplay(tr("The current channel could not be duplicated"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("panel.channels.new"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("New Channel needs an active document"));
            return false;
        }
        const QString name = params.values.value(QStringLiteral("name")).toString();
        const bool selectedAreas =
            params.values.value(QStringLiteral("colorIndicates")).toString()
            == QLatin1String("selectedAreas");
        const int index = channels_new_alpha_with_options(
            *view, name, selectedAreas,
            params.values.value(QStringLiteral("red")).toInt(255),
            params.values.value(QStringLiteral("green")).toInt(0),
            params.values.value(QStringLiteral("blue")).toInt(0),
            params.values.value(QStringLiteral("opacity")).toInt(50));
        if (index < 0) {
            commands_->refuseReplay(tr("The new channel could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("panel.swatches.reset"), [this](const CommandParams&) {
        if (panels_ && panels_->swatchesPanel()) {
            panels_->swatchesPanel()->resetSwatches();
        }
        return true;
    });
    commands_->setExecutor(QStringLiteral("panel.color.foreground"),
                           [this](const CommandParams& params) {
        if (!panels_ || !panels_->colorState()) {
            commands_->refuseReplay(tr("Set Foreground Color needs the Color panel"));
            return false;
        }
        const QString space =
            params.values.value(QStringLiteral("space")).toString(QStringLiteral("cmyk"));
        QColor color;
        if (space == QLatin1String("cmyk")) {
            const uint32_t rgb = picker_rgb(
                qRound(params.values.value(QStringLiteral("cyan")).toDouble(0.0)),
                qRound(params.values.value(QStringLiteral("magenta")).toDouble(0.0)),
                qRound(params.values.value(QStringLiteral("yellow")).toDouble(0.0)),
                qRound(params.values.value(QStringLiteral("black")).toDouble(0.0)));
            if (rgb == 0xffffffffu) {
                commands_->refuseReplay(tr("The CMYK colour could not be converted"));
                return false;
            }
            color = QColor(int((rgb >> 16) & 0xff), int((rgb >> 8) & 0xff), int(rgb & 0xff));
        } else if (space == QLatin1String("rgb")) {
            color = QColor(params.values.value(QStringLiteral("red")).toInt(0),
                           params.values.value(QStringLiteral("green")).toInt(0),
                           params.values.value(QStringLiteral("blue")).toInt(0));
        } else {
            commands_->refuseReplay(tr("Unknown colour space \"%1\"").arg(space));
            return false;
        }
        if (!color.isValid()) {
            commands_->refuseReplay(tr("The foreground colour is invalid"));
            return false;
        }
        panels_->colorState()->setForeground(color);
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("panel.channels.delete"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Delete Channel needs an active document"));
            return false;
        }
        const QString channel = params.values.value(QStringLiteral("channel")).toString();
        const int index = channels_alpha_names(*view).indexOf(channel);
        if (index < 0) {
            commands_->refuseReplay(tr("Channel \"%1\" does not exist").arg(channel));
            return false;
        }
        if (!channels_delete_alpha(*view, index)) {
            commands_->refuseReplay(tr("Channel \"%1\" could not be deleted").arg(channel));
            return false;
        }
        refresh();
        return true;
    });

    commands_->setHandler(command_ids::PanelLayersMoveUp, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->moveAnchor(1);
        }
    });
    commands_->setHandler(command_ids::PanelLayersMoveDown, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->moveAnchor(-1);
        }
    });
    for (const char* id : {command_ids::PanelLayersNewLayer, command_ids::PanelLayersNewGroup}) {
        commands_->setEnabledProvider(id, [this]() {
            return activeView() && activeView()->has_document();
        });
    }
    commands_->setEnabledProvider(command_ids::PanelLayersNewGroupFromLayers, [this]() {
        return activeView() && activeView()->has_document() && panels_ && panels_->layersPanel()
            && !selectedLayerPaths().isEmpty();
    });
    commands_->setEnabledProvider(command_ids::PanelLayersMoveUp, [this]() {
        return panels_ && panels_->layersPanel() && panels_->layersPanel()->canMoveCurrent(1);
    });
    commands_->setEnabledProvider(command_ids::PanelLayersMoveDown, [this]() {
        return panels_ && panels_->layersPanel() && panels_->layersPanel()->canMoveCurrent(-1);
    });
    commands_->setHandler(command_ids::PanelLayersEditAdjustment, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->editAnchor();
        }
    });
    commands_->setEnabledProvider(command_ids::PanelLayersEditAdjustment, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        return view && !path.isEmpty()
            && pictura::layers_api::rowForPath(*view, path).hasAdjustment;
    });

    // Mask-thumbnail menu commands that act on the clicked mask.
    const auto maskSelection = [this](const char* id, const QString& kind) {
        commands_->setHandler(id, [this, kind]() {
            PictureView* view = activeView();
            const QString path = layerAnchor();
            if (view && !path.isEmpty()) {
                view->mask_selection(path, kind);
            }
        });
        commands_->setEnabledProvider(id, [this]() {
            PictureView* view = activeView();
            return view && view->has_document() && layer_mask_present(*view);
        });
    };
    maskSelection(command_ids::PanelLayersMaskAdd, QStringLiteral("add"));
    maskSelection(command_ids::PanelLayersMaskSubtract, QStringLiteral("subtract"));
    maskSelection(command_ids::PanelLayersMaskIntersect, QStringLiteral("intersect"));
    commands_->setHandler(command_ids::PanelLayersRefineMask, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->refineMaskAtAnchor();
        }
    });
    commands_->setEnabledProvider(command_ids::PanelLayersRefineMask, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && layer_mask_present(*view);
    });
    commands_->setHandler(command_ids::PanelLayersMaskOptions, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->openMaskOptionsFromMenu();
        }
    });
    commands_->setEnabledProvider(command_ids::PanelLayersMaskOptions, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && layer_mask_present(*view);
    });

    // The row menu and the menu bar share these labels.
    const auto rowKind = [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty()) {
            return QString();
        }
        return pictura::layers_api::rowForPath(*view, path).kind;
    };
    commands_->setLabelProvider(command_ids::LayerDuplicateLayer, [this, rowKind]() {
        if (rowKind() == QLatin1String("group")) {
            return QCoreApplication::translate("PicturaCommands", "Duplicate Group…");
        }
        return selectedLayerPaths().size() > 1 ? QCoreApplication::translate("PicturaCommands", "Duplicate Layers…")
                                               : QCoreApplication::translate("PicturaCommands", "Duplicate Layer…");
    });
    commands_->setLabelProvider(command_ids::LayerDeleteLayer, [this, rowKind]() {
        if (rowKind() == QLatin1String("group")) {
            return QCoreApplication::translate("PicturaCommands", "Delete Group");
        }
        return selectedLayerPaths().size() > 1 ? QCoreApplication::translate("PicturaCommands", "Delete Layers") : QCoreApplication::translate("PicturaCommands", "Delete Layer");
    });


    const auto bindPanel = [this](const char* id, auto fn) {
        commands_->setHandler(id, fn);
    };
    bindPanel(command_ids::PanelLayersPanelOptions, [this]() {
        if (panels_->layersPanel()) {
            panels_->layersPanel()->performPanelMenuAction(QStringLiteral("panelOptions"));
        }
    });
    bindPanel(command_ids::PanelHistoryStepForward, [this]() {
        if (panels_->historyPanel()) {
            panels_->historyPanel()->performPanelMenuAction(QStringLiteral("stepForward"));
        }
    });
    bindPanel(command_ids::PanelHistoryStepBackward, [this]() {
        if (panels_->historyPanel()) {
            panels_->historyPanel()->performPanelMenuAction(QStringLiteral("stepBackward"));
        }
    });
    bindPanel(command_ids::PanelHistoryNewSnapshot, [this]() {
        if (panels_->historyPanel()) {
            panels_->historyPanel()->performPanelMenuAction(QStringLiteral("newSnapshot"));
        }
    });
    commands_->setExecutor(command_ids::PanelHistoryNewSnapshot,
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("New Snapshot needs an active document"));
            return false;
        }
        QString label = params.values.value(QStringLiteral("label")).toString();
        if (label.isEmpty()) {
            label = QStringLiteral("Snapshot %1").arg(history_api::snapshotCount(*view) + 1);
        }
        const bool added = history_api::addSnapshot(*view, label);
        if (added) {
            refresh();
        } else {
            commands_->refuseReplay(tr("The snapshot could not be created"));
        }
        return added;
    });
    bindPanel(command_ids::PanelHistoryClear, [this]() {
        if (!panels_ || !panels_->historyPanel()) {
            return;
        }
        Qt::KeyboardModifiers modifiers = QApplication::keyboardModifiers();
        if (PanelColumn* column = panels_->columnForPanel(QStringLiteral("historyPanel"))) {
            if (PanelGroup* group = column->groupForPanel(QStringLiteral("historyPanel"))) {
                modifiers = group->lastMenuModifiers();
            }
        }
        panels_->historyPanel()->clearHistory(modifiers.testFlag(Qt::AltModifier));
    });
    bindPanel(command_ids::PanelHistoryNewDocument, [this]() {
        PictureView* source = activeView();
        if (!source || !source->has_document() || !panels_ || !panels_->historyPanel()) {
            return;
        }
        const HistoryPanel::Target target = panels_->historyPanel()->selectedTarget();
        if (!target.valid()) {
            return;
        }
        auto* view = new PictureView(dialogParent());
        if (!history_api::newDocumentFromState(*source, *view, target.snapshot, target.index)) {
            delete view;
            return;
        }
        documents_->addDocument(view, QString());
        refresh();
    });
    bindPanel(command_ids::PanelHistoryOptions, [this]() {
        if (panels_->historyPanel()) {
            panels_->historyPanel()->openHistoryOptions();
        }
    });
    const auto historyDocumentEnabled = [this]() {
        return activeView() && activeView()->has_document();
    };
    for (const char* id : {command_ids::PanelHistoryClear, command_ids::PanelHistoryNewDocument}) {
        commands_->setEnabledProvider(id, historyDocumentEnabled);
    }
    commands_->setEnabledProvider(command_ids::PanelHistoryOptions, []() { return true; });
    const char* const actionIds[] = {
        command_ids::ActionsButtonMode,       command_ids::ActionsNewAction,
        command_ids::ActionsNewSet,           command_ids::ActionsDuplicate,
        command_ids::ActionsDelete,           command_ids::ActionsPlay,
        command_ids::ActionsToggleRecording,  command_ids::ActionsRecordAgain,
        command_ids::ActionsInsertMenuItem,   command_ids::ActionsInsertStop,
        command_ids::ActionsInsertConditional, command_ids::ActionsInsertPath,
        command_ids::ActionsOptions,          command_ids::ActionsPlaybackOptions,
        command_ids::ActionsAllowToolRecording, command_ids::ActionsClear,
        command_ids::ActionsReset,            command_ids::ActionsLoad,
        command_ids::ActionsReplace,          command_ids::ActionsSave};
    for (const char* id : actionIds) {
        bindPanel(id, [this, id]() {
            if (panels_->actionsPanel()) {
                panels_->actionsPanel()->performPanelMenuAction(QString::fromLatin1(id));
            }
        });
    }
    const char* const characterIds[] = {
        command_ids::CharacterFauxBold,     command_ids::CharacterFauxItalic,
        command_ids::CharacterAllCaps,      command_ids::CharacterSmallCaps,
        command_ids::CharacterSuperscript,  command_ids::CharacterSubscript,
        command_ids::CharacterUnderline,    command_ids::CharacterStrikethrough,
        command_ids::CharacterFractionalWidths, command_ids::CharacterSystemLayout,
        command_ids::CharacterStandardLigatures,
        command_ids::CharacterContextualAlternates,
        command_ids::CharacterDiscretionaryLigatures, command_ids::CharacterSwash,
        command_ids::CharacterStylisticAlternates, command_ids::CharacterTitlingAlternates,
        command_ids::CharacterOrdinals, command_ids::CharacterFractions,
        command_ids::CharacterReset};
    for (const char* id : characterIds) {
        bindPanel(id, [this, id]() {
            if (panels_->characterPanel()) {
                panels_->characterPanel()->performPanelMenuAction(QString::fromLatin1(id));
            }
        });
    }
    const char* const paragraphIds[] = {
        command_ids::ParagraphHanging, command_ids::ParagraphJustification,
        command_ids::ParagraphSingleLineComposer, command_ids::ParagraphEveryLineComposer,
        command_ids::ParagraphReset};
    for (const char* id : paragraphIds) {
        bindPanel(id, [this, id]() {
            if (panels_->paragraphPanel()) {
                panels_->paragraphPanel()->performPanelMenuAction(QString::fromLatin1(id));
            }
        });
    }
    bindPanel(command_ids::PanelPropertiesAutoOptions, [this]() {
        if (auto* panel = panels_ ? panels_->propertiesPanel() : nullptr;
            panel && panel->canAutoCorrect()) {
            panel->performPanelMenuAction(QStringLiteral("autoOptions"));
        }
    });
    commands_->setEnabledProvider(command_ids::PanelPropertiesAutoOptions, [this]() {
        const auto* panel = panels_ ? panels_->propertiesPanel() : nullptr;
        return panel && panel->canAutoCorrect();
    });
    bindPanel(command_ids::PanelPropertiesCurvesDisplay, [this]() {
        if (panels_->propertiesPanel()) {
            panels_->propertiesPanel()->performPanelMenuAction(QStringLiteral("curvesDisplay"));
        }
    });
    bindPanel(command_ids::PanelPropertiesSavePreset, [this]() {
        if (panels_->propertiesPanel()) {
            panels_->propertiesPanel()->performPanelMenuAction(QStringLiteral("savePreset"));
        }
    });
    bindPanel(command_ids::PanelPropertiesLoadPreset, [this]() {
        if (panels_->propertiesPanel()) {
            panels_->propertiesPanel()->performPanelMenuAction(QStringLiteral("loadPreset"));
        }
    });
    bindPanel(command_ids::PanelPropertiesClipToggle, [this]() {
        PictureView* view = activeView();
        if (view && panels_->propertiesPanel()) {
            panels_->propertiesPanel()->flushPending();
            clipping_toggle(*view, panels_->propertiesPanel()->currentPath());
            panels_->propertiesPanel()->refresh();
        }
    });
    bindPanel(command_ids::PanelPropertiesReset, [this]() {
        PictureView* view = activeView();
        if (view && panels_->propertiesPanel()) {
            panels_->propertiesPanel()->flushPending();
            adjustment_reset(*view, panels_->propertiesPanel()->currentPath());
            panels_->propertiesPanel()->refresh();
        }
    });
    bindPanel(command_ids::PanelPropertiesToggleVisibility, [this]() {
        PictureView* view = activeView();
        const QString path = panels_->propertiesPanel() ? panels_->propertiesPanel()->currentPath() : QString();
        if (view && !path.isEmpty()) {
            panels_->propertiesPanel()->flushPending();
            const auto row = pictura::layers_api::rowForPath(*view, path);
            if (row.path == path) {
                view->set_layers_visible(QStringList{path}, !row.visible);
                panels_->propertiesPanel()->refresh();
            }
        }
    });
    bindPanel(command_ids::PanelPropertiesDeleteLayer, [this]() {
        if (panels_->layersPanel() && panels_->propertiesPanel()) {
            panels_->propertiesPanel()->flushPending();
            panels_->layersPanel()->deletePathFromFooter(panels_->propertiesPanel()->currentPath());
        }
    });
}

} // namespace pictura
