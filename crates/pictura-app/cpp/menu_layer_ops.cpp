// Layer > Arrange / Reverse / Delete Layer, the non-destructive Stamp Visible /
// Stamp Selected, and the Lock Layers / Lock All Layers In Group commands, over
// the Layers panel selection and the active layer.


#include "menu_registrar.h"

#include "commands.h"

#include "menu_registrar_internal.h"

#include "blend_modes.h"
#include "document_registry.h"
#include "fill_layer_editor.h"
#include "panel_host.h"
#include "panels/layers_panel.h"
#include "tools.h"

#include "api/layers_api.h"

#include "api/layers_bridge.h"

namespace pictura {

void MenuRegistrar::wireLayerArrangeStamp()
{
    commands_->setExecutor(command_ids::LayerDuplicateLayer, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        QStringList paths = panels_->layersPanel() ? panels_->layersPanel()->targetLayerPaths() : QStringList();
        if (paths.isEmpty()) {
            const QString active = view->active_layer_path();
            if (!active.isEmpty()) {
                paths << active;
            }
        }
        if (paths.isEmpty()) {
            return false;
        }
        const int before = view->layer_count();
        const QStringList created = view->duplicate_layers(paths);
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!created.isEmpty() && !name.isEmpty()) {
            view->set_layer_name_path(created.first(), name);
        }
        const bool applied = view->layer_count() > before;
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(command_ids::LayerFlattenImage, [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return false;
        }
        const bool applied = view->flatten_image() > 0;
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(command_ids::LayerHideLayers, [this](const CommandParams&) {
        PictureView* view = activeView();
        const QStringList paths = selectedLayerPaths();
        if (!view || paths.isEmpty()) {
            return false;
        }
        const bool applied = view->hide_layers(paths) > 0;
        if (applied) {
            refresh();
        }
        return applied;
    });
    commands_->setExecutor(command_ids::LayerNewLayer, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("New Layer needs an active document"));
            return false;
        }
        const QString created =
            params.values.isEmpty()
                ? view->add_layer_in(layerAnchor())
                : view->new_layer_dialog(
                      layerAnchor(),
                      params.values.value(QStringLiteral("name")).toString(),
                      params.values.value(QStringLiteral("color")).toInt(0),
                      params.values.value(QStringLiteral("blend"))
                          .toString(QStringLiteral("norm")),
                      params.values.value(QStringLiteral("opacity")).toInt(255), 255,
                      params.values.value(QStringLiteral("neutralFill")).toBool(false),
                      params.values.value(QStringLiteral("clipping")).toBool(false));
        if (created.isEmpty()) {
            commands_->refuseReplay(tr("The new layer could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerNewGroup, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("New Group needs an active document"));
            return false;
        }
        const QString created =
            view->new_group_dialog(
                layerAnchor(),
                params.values.value(QStringLiteral("name")).toString(),
                params.values.value(QStringLiteral("color")).toInt(0),
                params.values.value(QStringLiteral("blend"))
                    .toString(QStringLiteral("norm")),
                params.values.value(QStringLiteral("opacity")).toInt(255));
        if (created.isEmpty()) {
            commands_->refuseReplay(tr("The new group could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerNewGroupFromLayers,
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = selectedLayerPaths();
        if (!view || !view->has_document() || paths.isEmpty()) {
            commands_->refuseReplay(tr("Group from Layers needs selected layers"));
            return false;
        }
        const QString created =
            view->group_from_layers_dialog(
                paths, params.values.value(QStringLiteral("name")).toString(),
                params.values.value(QStringLiteral("color")).toInt(0),
                params.values.value(QStringLiteral("blend"))
                    .toString(QStringLiteral("norm")),
                params.values.value(QStringLiteral("opacity")).toInt(255));
        if (created.isEmpty()) {
            commands_->refuseReplay(tr("The layers could not be grouped"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::PanelLayersNewLayer, [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("New Layer needs an active document"));
            return false;
        }
        if (view->add_layer_in(layerAnchor()).isEmpty()) {
            commands_->refuseReplay(tr("The new layer could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::PanelLayersNewGroup, [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("New Group needs an active document"));
            return false;
        }
        if (view->add_group_in(layerAnchor()).isEmpty()) {
            commands_->refuseReplay(tr("The new group could not be created"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerDeleteLayer, [this](const CommandParams&) {
        PictureView* view = activeView();
        QStringList paths = selectedLayerPaths();
        if (paths.isEmpty() && view) {
            paths << layerAnchor();
        }
        if (!view || paths.isEmpty()) {
            commands_->refuseReplay(tr("Delete Layer needs a selected layer"));
            return false;
        }
        if (view->delete_layers(paths) <= 0) {
            commands_->refuseReplay(tr("The layer cannot be deleted"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerGroupLayers, [this](const CommandParams&) {
        PictureView* view = activeView();
        const QStringList paths = selectedLayerPaths();
        if (!view || paths.isEmpty()) {
            commands_->refuseReplay(tr("Group Layers needs selected layers"));
            return false;
        }
        if (view->group_layers(paths).isEmpty()) {
            commands_->refuseReplay(tr("The layers could not be grouped"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerUngroupLayers, [this](const CommandParams&) {
        PictureView* view = activeView();
        const QStringList paths = selectedLayerPaths();
        if (!view || paths.isEmpty()) {
            commands_->refuseReplay(tr("Ungroup Layers needs selected layers"));
            return false;
        }
        if (view->ungroup_layers(paths) <= 0) {
            commands_->refuseReplay(tr("The layers could not be ungrouped"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerNewLayerViaCopy, [this](const CommandParams&) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || !view->has_document() || path.isEmpty()) {
            commands_->refuseReplay(tr("Layer via Copy needs a current layer"));
            return false;
        }
        const bool group =
            pictura::layers_api::rowForPath(*view, path).kind == QLatin1String("group");
        if (group || view->selection_count() == 0) {
            QStringList paths = selectedLayerPaths();
            if (paths.isEmpty()) {
                paths << path;
            }
            const QStringList created = view->duplicate_layers(paths);
            if (created.isEmpty()) {
                commands_->refuseReplay(tr("The layer could not be duplicated"));
                return false;
            }
            refresh();
            return true;
        }
        const QString created = view->layer_via_copy(path);
        if (created.isEmpty()) {
            commands_->refuseReplay(tr("The selection could not be copied"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.show.layers"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || !view->has_document() || path.isEmpty()) {
            commands_->refuseReplay(tr("Show Layers needs a current layer"));
            return false;
        }
        const auto row = pictura::layers_api::rowForPath(*view, path);
        if (row.path != path) {
            commands_->refuseReplay(tr("The current layer is missing"));
            return false;
        }
        const bool toggleOthers =
            params.values.value(QStringLiteral("toggleOthers")).toBool(true);
        if (toggleOthers) {
            pictura::solo_set(*view, path);
        } else {
            view->set_layers_visible(QStringList{path}, true);
        }
        refresh();
        return true;
    });

    // Layer > Arrange and Reverse: within-container ordering of the selection.
    const auto enableArrange = [this](const char* id, int op) {
        commands_->setHandler(id, [this, op]() {
            PictureView* view = activeView();
            const QString path = layerAnchor();
            if (view && !path.isEmpty()) {
                arrange_layer_run(*view, path, op);
            }
        });
        commands_->setEnabledProvider(id, [this, op]() {
            PictureView* view = activeView();
            const QString path = layerAnchor();
            return view && view->has_document() && !path.isEmpty()
                && arrange_layer_can(*view, path, op);
        });
    };
    enableArrange(command_ids::LayerArrangeFront, 0);
    enableArrange(command_ids::LayerArrangeForward, 1);
    enableArrange(command_ids::LayerArrangeBackward, 2);
    enableArrange(command_ids::LayerArrangeBack, 3);
    commands_->setExecutor(QStringLiteral("layer.select.forward"),
                           [this](const CommandParams&) {
        PictureView* view = activeView();
        const QString current = layerAnchor();
        if (!view || !view->has_document() || current.isEmpty()) {
            commands_->refuseReplay(tr("Select forward layer needs a current layer"));
            return false;
        }
        const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
        int index = -1;
        for (int i = 0; i < rows.size(); ++i) {
            if (rows.at(i).path == current) {
                index = i;
                break;
            }
        }
        if (index < 0) {
            commands_->refuseReplay(tr("The current layer is missing"));
            return false;
        }
        if (rows.size() <= 1) {
            return true;
        }
        const int target = (index - 1 + rows.size()) % rows.size();
        selectLayerPath(rows.at(target).path);
        refresh();
        return true;
    });
    commands_->setExecutor(command_ids::LayerArrangeBackward, [this](const CommandParams&) {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || !view->has_document() || path.isEmpty()) {
            commands_->refuseReplay(tr("Send Backward needs a current layer"));
            return false;
        }
        const bool applied = arrange_layer_run(*view, path, 2);
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("The layer cannot move backward"));
        }
        return applied;
    });

    commands_->setHandler(command_ids::LayerArrangeReverse, [this]() {
        PictureView* view = activeView();
        const QStringList paths = selectedLayerPaths();
        if (view && paths.size() >= 2) {
            reverse_layers_run(*view, paths);
        }
    });
    commands_->setEnabledProvider(command_ids::LayerArrangeReverse, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && panels_->layersPanel()
            && selectedLayerPaths().size() >= 2;
    });

    // Stamp Visible / Stamp Selected: composite into a new layer, non-destructive.
    const auto currentLayerVisible = [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || !view->has_document() || path.isEmpty()) {
            return false;
        }
        const auto row = pictura::layers_api::rowForPath(*view, path);
        return row.path == path && row.visible;
    };
    commands_->setHandler(command_ids::LayerStampVisible, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (view && !path.isEmpty()) {
            stamp_visible_run(*view, path, QStringLiteral("Stamp Visible"));
        }
    });
    commands_->setEnabledProvider(command_ids::LayerStampVisible, [this, currentLayerVisible]() {
        PictureView* view = activeView();
        return view && view->has_document() && currentLayerVisible();
    });
    commands_->setHandler(command_ids::LayerStampSelected, [this]() {
        PictureView* view = activeView();
        const QStringList paths = selectedLayerPaths();
        const QString active = layerAnchor();
        if (view && !paths.isEmpty() && !active.isEmpty()) {
            stamp_selected_run(*view, paths, active);
        }
    });
    commands_->setEnabledProvider(command_ids::LayerStampSelected, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && panels_->layersPanel()
            && !selectedLayerPaths().isEmpty()
            && !layerAnchor().isEmpty();
    });

    // Layer > Lock Layers: apply one lock flag to the panel selection, one state.
    const struct {
        const char* id;
        const char* flag;
    } kLockCommands[] = {
        {command_ids::LayerLockLayersAll, "all"},
        {command_ids::LayerLockLayersTransparency, "transparency"},
        {command_ids::LayerLockLayersImage, "pixels"},
        {command_ids::LayerLockLayersPosition, "position"},
    };
    for (const auto& entry : kLockCommands) {
        const QString flag = QString::fromLatin1(entry.flag);
        commands_->setHandler(entry.id, [this, flag]() {
            PictureView* view = activeView();
            const QStringList paths = selectedLayerPaths();
            if (view && !paths.isEmpty()) {
                view->set_layers_lock(paths, flag, true);
            }
        });
        commands_->setEnabledProvider(entry.id, [this]() {
            PictureView* view = activeView();
            return view && view->has_document() && panels_->layersPanel()
                && !selectedLayerPaths().isEmpty();
        });
    }

    // Layer > Lock All Layers In Group…: the group holding the current row — the
    // row itself when it is a group, else its parent group.
    const auto groupPathForCurrent = [this]() -> QString {
        PictureView* view = activeView();
        const QString current = layerAnchor();
        if (!view || current.isEmpty()) {
            return {};
        }
        const auto kindOf = [view](const QString& path) {
            return pictura::layers_api::rowForPath(*view, path).kind;
        };
        if (kindOf(current) == QLatin1String("group")) {
            return current;
        }
        const int slash = current.lastIndexOf(QLatin1Char('/'));
        if (slash < 0) {
            return {};
        }
        const QString parent = current.left(slash);
        return kindOf(parent) == QLatin1String("group") ? parent : QString();
    };
    commands_->setHandler(command_ids::LayerLockAllInGroup, [this, groupPathForCurrent]() {
        PictureView* view = activeView();
        const QString group = groupPathForCurrent();
        if (view && !group.isEmpty()) {
            lock_group_layers_run(*view, group);
        }
    });
    commands_->setEnabledProvider(command_ids::LayerLockAllInGroup,
                                  [this, groupPathForCurrent]() {
        PictureView* view = activeView();
        return view && view->has_document() && !groupPathForCurrent().isEmpty();
    });
}

void MenuRegistrar::wireShapeLayerActions()
{
    const auto currentShapePath = [this]() -> QString {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty() || !shape_is_shape(*view, path)) {
            return QString();
        }
        return path;
    };
    commands_->setHandler(command_ids::LayerRasterizeShape, [this, currentShapePath]() {
        PictureView* view = activeView();
        if (view) {
            const QString path = currentShapePath();
            if (!path.isEmpty()) {
                shape_rasterize(*view, path);
            }
        }
    });
    commands_->setEnabledProvider(command_ids::LayerRasterizeShape,
                                  [currentShapePath]() { return !currentShapePath().isEmpty(); });
    commands_->setHandler(command_ids::LayerCopyShapeAttributes, [this, currentShapePath]() {
        PictureView* view = activeView();
        if (view) {
            const QString path = currentShapePath();
            if (!path.isEmpty()) {
                shape_copy_attributes(*view, path);
            }
        }
    });
    commands_->setEnabledProvider(command_ids::LayerCopyShapeAttributes,
                                  [currentShapePath]() { return !currentShapePath().isEmpty(); });
    commands_->setHandler(command_ids::LayerPasteShapeAttributes, [this, currentShapePath]() {
        PictureView* view = activeView();
        if (view) {
            const QString path = currentShapePath();
            if (!path.isEmpty()) {
                shape_paste_attributes(*view, path);
            }
        }
    });
    commands_->setEnabledProvider(command_ids::LayerPasteShapeAttributes,
                                  [this, currentShapePath]() {
                                      PictureView* view = activeView();
                                      if (!view || currentShapePath().isEmpty()) {
                                          return false;
                                      }
                                      return shape_can_paste_attributes(*view);
                                  });
}

void MenuRegistrar::wireVectorMaskActions()
{
    const auto whenNoVectorMask = [this](const char* id) {
        commands_->setEnabledProvider(id, [this]() {
            PictureView* view = activeView();
            return view && view->has_document() && !vector_mask_present(*view);
        });
    };
    const auto whenVectorMask = [this](const char* id) {
        commands_->setEnabledProvider(id, [this]() {
            PictureView* view = activeView();
            return view && view->has_document() && vector_mask_present(*view);
        });
    };
    const auto addVectorMask = [this](const QString& kind) {
        PictureView* view = activeView();
        if (view && vector_mask_add(*view, kind) && kind == QLatin1String("current-path")
            && panels_->layersPanel()) {
            panels_->layersPanel()->selectAdjustmentTarget(layer_selection_anchor(*view),
                                                           AdjustmentTarget::VectorMask);
        }
    };
    commands_->setHandler(command_ids::LayerVectorMaskRevealAll,
                          [addVectorMask]() { addVectorMask(QStringLiteral("reveal-all")); });
    commands_->setHandler(command_ids::LayerVectorMaskHideAll,
                          [addVectorMask]() { addVectorMask(QStringLiteral("hide-all")); });
    commands_->setHandler(command_ids::LayerVectorMaskCurrentPath,
                          [addVectorMask]() { addVectorMask(QStringLiteral("current-path")); });
    whenNoVectorMask(command_ids::LayerVectorMaskRevealAll);
    whenNoVectorMask(command_ids::LayerVectorMaskHideAll);
    commands_->setEnabledProvider(command_ids::LayerVectorMaskCurrentPath, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && !vector_mask_present(*view)
            && vector_mask_current_path_available(*view);
    });

    const auto simpleVectorAction = [this, whenVectorMask](const char* id, auto action) {
        commands_->setHandler(id, [this, action]() {
            PictureView* view = activeView();
            if (view) {
                action(*view);
            }
        });
        whenVectorMask(id);
    };
    simpleVectorAction(command_ids::LayerVectorMaskDelete,
                       [](PictureView& view) { return vector_mask_delete(view); });
    simpleVectorAction(command_ids::LayerVectorMaskEnable,
                       [](PictureView& view) { return vector_mask_set_enabled(view, true); });
    simpleVectorAction(command_ids::LayerVectorMaskDisable,
                       [](PictureView& view) { return vector_mask_set_enabled(view, false); });
    simpleVectorAction(command_ids::LayerVectorMaskLink,
                       [](PictureView& view) { return vector_mask_set_linked(view, true); });
    simpleVectorAction(command_ids::LayerVectorMaskUnlink,
                       [](PictureView& view) { return vector_mask_set_linked(view, false); });
    simpleVectorAction(command_ids::LayerRasterizeVectorMask,
                       [](PictureView& view) { return vector_mask_rasterize(view); });
}

void MenuRegistrar::wireFillLayerCommands()
{
    const auto createFill = [this](const char* commandId, const QString& kind) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            return;
        }
        FillLayerCreation created;
        if (!createFillLayerFromDialog(*view, kind, foregroundColor(), dialogParent(), true,
                                       &created)) {
            return;
        }
        CommandParams command;
        command.values.insert(QStringLiteral("kind"), created.kind);
        command.values.insert(QStringLiteral("payload"), created.payload);
        command.values.insert(QStringLiteral("name"), created.name);
        command.values.insert(QStringLiteral("color"), created.color);
        command.values.insert(QStringLiteral("blend"), created.blend);
        command.values.insert(QStringLiteral("opacity"), created.opacity);
        command.values.insert(QStringLiteral("clipping"), created.clipping);
        commands_->recordCommand(QString::fromLatin1(commandId), command);
        refresh();
    };
    commands_->setHandler(command_ids::LayerNewFillSolidColor,
                          [createFill]() { createFill(command_ids::LayerNewFillSolidColor,
                                                      QStringLiteral("solid-color")); });
    commands_->setEnabledProvider(command_ids::LayerNewFillSolidColor,
                                  [this]() { return activeView() && activeView()->has_document(); });

    commands_->setHandler(command_ids::LayerNewFillGradient,
                          [createFill]() { createFill(command_ids::LayerNewFillGradient,
                                                      QStringLiteral("gradient")); });
    commands_->setEnabledProvider(command_ids::LayerNewFillGradient,
                                  [this]() { return activeView() && activeView()->has_document(); });

    commands_->setHandler(command_ids::LayerNewFillPattern,
                          [createFill]() { createFill(command_ids::LayerNewFillPattern,
                                                      QStringLiteral("pattern")); });
    commands_->setEnabledProvider(command_ids::LayerNewFillPattern, [this]() {
        PictureView* view = activeView();
        return view && view->has_document();
    });
    const auto replayFill = [this](const char* commandId, const QString& defaultKind) {
        commands_->setExecutor(QString::fromLatin1(commandId),
                               [this, defaultKind](const CommandParams& params) {
            PictureView* view = activeView();
            if (!view || !view->has_document()) {
                commands_->refuseReplay(tr("The fill layer needs an active document"));
                return false;
            }
            const QString kind =
                params.values.value(QStringLiteral("kind")).toString(defaultKind);
            QString payload = params.values.value(QStringLiteral("payload")).toString();
            if (payload.isEmpty()) {
                if (kind == QLatin1String("solid-color")) {
                    const QColor color = foregroundColor();
                    payload = QString::number(color.rgb() & 0xffffff, 16)
                                  .rightJustified(6, QLatin1Char('0'));
                } else if (kind == QLatin1String("gradient")) {
                    payload = QStringLiteral("linear|0|100|0|0:000000,4096:ffffff");
                } else if (kind == QLatin1String("pattern")) {
                    const QStringList ids = available_pattern_ids(*view);
                    if (ids.isEmpty()) {
                        commands_->refuseReplay(tr("No pattern is available for the fill layer"));
                        return false;
                    }
                    payload = ids.first() + QStringLiteral("|100|1|0|0");
                }
            }
            const QString created =
                add_fill_layer(*view, kind, payload, layerAnchor(),
                               params.values.value(QStringLiteral("name")).toString(),
                               params.values.value(QStringLiteral("color")).toInt(0),
                               params.values.value(QStringLiteral("blend"))
                                   .toString(QStringLiteral("norm")),
                               params.values.value(QStringLiteral("opacity")).toInt(255),
                               params.values.value(QStringLiteral("clipping")).toBool(false));
            if (created.isEmpty()) {
                commands_->refuseReplay(tr("The fill layer could not be created"));
                return false;
            }
            refresh();
            return true;
        });
    };
    replayFill(command_ids::LayerNewFillSolidColor, QStringLiteral("solid-color"));
    replayFill(command_ids::LayerNewFillGradient, QStringLiteral("gradient"));
    replayFill(command_ids::LayerNewFillPattern, QStringLiteral("pattern"));

    const auto layerPaths = [this]() {
        QStringList paths = selectedLayerPaths();
        if (paths.isEmpty()) {
            const QString anchor = layerAnchor();
            if (!anchor.isEmpty()) {
                paths << anchor;
            }
        }
        return paths;
    };
    commands_->setExecutor(QStringLiteral("layer.blend.mode"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        const QString blend = params.values.value(QStringLiteral("blend")).toString();
        if (!view || !view->has_document() || paths.isEmpty() || blendModeIndex(blend) < 0) {
            commands_->refuseReplay(tr("Blend Mode needs a current layer"));
            return false;
        }
        view->set_layers_blend(paths, blend);
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.opacity"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        if (!view || !view->has_document() || paths.isEmpty()) {
            commands_->refuseReplay(tr("Opacity needs a current layer"));
            return false;
        }
        view->commit_layers_opacity(paths, params.values.value(QStringLiteral("opacity")).toInt(255));
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.fill"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        if (!view || !view->has_document() || paths.isEmpty()) {
            commands_->refuseReplay(tr("Fill needs a current layer"));
            return false;
        }
        view->commit_layers_fill(paths, params.values.value(QStringLiteral("fill")).toInt(255));
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.visibility"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        if (!view || !view->has_document() || paths.isEmpty()) {
            commands_->refuseReplay(tr("Layer Visibility needs a current layer"));
            return false;
        }
        view->set_layers_visible(paths, params.values.value(QStringLiteral("visible")).toBool(true));
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.rename"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!view || !view->has_document() || paths.isEmpty() || name.isEmpty()) {
            commands_->refuseReplay(tr("Rename Layer needs a current layer and name"));
            return false;
        }
        if (!view->set_layer_name_path(paths.first(), name)) {
            commands_->refuseReplay(tr("The layer could not be renamed"));
            return false;
        }
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.colorLabel"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        if (!view || !view->has_document() || paths.isEmpty()) {
            commands_->refuseReplay(tr("Layer Color needs a current layer"));
            return false;
        }
        view->set_layers_color(paths, params.values.value(QStringLiteral("color")).toInt(0));
        refresh();
        return true;
    });
    commands_->setExecutor(QStringLiteral("layer.lock"), [this, layerPaths](const CommandParams& params) {
        PictureView* view = activeView();
        const QStringList paths = layerPaths();
        const QString flag = params.values.value(QStringLiteral("flag")).toString();
        if (!view || !view->has_document() || paths.isEmpty() || flag.isEmpty()) {
            commands_->refuseReplay(tr("Lock Layers needs a current layer"));
            return false;
        }
        view->set_layers_lock(paths, flag,
                              params.values.value(QStringLiteral("on")).toBool(true));
        refresh();
        return true;
    });
    const auto linkExecutor = [this, layerPaths](const char* id, bool linked) {
        commands_->setExecutor(QString::fromLatin1(id), [this, layerPaths, linked](const CommandParams&) {
            PictureView* view = activeView();
            const QStringList paths = layerPaths();
            if (!view || !view->has_document() || paths.isEmpty()) {
                commands_->refuseReplay(tr("Link Layers needs selected layers"));
                return false;
            }
            view->link_layers(paths, linked);
            refresh();
            return true;
        });
    };
    linkExecutor(command_ids::LayerLinkLayers, true);
    linkExecutor(command_ids::LayerUnlinkLayers, false);
    const auto moveExecutor = [this, layerPaths](const char* id, int delta) {
        commands_->setExecutor(QString::fromLatin1(id), [this, layerPaths, delta](const CommandParams&) {
            PictureView* view = activeView();
            const QStringList paths = layerPaths();
            if (!view || !view->has_document() || paths.isEmpty()) {
                commands_->refuseReplay(tr("Move Layer needs a current layer"));
                return false;
            }
            if (!view->move_layer_path(paths.first(), delta)) {
                commands_->refuseReplay(tr("The layer cannot move"));
                return false;
            }
            refresh();
            return true;
        });
    };
    moveExecutor(command_ids::PanelLayersMoveUp, 1);
    moveExecutor(command_ids::PanelLayersMoveDown, -1);
    const auto arrangeExecutor = [this, layerPaths](const char* id, int op) {
        commands_->setExecutor(QString::fromLatin1(id), [this, layerPaths, op](const CommandParams&) {
            PictureView* view = activeView();
            const QStringList paths = layerPaths();
            if (!view || !view->has_document() || paths.isEmpty()) {
                commands_->refuseReplay(tr("Arrange Layer needs a current layer"));
                return false;
            }
            if (!arrange_layer_run(*view, paths.first(), op)) {
                commands_->refuseReplay(tr("The layer cannot move"));
                return false;
            }
            refresh();
            return true;
        });
    };
    arrangeExecutor(command_ids::LayerArrangeFront, 0);
    arrangeExecutor(command_ids::LayerArrangeForward, 1);
    arrangeExecutor(command_ids::LayerArrangeBack, 3);
    commands_->setExecutor(command_ids::LayerDeleteHiddenLayers, [this](const CommandParams&) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Delete Hidden Layers needs an active document"));
            return false;
        }
        if (view->delete_hidden_layers() <= 0) {
            commands_->refuseReplay(tr("There are no hidden layers to delete"));
            return false;
        }
        refresh();
        return true;
    });
}

} // namespace pictura
