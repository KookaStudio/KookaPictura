#include "layers_panel.h"

#include "layers_panel_internal.h"
#include "command_ids.h"
#include "commands.h"
#include "dialogs.h"
#include "fill_layer_editor.h"
#include "layer_new_dialog.h"
#include "layer_style_dialog.h"
#include "color_panel.h"
#include "memory_refusal.h"

#include "api/layers_bridge.h"

#include <QtCore/QHash>
#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <QtCore/QStringList>

namespace pictura {

namespace {

void recordLayerCommand(CommandRegistry* registry, const char* id, const QJsonObject& params = {})
{
    if (registry) {
        registry->recordCommand(QString::fromLatin1(id), CommandParams{params});
    }
}

QJsonObject layerSpecParams(const LayerNewSpec& spec, bool group)
{
    QJsonObject params;
    params.insert(QStringLiteral("name"), spec.name);
    params.insert(QStringLiteral("color"), spec.color);
    params.insert(QStringLiteral("blend"), spec.blend);
    params.insert(QStringLiteral("opacity"), spec.opacity);
    if (!group) {
        params.insert(QStringLiteral("neutralFill"), spec.neutralFill);
        params.insert(QStringLiteral("clipping"), spec.clipping);
    }
    return params;
}

} // namespace

void LayersPanel::recordLayerAction(const char* id, const QJsonObject& params)
{
    recordLayerCommand(registry_, id, params);
}

void LayersPanel::createFillLayerAction(const char* commandId, const QString& kind)
{
    if (!view_) {
        return;
    }
    const QColor fg = colors_ ? colors_->foreground() : QColor(Qt::black);
    FillLayerCreation created;
    if (!createFillLayerFromDialog(*view_, kind, fg, this, false, &created)) {
        return;
    }
    recordLayerAction(commandId,
                      QJsonObject{{QStringLiteral("kind"), created.kind},
                                  {QStringLiteral("payload"), created.payload},
                                  {QStringLiteral("name"), created.name},
                                  {QStringLiteral("color"), created.color},
                                  {QStringLiteral("blend"), created.blend},
                                  {QStringLiteral("opacity"), created.opacity},
                                  {QStringLiteral("clipping"), created.clipping}});
}

void LayersPanel::syncEditTarget()
{
    // Mirrors the bridge's `active_mask_target`: a target only routes strokes
    // while its layer is the active one.
    const QString target = view_ ? mask_edit_target_get(*view_) : QString();
    const int at = target.indexOf(QStringLiteral("/@sf"));
    const QString base = at >= 0 ? target.left(at) : target;
    const bool mask = !target.isEmpty() && base == layer_selection_anchor(*view_);
    if (mask != maskEditing_) {
        maskEditing_ = mask;
        emit editTargetChanged(mask);
    }
}

void LayersPanel::syncMaskSolo()
{
    // A solo tied to another layer ends when the current layer changes (a layer
    // thumbnail/row click, another layer's mask thumbnail, a menu, anything):
    // the mask plane belongs to its own layer, so showing the composite again.
    if (!view_) {
        return;
    }
    const auto basePath = [](const QString& path) {
        const int at = path.indexOf(QStringLiteral("/@sf"));
        return at >= 0 ? path.left(at) : path;
    };
    const QString active = layer_selection_anchor(*view_);
    const QString soloed = mask_solo_get(*view_);
    if (!soloed.isEmpty() && basePath(soloed) != active) {
        mask_solo_set(*view_, QString());
    }
    // The rubylith overlay follows the same rule; its path is positional, so
    // a structural edit that moves the layer ends it rather than letting it
    // land on another layer's mask.
    const QString overlay = mask_overlay_path(*view_);
    if (!overlay.isEmpty() && basePath(overlay) != active) {
        mask_overlay_toggle(*view_, overlay);
        emit maskDisplayChanged();
    }
}

void LayersPanel::addLayerAt(const QString& path)
{
    if (!view_) {
        return;
    }
    clearSolo();
    const QString created = view_->add_layer_in(path);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::PanelLayersNewLayer);
        refresh();
    } else {
        reportMemoryRefusal(this, tr("add a layer"));
    }
}

void LayersPanel::addGroupAt(const QString& path)
{
    if (!view_) {
        return;
    }
    clearSolo();
    const QString created = view_->add_group_in(path);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::PanelLayersNewGroup);
        expandPath(created);
        refresh();
    }
}

