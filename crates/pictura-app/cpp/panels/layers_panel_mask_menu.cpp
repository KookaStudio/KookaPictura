#include "memory_refusal.h"
// The Layers panel's action strip (including the mask and trash buttons) at the
// foot of the panel, the vector-mask thumbnail menu, and the Refine Mask and
// Layer Mask Display Options dialogs the layer-mask thumbnail menu opens (that
// menu itself is in layers_panel_menu.cpp).

#include "layers_panel.h"
#include "adjustment_catalogue.h"
#include "adjustment_layer_create.h"
#include "channels_panel.h"
#include "commands.h"

#include "dialogs.h"
#include "icons.h"
#include "mask_display_options_dialog.h"
#include "refine_edge_dialog.h"
#include "preferences.h"

#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "api/selection_bridge.h"

#include <rust/cxx.h>

#include <vector>

#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QToolButton>

namespace pictura {

void LayersPanel::setChannelsPanel(ChannelsPanel* channels)
{
    channels_ = channels;
    updateSelectiveColorAvailability();
}

void LayersPanel::updateSelectiveColorAvailability()
{
    if (selectiveColorAction_) {
        selectiveColorAction_->setEnabled(canCreateAdjustment(QStringLiteral("selective-color")));
    }
}

bool LayersPanel::canCreateAdjustment(const QString& kind) const
{
    // A pending transform locks layer creation, as it locks the Layer menu.
    return view_ && !transformPending_ && adjustment_document_takes(*view_, kind, true)
        && (!adjustmentRequiresCompositeChannel(kind) || !channels_
                     || channels_->isCompositeChannelActive(view_));
}

bool LayersPanel::createAdjustment(const QString& kind, bool showNewLayerDialog)
{
    AdjustmentLayerCreation created;
    if (!canCreateAdjustment(kind)
        || !createAdjustmentLayer(kind, this, showNewLayerDialog, [this]() { return view_; },
                                  &created)) {
        return false;
    }
    QJsonObject params;
    params.insert(QStringLiteral("kind"), created.kind);
    params.insert(QStringLiteral("name"), created.name);
    params.insert(QStringLiteral("color"), created.color);
    params.insert(QStringLiteral("blend"), created.blend);
    params.insert(QStringLiteral("opacity"), created.opacity);
    params.insert(QStringLiteral("clipping"), created.clipping);
    recordLayerAction("layer.new.adjustment", params);
    refresh();
    return true;
}

void LayersPanel::addAdjustmentMenuAction(QMenu* menu, const AdjustmentKind& entry)
{
    QAction* action =
        menu->addAction(entry.layerEllipsis ? entry.title + QStringLiteral("…") : entry.title);
    const QString kind = entry.kind;
    if (adjustmentRequiresCompositeChannel(kind)) {
        selectiveColorAction_ = action;
    }
    connect(menu, &QMenu::aboutToShow, action, [this, action, kind] {
        action->setEnabled(canCreateAdjustment(kind));
    });
    connect(action, &QAction::triggered, this, [this, kind] {
        if (canCreateAdjustment(kind) && view_->add_adjustment(kind)) {
            QJsonObject params;
            params.insert(QStringLiteral("kind"), kind);
            params.insert(QStringLiteral("name"), QString());
            params.insert(QStringLiteral("color"), 0);
            params.insert(QStringLiteral("blend"), QStringLiteral("norm"));
            params.insert(QStringLiteral("opacity"), 255);
            params.insert(QStringLiteral("clipping"), false);
            recordLayerAction("layer.new.adjustment", params);
        }
    });
}

void LayersPanel::syncStripButtons()
{
    if (!maskButton_ || !deleteButton_) {
        return;
    }
    updateSelectiveColorAvailability();
    const bool hasDocument = view_ != nullptr;
    // A pending transform disables the action strip until it is resolved; the
    // layer list itself stays selectable.
    const bool usable = hasDocument && !transformPending_;
    for (QToolButton* button : stripButtons_) {
        button->setEnabled(usable);
    }
    if (!usable) {
        return;
    }
    // The Link button follows the selection's link state: it links the selected
    // layers, or unlinks them when they already share a set.
    const QStringList paths = targetPaths();
    const bool linked = !paths.isEmpty() && view_->linked_together(paths);
    linkButton_->setEnabled(!paths.isEmpty());
    linkButton_->setIcon(pictura::icon(linked ? QStringLiteral("layers.unlink2")
                                              : QStringLiteral("layers.link")));
    linkButton_->setToolTip(linked ? tr("Unlink Layers") : tr("Link Layers"));
    // CS6 adds a layer mask first, then a vector mask; with both there is
    // nothing left to add.
    const bool layerMask = view_ && layer_mask_present(*view_);
    const bool vectorMask = view_ && vector_mask_present(*view_);
    maskButton_->setEnabled(!(layerMask && vectorMask));
    maskButton_->setToolTip(!layerMask    ? tr("Add layer mask")
                            : !vectorMask ? tr("Add vector mask")
                                          : tr("Add a mask"));
    // The trash deletes the vector mask of a doubly-masked layer, else the
    // selection, which must leave the document a layer.
    deleteButton_->setEnabled(view_
                              && (!trashVectorMaskPath().isEmpty()
                                  || layers_can_delete(*view_, targetPaths())));
}

void LayersPanel::addMaskFromButton(bool alt)
{
    if (!view_) {
        return;
    }
    if (!layer_mask_present(*view_)) {
        if (!layer_mask_add(*view_, alt                      ? QStringLiteral("hide-all")
                               : view_->has_selection() ? QStringLiteral("reveal-selection")
                                                        : QStringLiteral("reveal-all"))) {
            reportMemoryRefusal(this, tr("add layer mask"));
        }
    } else if (!vector_mask_present(*view_)) {
        vector_mask_add(*view_, alt ? QStringLiteral("hide-all") : QStringLiteral("reveal-all"));
    }
    syncStripButtons();
}

void LayersPanel::populateVectorMaskMenu(QMenu& menu, const QString& path)
{
    const auto add = [this, &menu](const char* id, const QString& label) {
        const QString command = QString::fromLatin1(id);
        QAction* action = registry_ ? registry_->detachedAction(command, &menu) : nullptr;
        if (!action) {
            return;
        }
        action->setText(label);
        menu.addAction(action);
        connect(action, &QAction::triggered, this, [this, command]() {
            if (registry_) {
                registry_->dispatch(command);
            }
        });
    };
    const bool disabled = view_ && vector_mask_disabled_path(*view_, path);
    add(disabled ? command_ids::LayerVectorMaskEnable : command_ids::LayerVectorMaskDisable,
        disabled ? tr("Enable Vector Mask") : tr("Disable Vector Mask"));
    menu.addSeparator();
    add(command_ids::LayerVectorMaskDelete, tr("Delete Vector Mask"));
    add(command_ids::LayerRasterizeVectorMask, tr("Rasterize Vector Mask"));
}

QString LayersPanel::trashVectorMaskPath() const
{
    // Read the selected row, not the active layer: the current row can sit
    // outside the selection (Ctrl+arrow), and the trash acts on the selection.
    const QStringList paths = targetPaths();
    if (!view_ || paths.size() != 1) {
        return {};
    }
    const QString& path = paths.first();
    return layer_mask_present_path(*view_, path) && vector_mask_present_path(*view_, path)
               ? path
               : QString();
}

void LayersPanel::deleteFromTrash()
{
    if (!view_) {
        return;
    }
    const QString vectorMask = trashVectorMaskPath();
    if (!vectorMask.isEmpty()) {
        if (confirmDeleteVectorMask()) {
            vector_mask_delete_path(*view_, vectorMask);
        }
        return;
    }
    deleteSelection();
}

bool LayersPanel::confirmDeleteVectorMask()
{
    const auto prefs = loadPreferences();
    if (!prefs.confirmDeleteVectorMask) {
        return true;
    }
    QMessageBox box(QMessageBox::Warning, QStringLiteral("Kooka Pictura"),
                    tr("Delete Vector Mask?"), QMessageBox::Ok | QMessageBox::Cancel, this);
    box.setObjectName(QStringLiteral("deleteVectorMaskPrompt"));
    box.setDefaultButton(QMessageBox::Ok);
    auto* dontShow = new QCheckBox(tr("Don't show again"), &box);
    dontShow->setObjectName(QStringLiteral("deleteVectorMaskDontShowAgain"));
    box.setCheckBox(dontShow);
    const bool ok = dialogDriver_ ? dialogDriver_(box) : box.exec() == QMessageBox::Ok;
    if (ok && dontShow->isChecked()) {
        const auto before = loadPreferences();
        auto after = before;
        after.confirmDeleteVectorMask = false;
        savePreferences(before, after);
    }
    return ok;
}

bool LayersPanel::runPanelDialog(QDialog& dialog)
{
    return dialogDriver_ ? dialogDriver_(dialog) : runDialog(dialog, this) == QDialog::Accepted;
}

void LayersPanel::openRefineMask(const QString& path)
{
    if (!view_ || !refine_mask_available(*view_, path)) {
        return;
    }
    RefineEdgeDialog dialog(view_, this, path);
    if (runPanelDialog(dialog) && view_) {
        const std::vector<double> dabValues = dialog.dabValues();
        const ::rust::Slice<const double> dabs(dabValues.data(), dabValues.size());
        refine_mask_apply(*view_, path, dialog.smartRadius(), dialog.radius(), dialog.smooth(),
                          dialog.feather(), dialog.contrast(), dialog.shiftEdge(), dabs,
                          dialog.decontaminate(), dialog.amount(), dialog.outputTo());
    }
}

void LayersPanel::openMaskOptions()
{
    if (!view_) {
        return;
    }
    MaskDisplayOptionsDialog dialog(QColor::fromRgba(mask_display_color(*view_)),
                                    mask_display_opacity(*view_), this);
    if (runPanelDialog(dialog) && view_) {
        set_mask_display_options(*view_, dialog.color().rgba(), dialog.opacity());
        emit maskDisplayChanged();
    }
}

QString LayersPanel::maskButtonToolTipForTest() const
{
    return maskButton_ ? maskButton_->toolTip() : QString();
}

bool LayersPanel::maskButtonEnabledForTest() const
{
    return maskButton_ && maskButton_->isEnabled();
}

void LayersPanel::clickMaskButtonForTest()
{
    if (maskButton_) {
        maskButton_->click();
    }
}

void LayersPanel::altClickMaskButtonForTest()
{
    addMaskFromButton(true);
}

bool LayersPanel::deleteButtonEnabledForTest() const
{
    return deleteButton_ && deleteButton_->isEnabled();
}

void LayersPanel::clickDeleteButtonForTest()
{
    if (deleteButton_) {
        deleteButton_->click();
    }
}

QStringList LayersPanel::vectorMenuTextsForTest(const QString& path)
{
    QMenu menu;
    populateVectorMaskMenu(menu, path);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

void LayersPanel::setDialogDriverForTest(std::function<bool(QDialog&)> driver)
{
    dialogDriver_ = std::move(driver);
}

} // namespace pictura
