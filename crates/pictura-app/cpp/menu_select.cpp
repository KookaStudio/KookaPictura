#include "menu_registrar.h"

#include "commands.h"

#include "menu_registrar_internal.h"

#include "panel_host.h"
#include "tools.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/selection_bridge.h"

#include <rust/cxx.h>

#include <vector>

#include "panels/layers_panel.h"
#include "panels/properties_panel.h"

#include "color_range_dialog.h"
#include "replace_color_dialog.h"
#include "refine_edge_dialog.h"

#include <QtCore/QPointer>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>

namespace pictura {

namespace {

int alphaIndexByName(PictureView* view, const QString& name)
{
    if (!view || !view->has_document()) {
        return -1;
    }
    return channels_alpha_names(*view).indexOf(name);
}

} // namespace

void MenuRegistrar::openColorRange(bool targetMask)
{
    if (matchColorDialog_) return;
    PictureView* view = activeView();
    if (!view || !color_range_available(*view)) return;
    const QString path = targetMask ? mask_edit_target_get(*view) : QString();
    if (targetMask && (path.isEmpty() || selected_layer_paths(*view).size() != 1
                       || (tools_ && tools_->transformPending()))) return;
    auto* dialog = colorRangeDialog_.data();
    if (dialog) {
        if (!dialog->isVisible() || dialog->view() != view) return;
        // Keep the samples, but only the latest explicit command owns OK.
        disconnect(colorRangeCommit_);
    } else {
        dialog = new ColorRangeDialog(view, tools_, dialogParent());
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        colorRangeDialog_ = dialog;
    }
    dialog->setWindowTitle(targetMask ? tr("Color Range — Layer Mask") : tr("Color Range — Selection"));
    const QPointer<PictureView> origin(view);
    const auto generation = view->document_generation();
    const auto revision = view->canvas_revision();
    colorRangeCommit_ = connect(dialog, &QDialog::finished, this,
        [this, dialog, origin, generation, revision, path](int result) {
        if (result != QDialog::Accepted || !origin || activeView() != origin
            || origin->document_generation() != generation || !color_range_available(*origin)) return;
        if (!path.isEmpty()) {
            // Layers can keep the raster thumbnail selected while Properties edits a vector mask.
            const auto* properties = panels_ ? panels_->propertiesPanel() : nullptr;
            if (!properties || !properties->targetsLayerMask(origin.data(), path)
                || origin->canvas_revision() != revision || (tools_ && tools_->transformPending())) return;
            color_range_apply_to_mask(*origin, path, dialog->range(), dialog->samplesString(),
                                      dialog->fuzziness(), dialog->localized(),
                                      dialog->localizedRange(), dialog->inverted());
        } else {
            color_range_apply(*origin, dialog->range(), dialog->samplesString(),
                              dialog->fuzziness(), dialog->localized(),
                              dialog->localizedRange(), dialog->inverted());
        }
    });
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
}

// Select menu operations. Parameters come from QInputDialog; a cancelled dialog
// returns before the bridge, so it records nothing. Each applied command records
// exactly one state in the bridge.
void MenuRegistrar::registerSelectHandlers()
{
    commands_->setExecutor(QStringLiteral("select.set"), [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document()) {
            commands_->refuseReplay(tr("Set Selection needs an active document"));
            return false;
        }
        const QString to = params.values.value(QStringLiteral("to")).toString();
        if (to == QLatin1String("all")) {
            view->select_all();
            refresh();
            return true;
        }
        if (to == QLatin1String("none")) {
            view->deselect();
            refresh();
            return true;
        }
        if (to == QLatin1String("channel")) {
            const QString channel = params.values.value(QStringLiteral("channel")).toString();
            const int index = alphaIndexByName(view, channel);
            if (index < 0) {
                commands_->refuseReplay(tr("Channel \"%1\" does not exist").arg(channel));
                return false;
            }
            const bool loaded = load_selection_target(
                *view, QStringLiteral("alpha:%1").arg(index), false, QStringLiteral("new"));
            if (!loaded) {
                commands_->refuseReplay(tr("The channel could not be loaded as a selection"));
                return false;
            }
            refresh();
            return true;
        }
        if (to == QLatin1String("rectangle")) {
            const auto percent = [&params](const char* key) {
                return params.values.value(QString::fromLatin1(key)).toDouble(0.0);
            };
            const double width = view->document_width();
            const double height = view->document_height();
            const int left = qBound(0, qRound(width * percent("left") / 100.0), int(width));
            const int top = qBound(0, qRound(height * percent("top") / 100.0), int(height));
            const int right = qBound(0, qRound(width * percent("right") / 100.0), int(width));
            const int bottom = qBound(0, qRound(height * percent("bottom") / 100.0), int(height));
            if (right <= left || bottom <= top) {
                commands_->refuseReplay(tr("The rectangle selection is empty"));
                return false;
            }
            if (!view->select_rect(left, top, right - left, bottom - top,
                                   QStringLiteral("new"), 0.0)) {
                commands_->refuseReplay(tr("The rectangle selection could not be applied"));
                return false;
            }
            refresh();
            return true;
        }
        commands_->refuseReplay(tr("Unknown selection target \"%1\"").arg(to));
        return false;
    });
    commands_->setExecutor(QStringLiteral("select.duplicateSelection"),
                           [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document() || !view->has_selection()) {
            commands_->refuseReplay(tr("Duplicate Selection needs an active selection"));
            return false;
        }
        const QString name = params.values.value(QStringLiteral("name")).toString();
        if (!view->save_selection(name)) {
            commands_->refuseReplay(tr("The selection could not be duplicated as a channel"));
            return false;
        }
        refresh();
        return true;
    });
    const auto combineChannel = [this](const char* id, const QString& mode) {
        commands_->setExecutor(QString::fromLatin1(id), [this, mode](const CommandParams& params) {
            PictureView* view = activeView();
            if (!view || !view->has_document()) {
                commands_->refuseReplay(tr("The channel operation needs an active document"));
                return false;
            }
            const QString channel = params.values.value(QStringLiteral("channel")).toString();
            const int index = alphaIndexByName(view, channel);
            if (index < 0) {
                commands_->refuseReplay(tr("Channel \"%1\" does not exist").arg(channel));
                return false;
            }
            if (!load_selection_target(*view, QStringLiteral("alpha:%1").arg(index), false, mode)) {
                commands_->refuseReplay(tr("The channel could not be combined with the selection"));
                return false;
            }
            refresh();
            return true;
        });
    };
    combineChannel("select.addChannel", QStringLiteral("add"));
    combineChannel("select.subtractChannel", QStringLiteral("subtract"));
    commands_->setHandler(command_ids::SelectReselect, [this]() {
        if (PictureView* view = activeView()) {
            view->reselect();
        }
    });
    commands_->setHandler(command_ids::SelectInverse, [this]() {
        if (PictureView* view = activeView()) {
            view->invert_selection();
        }
    });
    const auto modifyOp = [this](const char* op, const QString& title, double initial, double min,
                                 double max, bool decimal) {
        PictureView* view = activeView();
        if (!view) {
            return;
        }
        bool ok = false;
        const double amount = decimal
            ? QInputDialog::getDouble(dialogParent(), title, tr("Radius:"), initial, min, max, 1, &ok)
            : QInputDialog::getInt(dialogParent(), title, tr("Amount:"), int(initial), int(min), int(max), 1, &ok);
        if (!ok) {
            return;
        }
        view->modify_selection(QString::fromLatin1(op), amount);
    };
    commands_->setHandler(command_ids::SelectModifyBorder, [modifyOp]() {
        modifyOp("border", tr("Border Selection"), 1, 1, 200, false);
    });
    commands_->setHandler(command_ids::SelectModifySmooth, [modifyOp]() {
        modifyOp("smooth", tr("Smooth Selection"), 1, 1, 100, false);
    });
    commands_->setHandler(command_ids::SelectModifyExpand, [modifyOp]() {
        modifyOp("expand", tr("Expand Selection"), 1, 1, 100, false);
    });
    commands_->setHandler(command_ids::SelectModifyContract, [modifyOp]() {
        modifyOp("contract", tr("Contract Selection"), 1, 1, 100, false);
    });
    commands_->setHandler(command_ids::SelectModifyFeather, [modifyOp]() {
        modifyOp("feather", tr("Feather Selection"), 1.0, 0.0, 250.0, true);
    });
    commands_->setExecutor(command_ids::SelectModifyFeather, [this](const CommandParams& params) {
        PictureView* view = activeView();
        if (!view || !view->has_document() || !view->has_selection()) {
            commands_->refuseReplay(tr("Feather needs an active selection"));
            return false;
        }
        const double radius = params.values.value(QStringLiteral("radius")).toDouble(0.0);
        if (!(radius > 0.0)) {
            commands_->refuseReplay(tr("Feather needs a positive radius"));
            return false;
        }
        const bool applied = view->modify_selection(QStringLiteral("feather"), radius);
        if (applied) {
            refresh();
        } else {
            commands_->refuseReplay(tr("The selection could not be feathered"));
        }
        return applied;
    });
    commands_->setHandler(command_ids::SelectGrow, [this]() {
        PictureView* view = activeView();
        const SelectionOptions* selection = tools_ ? tools_->optionsFor<SelectionOptions>(ToolId::MagicWand) : nullptr;
        const int tolerance = selection ? selection->tolerance() : 0;
        if (view) {
            view->grow_selection(tolerance);
        }
    });
    commands_->setHandler(command_ids::SelectSimilar, [this]() {
        PictureView* view = activeView();
        const SelectionOptions* selection = tools_ ? tools_->optionsFor<SelectionOptions>(ToolId::MagicWand) : nullptr;
        const int tolerance = selection ? selection->tolerance() : 0;
        if (view) {
            view->similar_selection(tolerance);
        }
    });
    commands_->setHandler(command_ids::SelectSave, [this]() {
        if (runtime_.openSaveSelectionDialog) {
            runtime_.openSaveSelectionDialog();
        }
    });
    commands_->setHandler(command_ids::SelectLoad, [this]() {
        if (runtime_.openLoadSelectionDialog) {
            runtime_.openLoadSelectionDialog();
        }
    });

    commands_->setHandler(command_ids::SelectTransformSelection, [this]() {
        if (tools_ && tools_->beginTransformSelection()) {
            refresh();
        }
    });

    commands_->setHandler(command_ids::SelectAllLayers, [this]() {
        PictureView* view = activeView();
        if (!view || !panels_->layersPanel()) {
            return;
        }
        const QStringList paths = view->select_all_layers();
        if (paths.isEmpty()) {
            return;
        }
        set_layer_target(*view, paths, paths.value(0));
        if (panels_->layersPanel()) {
            panels_->layersPanel()->refresh();
        }
        refresh();
    });
    commands_->setHandler(command_ids::SelectDeselectLayers, [this]() {
        if (PictureView* view = activeView()) {
            clear_layer_target(*view);
            if (panels_->layersPanel()) {
                panels_->layersPanel()->refresh();
            }
            refresh();
        }
    });
    commands_->setHandler(command_ids::SelectSimilarLayers, [this]() {
        PictureView* view = activeView();
        const QString path = layerAnchor();
        if (!view || path.isEmpty()) {
            return;
        }
        view->select_similar(path);
        if (panels_->layersPanel()) {
            panels_->layersPanel()->refresh();
        }
        refresh();
    });

    const auto selectHasDoc = [this]() {
        return activeView() && activeView()->has_document();
    };
    for (const char* id : {command_ids::SelectReselect, command_ids::SelectInverse,
                           command_ids::SelectModifyBorder, command_ids::SelectModifySmooth,
                           command_ids::SelectModifyExpand, command_ids::SelectModifyContract,
                           command_ids::SelectModifyFeather, command_ids::SelectGrow,
                           command_ids::SelectSimilar, command_ids::SelectSave,
                           command_ids::SelectLoad, command_ids::SelectAllLayers,
                           command_ids::SelectDeselectLayers, command_ids::SelectSimilarLayers}) {
        commands_->setEnabledProvider(id, selectHasDoc);
    }
    for (const char* id : {command_ids::SelectInverse, command_ids::SelectModifyBorder,
                           command_ids::SelectModifySmooth, command_ids::SelectModifyExpand,
                           command_ids::SelectModifyContract, command_ids::SelectModifyFeather,
                           command_ids::SelectGrow, command_ids::SelectSimilar,
                           command_ids::SelectSave}) {
        commands_->setEnabledProvider(id, [this]() {
            return activeView() && activeView()->has_document() && activeView()->has_selection();
        });
    }
    for (const char* id : {command_ids::SelectGrow, command_ids::SelectSimilar}) {
        commands_->setEnabledProvider(id, [this]() {
            PictureView* view = activeView();
            return view && view->has_document() && view->has_selection()
                && view->document_depth_bits() != 32
                && image_mode(*view) != QStringLiteral("bitmap");
        });
    }
    commands_->setEnabledProvider(command_ids::SelectReselect, [this]() {
        return activeView() && activeView()->has_document()
            && activeView()->has_deselected_selection();
    });
    // Select > Load Selection also lists the document's colour rows, so every
    // same-size document has a source; `selectHasDoc` above governs it.
    commands_->setEnabledProvider(command_ids::SelectSimilarLayers, [this]() {
        return activeView() && activeView()->has_document() && panels_->layersPanel()
            && !layerAnchor().isEmpty();
    });
    commands_->setEnabledProvider(command_ids::SelectTransformSelection, [this]() {
        PictureView* view = activeView();
        return view && view->has_document() && view->has_selection()
            && view->selection_count() > 0 && !(tools_ && tools_->transformPending());
    });

    // Select > Color Range…: non-modal, so its eyedropper reaches the canvas;
    // OK selects (or narrows a live selection) as one "Color Range" state.
    const QString colorRange = QString::fromLatin1(command_ids::SelectColorRange);
    commands_->setImplemented(colorRange, true);
    commands_->setHandler(colorRange, [this] { openColorRange(false); });
    commands_->setEnabledProvider(colorRange, [this]() {
        PictureView* view = activeView();
        return !matchColorDialog_ && view && color_range_available(*view);
    });

    // Select > Refine Edge…: the dialog previews the refined mask; OK applies
    // the settings once as one "Refine Edge" state.
    const QString refineEdge = QString::fromLatin1(command_ids::SelectRefineEdge);
    commands_->setImplemented(refineEdge, true);
    const auto openRefineEdge = [this]() {
        PictureView* view = activeView();
        if (!view || !refine_edge_available(*view)) {
            return;
        }
        auto* dialog = new RefineEdgeDialog(view, dialogParent());
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        if (runDialog(*dialog, dialogParent()) == QDialog::Accepted && activeView() == view) {
            const std::vector<double> dabValues = dialog->dabValues();
            const ::rust::Slice<const double> dabs(dabValues.data(), dabValues.size());
            refine_edge_apply(*view, dialog->smartRadius(), dialog->radius(),
                              dialog->smooth(), dialog->feather(), dialog->contrast(),
                              dialog->shiftEdge(), dabs, dialog->decontaminate(),
                              dialog->amount(), dialog->outputTo());
        }
    };
    commands_->setHandler(refineEdge, openRefineEdge);
    commands_->setEnabledProvider(refineEdge, [this]() {
        PictureView* view = activeView();
        return view && refine_edge_available(*view);
    });
}

void MenuRegistrar::cancelDocumentDialogs(PictureView* view)
{
    if (colorRangeDialog_ && colorRangeDialog_->view() != view) {
        colorRangeDialog_->reject();
    }
    if (replaceColorDialog_ && replaceColorDialog_->view() != view) {
        replaceColorDialog_->reject();
    }
}

} // namespace pictura