void LayersPanel::openNewLayerDialog()
{
    if (!view_) {
        return;
    }
    LayerNewSpec spec;
    if (!LayerNewDialog::get(false, this, &spec, {}, view_)) {
        return;
    }
    clearSolo();
    const QString created = view_->new_layer_dialog(layer_selection_anchor(*view_), spec.name, spec.color, spec.blend,
                                                    spec.opacity, 255, spec.neutralFill,
                                                    spec.clipping);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::LayerNewLayer,
                           layerSpecParams(spec, false));
        refresh();
    }
}

void LayersPanel::openNewGroupDialog()
{
    if (!view_) {
        return;
    }
    LayerNewSpec spec;
    if (!LayerNewDialog::get(true, this, &spec, {}, view_)) {
        return;
    }
    clearSolo();
    const QString created =
        view_->new_group_dialog(layer_selection_anchor(*view_), spec.name, spec.color, spec.blend, spec.opacity);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::LayerNewGroup,
                           layerSpecParams(spec, true));
        expandPath(created);
        refresh();
    }
}

void LayersPanel::openGroupFromLayersDialog()
{
    if (!view_) {
        return;
    }
    const QStringList paths = view_ ? selected_layer_paths(*view_) : QStringList{};
    if (paths.isEmpty()) {
        return;
    }
    LayerNewSpec spec;
    if (!LayerNewDialog::get(true, this, &spec, {}, view_)) {
        return;
    }
    clearSolo();
    const QString created = view_->group_from_layers_dialog(paths, spec.name, spec.color, spec.blend,
                                                            spec.opacity);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::LayerNewGroupFromLayers,
                           layerSpecParams(spec, true));
        expandPath(created);
        refresh();
    }
}

void LayersPanel::duplicateSelection()
{
    if (!view_) {
        return;
    }
    const QStringList paths = view_ ? selected_layer_paths(*view_) : QStringList{};
    if (paths.isEmpty()) {
        return;
    }
    clearSolo();
    const QStringList created = view_->duplicate_layers(paths);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::LayerDuplicateLayer);
        refresh();
    }
}

void LayersPanel::deleteSelection()
{
    if (!view_) {
        return;
    }
    const QStringList paths = view_ ? selected_layer_paths(*view_) : QStringList{};
    if (paths.isEmpty()) {
        return;
    }
    clearSolo();
    view_->delete_layers(paths);
    recordLayerCommand(registry_, command_ids::LayerDeleteLayer);
}

void LayersPanel::deleteActiveMask()
{
    if (!view_) {
        return;
    }
    const QString target = mask_edit_target_get(*view_);
    if (target.isEmpty()) {
        return;
    }
    // No confirmation dialog: Delete removes the mask without applying it, as
    // the mask menu's Delete Layer Mask does.
    if (target.endsWith(QStringLiteral("/@sf"))) {
        if (delete_layer_smart_filter_mask(*view_, target)) {
            refresh();
        }
    } else {
        layer_mask_delete_path(*view_, target);
    }
    syncEditTarget();
}

void LayersPanel::groupSelection()
{
    if (!view_) {
        return;
    }
    const QStringList paths = view_ ? selected_layer_paths(*view_) : QStringList{};
    if (paths.isEmpty()) {
        return;
    }
    clearSolo();
    const QString created = view_->group_layers(paths);
    if (!created.isEmpty()) {
        recordLayerCommand(registry_, command_ids::LayerGroupLayers);
        expandPath(created);
        refresh();
    }
}

void LayersPanel::ungroupSelection()
{
    if (!view_) {
        return;
    }
    const QStringList paths = view_ ? selected_layer_paths(*view_) : QStringList{};
    if (paths.isEmpty()) {
        return;
    }
    clearSolo();
    view_->ungroup_layers(paths);
    recordLayerCommand(registry_, command_ids::LayerUngroupLayers);
}

bool LayersPanel::canMoveCurrent(int delta) const
{
    if (!view_) {
        return false;
    }
    const QString path = view_ ? layer_selection_anchor(*view_) : QString();
    return !path.isEmpty() && canMovePath(path, delta);
}

bool LayersPanel::canMovePath(const QString& path, int delta) const
{
    return view_ && !path.isEmpty() && pictura::can_move_layer_path(*view_, path, delta);
}

void LayersPanel::moveCurrent(int delta)
{
    if (!view_) {
        return;
    }
    const QString path = view_ ? layer_selection_anchor(*view_) : QString();
    if (path.isEmpty() || !canMovePath(path, delta)) {
        return;
    }
    clearSolo();
    if (view_->move_layer_path(path, delta)) {
        recordLayerAction(delta > 0 ? command_ids::PanelLayersMoveUp
                                    : command_ids::PanelLayersMoveDown);
    }
}

void LayersPanel::createLayerAtAnchor()
{
    if (!view_) {
        return;
    }
    addLayerAt(layer_selection_anchor(*view_));
}

void LayersPanel::createGroupAtAnchor()
{
    if (!view_) {
        return;
    }
    addGroupAt(layer_selection_anchor(*view_));
}

void LayersPanel::moveAnchor(int delta)
{
    moveCurrent(delta);
}

void LayersPanel::editAnchor()
{
    if (!view_) {
        return;
    }
    emit editContentRequested(layer_selection_anchor(*view_));
}

void LayersPanel::refineMaskAtAnchor()
{
    if (view_) {
        openRefineMask(layer_selection_anchor(*view_));
    }
}

void LayersPanel::openMaskOptionsFromMenu()
{
    openMaskOptions();
}

void LayersPanel::deletePathFromFooter(const QString& path)
{
    if (!view_ || path.isEmpty() || !layers_can_delete(*view_, QStringList{path})) {
        return;
    }
    clearSolo();
    view_->delete_layers(QStringList{path});
    refresh();
}

void LayersPanel::toggleSolo(const QString& path)
{
    if (path.isEmpty() || !view_) {
        return;
    }
    if (solo_active(*view_)) {
        restoreSolo();
        return;
    }
    solo_set(*view_, path);
}

void LayersPanel::restoreSolo()
{
    if (view_) {
        solo_restore(*view_);
    }
}

void LayersPanel::clearSolo()
{
    // End any mask solo view too: every shared reset (add/duplicate/group/
    // ungroup/delete) restores the composite.
    endMaskSoloView();
    if (view_) {
        solo_clear(*view_);
    }
}

void LayersPanel::endMaskSoloView()
{
    if (!view_) {
        return;
    }
    mask_solo_set(*view_, QString());
    const QString overlay = mask_overlay_path(*view_);
    if (!overlay.isEmpty()) {
        mask_overlay_toggle(*view_, overlay);
        emit maskDisplayChanged();
    }
}

void LayersPanel::openBackgroundConversion(const QString& path)
{
    if (!view_ || path.isEmpty()) {
        return;
    }
    LayerNewSpec spec;
    if (bgConvertArmed_) {
        if (!bgConvertAccept_) {
            return;
        }
        spec.name = bgConvertName_;
        spec.color = bgConvertColor_;
    } else {
        const QString defaultName = view_->next_layer_name(QStringLiteral("Layer"));
        if (!LayerNewDialog::getNameColor(this, defaultName, &spec)) {
            return;
        }
    }
    if (view_->convert_background(path, spec.name, spec.color)) {
        refresh();
    }
}

void LayersPanel::applyFxButton(bool alt)
{
    if (!view_) {
        return;
    }
    if (alt) {
        layer_style_set_all_visible(*view_, !layer_style_any_visible(*view_, true));
    } else {
        openLayerStyle(layer_selection_anchor(*view_));
    }
}

void LayersPanel::openLayerStyle(const QString& path, const QString& effect)
{
    if (!view_ || path.isEmpty() || !layer_style_can_edit(*view_, path)) {
        return;
    }
    LayerStyleDialog dialog(view_, path, effect, this);
    if (!runPanelDialog(dialog)) {
        // A rejected dialog drops its live edits; the driver path skips exec.
        dialog.reject();
    }
    refresh();
}

void LayersPanel::toggleEffectVisibility(const QModelIndex& index, const QString& kind)
{
    if (!view_) {
        return;
    }
    const QString path = pathForProxyIndex(index);
    const int at = path.indexOf(QStringLiteral("/@fx"));
    if (at < 0) {
        return;
    }
    const QString base = path.left(at);
    const bool on = !index.data(VisibleRole).toBool();
    if (kind == QLatin1String("layer-effects")) {
        if (layer_style_set(*view_, base, QStringLiteral("fx.visible"), on ? 1.0 : 0.0)) {
            layer_style_commit(*view_,
                               on ? tr("Enable Layer Effects") : tr("Disable Layer Effects"));
        }
    } else {
        const QString effect = path.mid(at + 5);
        if (layer_style_set(*view_, base, effect + QStringLiteral(".on"), on ? 1.0 : 0.0)) {
            layer_style_commit(*view_, (on ? tr("Show %1") : tr("Hide %1"))
                                            .arg(index.data(Qt::DisplayRole).toString()));
        }
    }
    refresh();
}

} // namespace pictura
