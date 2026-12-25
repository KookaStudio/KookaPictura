#include "layers_panel.h"

#include "api/layers_api.h"
#include "dialogs.h"

#include "layer_new_dialog.h"
#include "layer_style_dialog.h"
#include "layers_filter_bar.h"
#include "layers_filter_proxy.h"
#include "layers_panel_internal.h"

#include "command_ids.h"
#include "icons.h"
#include "percent_field.h"
#include "session.h"

#include "api/layers_bridge.h"

#include <QtCore/QAbstractItemModel>
#include <QtCore/QEvent>
#include <QtCore/QHash>
#include <QtCore/QItemSelection>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QMimeData>
#include <QtCore/QModelIndex>
#include <QtCore/QPoint>
#include <QtCore/QSet>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtCore/QVariant>
#include <QtCore/QVector>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QFont>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/private/qkeymapper_p.h>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtGui/QPen>
#include <QtGui/QPixmap>
#include <QtWidgets/QAbstractItemView>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

#include <array>
#include <functional>
#include <memory>
#include <utility>


namespace pictura {

namespace {

constexpr int kOpacityShortcutWindowMs = 500;

int opacityDigit(const QKeyEvent* event, bool shifted)
{
    const auto digitOf = [](int key) {
        return key >= Qt::Key_0 && key <= Qt::Key_9 ? key - Qt::Key_0 : -1;
    };
    if (const int digit = digitOf(event->key()); digit >= 0 || !shifted) {
        return digit;
    }
    // The resulting punctuation varies by layout, so match Qt's native
    // shortcut candidate for Shift plus the underlying number key.
    for (const auto candidate : QKeyMapper::possibleKeys(event)) {
        if ((candidate.keyboardModifiers() & ~Qt::KeypadModifier) == Qt::ShiftModifier) {
            if (const int digit = digitOf(candidate.key()); digit >= 0) {
                return digit;
            }
        }
    }
    return -1;
}

} // namespace

void LayersPanel::setupOpacityShortcut()
{
    opacityShortcutTimer_ = new QTimer(this);
    opacityShortcutTimer_->setSingleShot(true);
    opacityShortcutTimer_->setTimerType(Qt::PreciseTimer);
    connect(opacityShortcutTimer_, &QTimer::timeout, this,
            [this] { finishOpacityShortcut(); });
}

bool LayersPanel::canUseOpacityShortcut(const QWidget* source, bool fill) const
{
    return view_ && source->hasFocus() && !QApplication::activePopupWidget()
        && !QApplication::activeModalWidget() && !transformPending_ && !gesture_.valid
        && (fill ? fill_ : opacity_)->isEnabled();
}

bool LayersPanel::filterOpacityShortcut(QWidget* source, QEvent* event)
{
    const auto type = event->type();
    if (type == QEvent::FocusOut || type == QEvent::MouseButtonPress
        || type == QEvent::MouseButtonDblClick) {
        clearOpacityShortcut();
        return false;
    }
    if (type != QEvent::KeyPress && type != QEvent::ShortcutOverride) {
        return false;
    }
    auto* key = static_cast<QKeyEvent*>(event);
    if (key->key() == Qt::Key_Shift) {
        return false;
    }
    const auto modifiers = key->modifiers() & ~Qt::KeypadModifier;
    const bool fill = modifiers == Qt::ShiftModifier;
    const int digit = modifiers == Qt::NoModifier || fill ? opacityDigit(key, fill) : -1;
    if (digit < 0 || !canUseOpacityShortcut(source, fill)) {
        clearOpacityShortcut();
        return false;
    }
    if (type == QEvent::ShortcutOverride) {
        // A registered shortcut can consume the key before the widget sees a
        // press. Keep the old digit from committing while Qt resolves the key.
        if (!key->isAutoRepeat() && opacityShortcut_.elapsed.isValid()) {
            if (opacityShortcut_.awaitingPress) {
                clearOpacityShortcut();
            } else {
                opacityShortcut_.awaitingPress = true;
                QTimer::singleShot(0, this, [this] {
                    if (opacityShortcut_.awaitingPress) {
                        clearOpacityShortcut();
                    }
                });
            }
        }
        return false;
    }
    if (key->isAutoRepeat()) {
        key->accept();
        return true;
    }

    QStringList paths = propertyPaths();
    if (paths.isEmpty()) {
        clearOpacityShortcut();
        return false;
    }
    key->accept();
    opacityShortcut_.awaitingPress = false;
    const quint64 generation = view_->document_generation();
    if (opacityShortcut_.elapsed.isValid() && opacityShortcut_.source == source
        && opacityShortcut_.generation == generation && opacityShortcut_.paths == paths) {
        if (opacityShortcut_.elapsed.hasExpired(kOpacityShortcutWindowMs)) {
            // A key can arrive after the deadline but before Qt delivers the timer.
            const QPointer<LayersPanel> panelGuard(this);
            const QPointer<QWidget> sourceGuard(source);
            const QPointer<PictureView> viewGuard(view_);
            finishOpacityShortcut();
            if (!panelGuard || !sourceGuard || !viewGuard || view_ != viewGuard.data()
                || !canUseOpacityShortcut(sourceGuard.data(), fill)
                || view_->document_generation() != generation || propertyPaths() != paths) {
                return true;
            }
        } else if (opacityShortcut_.fill == fill) {
            finishOpacityShortcut(digit);
            return true;
        }
    }

    opacityShortcut_.source = source;
    opacityShortcut_.generation = generation;
    opacityShortcut_.paths = std::move(paths);
    opacityShortcut_.firstDigit = digit;
    opacityShortcut_.fill = fill;
    opacityShortcut_.elapsed.start();
    opacityShortcutTimer_->start(kOpacityShortcutWindowMs);
    return true;
}

void LayersPanel::finishOpacityShortcut(int nextDigit)
{
    const auto pending = opacityShortcut_;
    clearOpacityShortcut();
    if (!pending.elapsed.isValid() || pending.awaitingPress || !pending.source
        || !canUseOpacityShortcut(pending.source, pending.fill)
        || pending.generation != view_->document_generation() || pending.paths != propertyPaths()) {
        return;
    }

    const int prefix = pending.firstDigit * 10;
    const int percent = nextDigit >= 0 ? prefix + nextDigit : (prefix == 0 ? 100 : prefix);
    const int value = qRound(percent * 255.0 / 100.0);
    if (pending.fill) {
        view_->set_layers_fill(pending.paths, value);
    } else {
        view_->set_layers_opacity(pending.paths, value);
    }
}

void LayersPanel::clearOpacityShortcut()
{
    opacityShortcutTimer_->stop();
    opacityShortcut_ = {};
}

bool LayersPanel::rowControlAt(const QModelIndex& index, const QPoint& pos) const
{
    if (!delegate_ || !tree_ || !index.isValid()) {
        return false;
    }
    const QRect vr = tree_->visualRect(index);
    if (vr.isEmpty()) {
        return false;
    }
    return delegate_->eyeColumnContains(vr, index, pos)
        || delegate_->thumbRect(vr, index).contains(pos)
        || delegate_->maskThumbRect(vr, index).contains(pos)
        || delegate_->linkGlyphRect(vr, index).contains(pos)
        || delegate_->vectorMaskThumbRect(vr, index).contains(pos)
        || delegate_->vectorLinkGlyphRect(vr, index).contains(pos)
        || delegate_->lockRect(vr).contains(pos)
        || delegate_->fxRect(vr, index).contains(pos)
        || delegate_->listToggleRect(vr, index).contains(pos);
}

void LayersPanel::selectAdjustmentTarget(QString path, AdjustmentTarget target)
{
    PictureView* const source = view_;
    if (!source || path.isEmpty() || !resolvePendingTransform()
        || view_ != source || path != layer_selection_anchor(*view_)) return;
    const bool vector = target == AdjustmentTarget::VectorMask;
    const bool mask = target == AdjustmentTarget::LayerMask
        || (vector && mask_edit_target_get(*view_) == path);
    if (vector && paths_active(*view_) != -4 && !paths_set_active(*view_, -4)) return;
    if (!mask_edit_target_set(*view_, mask ? path : QString())) return;
    mask_solo_set(*view_, QString());
    const int vectorBit = vector ? ActiveThumbVector
                                 : (activeThumbByPath_.value(path, 0) & ActiveThumbVector);
    setActiveThumb(path, vectorBit | (mask ? ActiveThumbMask : ActiveThumbContent));
    emit thumbnailActivated(path, target);
    refresh();
}

bool LayersPanel::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == tree_ && filterOpacityShortcut(tree_, event)) {
        return true;
    }
    if (watched == tree_->viewport() && event->type() == QEvent::MouseButtonPress) {
        clearOpacityShortcut();
    }
    if (watched == tree_->viewport()
        && (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove
            || event->type() == QEvent::Drop)) {
        auto* drag = static_cast<QDropEvent*>(event);
        if (drag->mimeData()->hasColor()) {
            const QModelIndex index = tree_->indexAt(drag->position().toPoint());
            const QString target = owningLayerPath(pathForProxyIndex(index));
            const QColor color = drag->mimeData()->colorData().value<QColor>();
            if (!view_ || !color.isValid()
                || (event->type() != QEvent::DragEnter && target.isEmpty())
                || (event->type() == QEvent::Drop && !apply_swatch_drop(*view_, target, color.rgba()))) {
                drag->ignore();
            } else {
                drag->setDropAction(Qt::CopyAction);
                drag->accept();
            }
            return true;
        }
    }
    if (auto* button = qobject_cast<QToolButton*>(watched)) {
        const QString dropAction = button->property("layerDropAction").toString();
        if (!dropAction.isEmpty()) {
            if (event->type() == QEvent::DragEnter) {
                auto* drag = static_cast<QDragEnterEvent*>(event);
                if (tree_->isOwnLayerDrag(drag->mimeData())) {
                    drag->acceptProposedAction();
                    return true;
                }
            } else if (event->type() == QEvent::Drop) {
                auto* drop = static_cast<QDropEvent*>(event);
                if (tree_->isOwnLayerDrag(drop->mimeData())) {
                    const QStringList paths =
                        QString::fromUtf8(drop->mimeData()->data(kLayerMimeType))
                            .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
                    if (view_ && !paths.isEmpty()) {
                        if (dropAction == QLatin1String("delete")) {
                            view_->delete_layers(paths);
                        } else if (dropAction == QLatin1String("duplicate")) {
                            // A Background cannot be duplicated into a locked
                            // `Background copy`; convert it in place instead.
                            const QModelIndex row = model_->indexForPath(paths.first());
                            if (row.isValid()
                                && row.data(KindRole).toString()
                                    == QLatin1String("background")) {
                                openBackgroundConversion(paths.first());
                            } else {
                                view_->duplicate_layers(paths);
                            }
                        } else if (dropAction == QLatin1String("group")) {
                            view_->group_layers(paths);
                        }
                    }
                    drop->acceptProposedAction();
                    return true;
                }
            }
        }
    }
    if (watched == tree_->viewport()) {
        if (event->type() == QEvent::MouseMove || event->type() == QEvent::HoverMove) {
            auto* move = static_cast<QMouseEvent*>(event);
            const QModelIndex index = tree_->indexAt(move->position().toPoint());
            tree_->viewport()->setCursor(pictura::cursor(index.isValid() ? Qt::PointingHandCursor : Qt::ArrowCursor));
        } else if (event->type() == QEvent::Leave) {
            tree_->viewport()->unsetCursor();
        }
    }
    if (watched == tree_->viewport() && event->type() == QEvent::MouseButtonPress) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            const QPoint pos = mouse->position().toPoint();
            const QModelIndex index = tree_->indexAt(pos);
            const QString rowPath = index.isValid() ? pathForProxyIndex(index) : QString();
            const bool onControl = index.isValid() && rowControlAt(index, pos);
            const bool wasActive =
                view_ && index.isValid() && rowPath == layer_selection_anchor(*view_);
            if (index.isValid() && index.data(ExpandableRole).toBool()) {
                const QRect chevron =
                    delegate_->chevronRect(tree_->visualRect(index), index);
                if (chevron.contains(pos)) {
                    tree_->setExpanded(index, !tree_->isExpanded(index));
                    return true;
                }
            }
            // A transform is pending: a click that changes the active layer or
            // hits a row control resolves it first, and a Cancel answer leaves
            // the active layer and the transform alone. A plain click on the
            // already-active row asks nothing.
            if (index.isValid() && view_) {
                const bool mutates = onControl
                    || rowPath != layer_selection_anchor(*view_);
                if (mutates && !resolvePendingTransform()) {
                    return true;
                }
            }
            if (index.isValid()) {
                const QRect vr = tree_->visualRect(index);
                const QRect listToggle = delegate_->listToggleRect(vr, index);
                if (!listToggle.isEmpty() && listToggle.contains(pos)) {
                    toggleLists(pathForProxyIndex(index));
                    return true;
                }
            }
            // A layer-effects group or effect row owns only its eye; a click
            // elsewhere selects the row and reaches no layer control.
            const QString rowKind = index.data(KindRole).toString();
            if (rowKind == QLatin1String("layer-effects")
                || rowKind == QLatin1String("layer-effect")) {
                if (delegate_->eyeColumnContains(tree_->visualRect(index), index, pos)) {
                    toggleEffectVisibility(index, rowKind);
                    return true;
                }
                return false;
            }
            // A plain click on a styled layer's fx badge expands or collapses
            // its effects group (Alt is the Hide/Show All Effects gesture).
            if (index.isValid() && index.data(HasLayerStyleRole).toBool()
                && !(mouse->modifiers() & Qt::AltModifier)) {
                const QRect fx = delegate_->fxRect(tree_->visualRect(index), index);
                if (!fx.isEmpty() && fx.contains(pos)) {
                    toggleLists(pathForProxyIndex(index));
                    return true;
                }
            }
            if (index.isValid() && (mouse->modifiers() & Qt::ControlModifier)) {
                const QRect thumb = delegate_->thumbRect(tree_->visualRect(index), index);
                if (!thumb.isEmpty() && thumb.contains(pos)) {
                    // Ctrl+click the thumbnail selects the layer's pixels;
                    // consume the click so it starts no drag and opens no editor.
                    if (view_) {
                        view_->select_layer_alpha(pathForProxyIndex(index));
                    }
                    return true;
                }
            }
            // The mask's own controls: Shift-click the mask thumbnail toggles
            // its enabled bit; a plain click makes it the mask edit target (the
            // brush, fill, and filters then write its coverage); a click on the
            // link glyph toggles its linkage. All are consumed so they never
            // rename, select, or start a drag.
            if (index.isValid() && view_) {
                const QRect vr = tree_->visualRect(index);
                const QString maskRowKind = index.data(KindRole).toString();
                if (maskRowKind == QLatin1String("smart-filters")) {
                    const QRect maskThumb = delegate_->maskThumbRect(vr, index);
                    const Qt::KeyboardModifiers mods = mouse->modifiers();
                    if (!maskThumb.isEmpty() && maskThumb.contains(pos)
                        && !(mods & Qt::ControlModifier)
                        && !(mods & ~(Qt::AltModifier | Qt::ShiftModifier))) {
                        const QString groupPath = pathForProxyIndex(index);
                        const int at = groupPath.indexOf(QStringLiteral("/@sf"));
                        const QString base = at >= 0 ? groupPath.left(at) : groupPath;
                        const auto selectOwner = [&] {
                            const QModelIndex owner = delegate_->owningLayer(index);
                            if (owner.isValid()) {
                                tree_->selectionModel()->select(
                                    owner, QItemSelectionModel::ClearAndSelect);
                                tree_->setCurrentIndex(owner);
                            }
                        };
                        const bool alt = mods.testFlag(Qt::AltModifier);
                        const bool shift = mods.testFlag(Qt::ShiftModifier);
                        if (alt && shift) {
                            selectOwner();
                            mask_overlay_toggle(*view_, groupPath);
                            emit maskDisplayChanged();
                            return true;
                        }
                        if (shift) {
                            if (set_layer_smart_filter_mask_enabled(
                                    *view_, base, index.data(MaskDisabledRole).toBool())) {
                                refresh();
                            }
                            return true;
                        }
                        selectOwner();
                        const int vector =
                            activeThumbByPath_.value(base, 0) & ActiveThumbVector;
                        setActiveThumb(base, vector);
                        mask_edit_target_set(*view_, groupPath);
                        if (alt) {
                            const QString soloed = mask_solo_get(*view_);
                            mask_solo_set(*view_, soloed == groupPath ? QString() : groupPath);
                        } else {
                            mask_solo_set(*view_, QString());
                        }
                        syncEditTarget();
                        refresh();
                        return true;
                    }
                }
                // A plain layer-thumbnail click returns to editing the layer's
                // pixels; the click still selects the row or starts a drag.
                const QRect layerThumb = delegate_->thumbRect(vr, index);
                if (!layerThumb.isEmpty() && layerThumb.contains(pos)
                    && !(mouse->modifiers() & Qt::ControlModifier)) {
                    const QString oldTarget = mask_edit_target_get(*view_);
                    mask_edit_target_set(*view_, QString());
                    mask_solo_set(*view_, QString());
                    if (oldTarget.endsWith(QStringLiteral("/@sf")) && model_) {
                        model_->setActiveThumb(oldTarget, 0);
                        model_->setMaskTarget(oldTarget, false);
                    }
                    syncEditTarget();
                }
                const QRect maskThumb = delegate_->maskThumbRect(vr, index);
                const auto selectRow = [&] {
                    // Do it before setting the mask target: the selection model
                    // emits current/selection changes, and `set_layer_target`
                    // drops a mask target that does not match the new anchor.
                    tree_->selectionModel()->select(index,
                                                    QItemSelectionModel::ClearAndSelect);
                    tree_->setCurrentIndex(index);
                };
                if (!maskThumb.isEmpty() && maskThumb.contains(pos)
                    && mouse->modifiers().testFlag(Qt::ControlModifier)) {
                    // Ctrl-click loads the mask coverage as a selection; adding
                    // Shift or Alt combines it. It must not fall through to the
                    // tree's Ctrl-click row toggle.
                    QString mode = QStringLiteral("new");
                    const bool shift = mouse->modifiers().testFlag(Qt::ShiftModifier);
                    const bool alt = mouse->modifiers().testFlag(Qt::AltModifier);
                    if (shift && alt) {
                        mode = QStringLiteral("intersect");
                    } else if (shift) {
                        mode = QStringLiteral("add");
                    } else if (alt) {
                        mode = QStringLiteral("subtract");
                    }
                    selectRow();
                    view_->mask_selection(rowPath, mode);
                    return true;
                }
                const Qt::KeyboardModifiers rubylith = Qt::AltModifier | Qt::ShiftModifier;
                if (!maskThumb.isEmpty() && maskThumb.contains(pos)
                    && (mouse->modifiers() & rubylith) == rubylith) {
                    // Alt+Shift-click toggles the rubylith overlay. It is
                    // display only, so it leaves the edit target alone, but it
                    // selects the row: the overlay belongs to the current layer
                    // and ends when that changes (syncMaskSolo).
                    selectRow();
                    mask_overlay_toggle(*view_, rowPath);
                    emit maskDisplayChanged();
                    return true;
                }
                if (!maskThumb.isEmpty() && maskThumb.contains(pos)) {
                    const int start = wasActive ? index.data(ActiveThumbRole).toInt()
                                                : ActiveThumbContent;
                    const bool alt = mouse->modifiers().testFlag(Qt::AltModifier);
                    const bool shift = mouse->modifiers().testFlag(Qt::ShiftModifier);
                    selectRow();
                    if (shift) {
                        // Toggling the enabled bit keeps any solo on this mask:
                        // the solo shows the mask's stored coverage, not what the
                        // mask does to the layer (see ui/mask-solo-view).
                        layer_mask_set_enabled_path(*view_, rowPath,
                                                    index.data(MaskDisabledRole).toBool());
                        return true;
                    }
                    setActiveThumb(rowPath, (start & ActiveThumbVector) | ActiveThumbMask);
                    mask_edit_target_set(*view_, rowPath);
                    emit thumbnailActivated(rowPath, AdjustmentTarget::LayerMask);
                    if (alt) {
                        // Alt toggles the mask solo view on this thumbnail; a
                        // second Alt-click on the same mask restores.
                        const QString soloed = mask_solo_get(*view_);
                        mask_solo_set(*view_, soloed == rowPath ? QString() : rowPath);
                        refresh();
                        return true;
                    }
                    // Any other mask-thumb click restores the composite.
                    mask_solo_set(*view_, QString());
                    refresh();
                    return true;
                }
                const QRect linkGlyph = delegate_->linkGlyphRect(vr, index);
                if (!linkGlyph.isEmpty() && linkGlyph.contains(pos)) {
                    layer_mask_set_linked_path(*view_, rowPath,
                                               !index.data(MaskLinkedRole).toBool());
                    return true;
                }
                // The vector mask's own controls, mirroring the layer mask.
                const QRect vectorThumb = delegate_->vectorMaskThumbRect(vr, index);
                if (!vectorThumb.isEmpty() && vectorThumb.contains(pos)) {
                    const bool shift = mouse->modifiers().testFlag(Qt::ShiftModifier);
                    const int start = wasActive ? index.data(ActiveThumbRole).toInt()
                                                : ActiveThumbContent;
                    selectRow();
                    if (shift) {
                        vector_mask_set_enabled_path(
                            *view_, rowPath, index.data(VectorMaskDisabledRole).toBool());
                        return true;
                    }
                    const int next = (start & ActiveThumbVector)
                        ? ((start & ~ActiveThumbVector) ? (start & ~ActiveThumbVector)
                                                        : ActiveThumbContent)
                        : (start | ActiveThumbVector);
                    setActiveThumb(rowPath, next);
                    // The mask's Paths row follows its thumbnail, so the path
                    // tools edit the vector mask while it is active (CS6).
                    if (!index.data(LayerRowShapeRole).toBool()) {
                        if (next & ActiveThumbVector) {
                            paths_set_active(*view_, -4);
                        } else if (paths_active(*view_) == -4) {
                            paths_set_active(*view_, -2);
                        }
                    }
                    mask_edit_target_set(*view_, (next & ActiveThumbMask) ? rowPath : QString());
                    emit thumbnailActivated(rowPath, (next & ActiveThumbVector)
                            ? AdjustmentTarget::VectorMask
                            : (next & ActiveThumbMask) ? AdjustmentTarget::LayerMask
                                                       : AdjustmentTarget::Content);
                    mask_solo_set(*view_, QString());
                    syncEditTarget();
                    return true;
                }
                const QRect vectorLink = delegate_->vectorLinkGlyphRect(vr, index);
                if (!vectorLink.isEmpty() && vectorLink.contains(pos)) {
                    vector_mask_set_linked_path(*view_, rowPath,
                                                !index.data(VectorMaskLinkedRole).toBool());
                    return true;
                }
                // A plain or Alt click on the image thumbnail makes it the edit
                // target and still selects the row (which activates the layer).
                const QRect imageThumb = delegate_->thumbRect(vr, index);
                if (!imageThumb.isEmpty() && imageThumb.contains(pos)
                    && !(mouse->modifiers() & Qt::ControlModifier)) {
                    const int start = wasActive ? index.data(ActiveThumbRole).toInt()
                                                : ActiveThumbContent;
                    mask_solo_set(*view_, QString());
                    setActiveThumb(rowPath,
                                   (start & ActiveThumbVector) | ActiveThumbContent);
                    emit thumbnailActivated(rowPath, AdjustmentTarget::Content);
                    return false;
                }
            }
            // An Alt-click on a row's fx badge toggles every layer's effects,
            // CS6's Show/Hide All Effects (a plain click leaves it to selection).
            if (index.isValid() && view_ && (mouse->modifiers() & Qt::AltModifier)) {
                const QRect fx = delegate_->fxRect(tree_->visualRect(index), index);
                if (!fx.isEmpty() && fx.contains(pos)) {
                    layer_style_set_all_visible(*view_,
                                                !layer_style_any_visible(*view_, true));
                    return true;
                }
            }
            // Alt-click on the line between two rows (outside the eye column)
            // clips the upper layer to the lower, or releases it, as CS6 does.
            if (index.isValid() && (mouse->modifiers() & Qt::AltModifier)
                && !delegate_->eyeColumnContains(tree_->visualRect(index), index, pos)) {
                const QRect row = tree_->visualRect(index);
                QModelIndex upper;
                if (pos.y() >= row.bottom() - kClipLineGrab) {
                    upper = index;
                } else if (pos.y() <= row.top() + kClipLineGrab) {
                    upper = tree_->indexAbove(index);
                }
                if (upper.isValid() && view_
                    && clipping_toggle(*view_, pathForProxyIndex(upper))) {
                    return true;
                }
            }
            // The Background's lock badge unlocks it: one click makes it an
            // ordinary layer, as Photoshop's lock icon does.
            if (index.isValid() && view_
                && index.data(KindRole).toString() == QLatin1String("background")
                && delegate_->lockRect(tree_->visualRect(index)).contains(pos)) {
                const QString path = pathForProxyIndex(index);
                if (view_->convert_background(path, view_->next_layer_name(QStringLiteral("Layer")),
                                              0)) {
                    refresh();
                }
                return true;
            }
            // A regular layer's lock badge unlocks it with one click; the
            // Background badge above converts instead.
            if (index.isValid() && view_ && index.data(LockBadgeRole).toInt() != 0
                && index.data(KindRole).toString() != QLatin1String("background")
                && delegate_->lockRect(tree_->visualRect(index)).contains(pos)) {
                view_->set_layers_lock(QStringList{pathForProxyIndex(index)},
                                       QStringLiteral("all"), false);
                QJsonObject params;
                params.insert(QStringLiteral("flag"), QStringLiteral("all"));
                params.insert(QStringLiteral("on"), false);
                recordLayerAction("layer.lock", params);
                return true;
            }
            if (index.isValid()
                && delegate_->eyeColumnContains(tree_->visualRect(index), index, pos)) {
                const QString path = pathForProxyIndex(index);
                const QString kind = index.data(KindRole).toString();
                if (view_ && kind.startsWith(QLatin1String("smart-filter"))) {
                    const int sf = path.indexOf(QLatin1String("/@sf"));
                    const QString base = sf >= 0 ? path.left(sf) : path;
                    const bool on = !index.data(VisibleRole).toBool();
                    if (kind == QLatin1String("smart-filters")) {
                        set_layer_smart_filters_enabled(*view_, base, on);
                    } else {
                        const int filterIndex =
                            path.mid(path.lastIndexOf(QLatin1Char('/')) + 1).toInt();
                        set_layer_smart_filter_visible(*view_, base, filterIndex, on);
                    }
                    return true;
                }
                if (mouse->modifiers() & Qt::AltModifier) {
                    toggleSolo(path);
                    return true;
                }
                QStringList targets = targetPaths();
                if (!targets.contains(path)) {
                    targets = QStringList{path};
                }
                const bool on = !model_->visibleInDocument(path);
                if (view_ && !targets.isEmpty()) {
                    // The bridge emits `layerVisibilityChanged`, which patches
                    // these rows synchronously, so a second quick toggle reads
                    // the new value instead of a stale one.
                    view_->set_layers_visible(targets, on);
                    QJsonObject params;
                    params.insert(QStringLiteral("visible"), on);
                    recordLayerAction("layer.visibility", params);
                }
                return true;
            }
            if (index.isValid() && view_ && mouse->modifiers() == Qt::NoModifier
                && !index.data(SyntheticRole).toBool() && !onControl) {
                mask_edit_target_set(*view_, QString());
                mask_solo_set(*view_, QString());
                setActiveThumb(rowPath, ActiveThumbContent);
                syncEditTarget();
                emit thumbnailActivated(rowPath, AdjustmentTarget::Content);
            }
        }
    }
    if (watched == tree_->viewport() && event->type() == QEvent::MouseButtonDblClick) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            const QPoint pos = mouse->position().toPoint();
            const QModelIndex index = tree_->indexAt(pos);
            // A pending transform resolves first, as on the single press.
            if (index.isValid() && view_) {
                const bool mutates = rowControlAt(index, pos)
                    || pathForProxyIndex(index) != layer_selection_anchor(*view_);
                if (mutates && !resolvePendingTransform()) {
                    return true;
                }
            }
            if (index.isValid()) {
                const QString rowKind = index.data(KindRole).toString();
                // A filter row reopens its dialog, as Edit Smart Filter… does.
                if (rowKind == QLatin1String("smart-filter")) {
                    const QString path = pathForProxyIndex(index);
                    const int at = path.indexOf(QStringLiteral("/@sf/"));
                    if (at >= 0) {
                        emit smartFilterEditRequested(path.left(at), path.mid(at + 5).toInt());
                    }
                    return true;
                }
                if (rowKind == QLatin1String("smart-filters")) {
                    return true;
                }
                // A layer-effects group row opens Blending Options and an effect
                // row opens that effect's page.
                if (rowKind == QLatin1String("layer-effects")
                    || rowKind == QLatin1String("layer-effect")) {
                    const QString path = pathForProxyIndex(index);
                    const int at = path.indexOf(QStringLiteral("/@fx"));
                    if (at >= 0) {
                        const QString base = path.left(at);
                        const QString effect = rowKind == QLatin1String("layer-effect")
                            ? path.mid(at + 5)
                            : QString();
                        openLayerStyle(base, effect);
                    }
                    return true;
                }
                // The mask thumbnail and link glyph own their clicks; a
                // double-click there must not rename or open a style.
                const QRect rowRect = tree_->visualRect(index);
                if (delegate_->maskThumbRect(rowRect, index).contains(pos)
                    || delegate_->linkGlyphRect(rowRect, index).contains(pos)
                    || delegate_->vectorMaskThumbRect(rowRect, index).contains(pos)
                    || delegate_->vectorLinkGlyphRect(rowRect, index).contains(pos)) {
                    return true;
                }
                const QString path = pathForProxyIndex(index);
                const QRect contentThumb = delegate_->thumbRect(rowRect, index);
                if (contentThumb.contains(pos)) {
                    if (index.data(SmartObjectRole).toBool()) {
                        emit smartObjectContentsRequested(QStringLiteral("edit"), path);
                        return true;
                    }
                    if (index.data(HasAdjustmentRole).toBool()
                        && !index.data(LayerRowShapeRole).toBool()) {
                        emit editContentRequested(path);
                        return true;
                    }
                }
                if (index.data(KindRole).toString() == QLatin1String("background")) {
                    // A control keeps its own action; any other content-band
                    // double-click converts the Background through the dialog.
                    const QRect vr = tree_->visualRect(index);
                    const bool control = delegate_->eyeColumnContains(vr, index, pos)
                        || delegate_->thumbRect(vr, index).contains(pos);
                    if (!control) {
                        openBackgroundConversion(path);
                    }
                } else if (delegate_->nameRect(tree_->visualRect(index), index).contains(pos)) {
                    tree_->edit(index);
                } else if (index.data(HasLayerStyleRole).toBool()
                           && delegate_->fxRect(tree_->visualRect(index), index).contains(pos)) {
                    // A double-click on the fx badge opens Blending Options.
                    openLayerStyle(path);
                } else if (!delegate_->eyeColumnContains(tree_->visualRect(index), index, pos)
                           && !delegate_->lockRect(tree_->visualRect(index)).contains(pos)
                           && !delegate_->fxRect(tree_->visualRect(index), index).contains(pos)
                           && !delegate_->listToggleRect(tree_->visualRect(index), index)
                                   .contains(pos)
                           && !delegate_->chevronRect(tree_->visualRect(index), index)
                                   .contains(pos)) {
                    openLayerStyle(path);
                }
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

QRect LayerRowDelegate::nameBandRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int gap = isSyntheticRow(index) ? kNameGap / 2 : kNameGap;
    int x = thumbsRight(itemRect, index) + gap;
    int right = itemRect.right() - 3;
    const int badge = fxBadgeSide();
    if (showsLockBadge(index)) {
        right -= lockBadgeSide() + 3;
    }
    right -= listToggleAdvance(index);
    if (showsFx(index)
        && !pictura::icon(QStringLiteral("layers.fx")).pixmap(badge, badge).isNull()) {
        right -= badge + 3;
    }
    right -= linkBadgeAdvance(index);
    right -= blendIfAdvance(index);
    const int nameLeft = x + (index.data(ClippingRole).toBool() ? 12 : 0);
    const int available = qMax(1, right - 4 - nameLeft);
    return QRect(nameLeft, itemRect.top(), available, itemRect.height());
}

QWidget* LayerRowDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                                        const QModelIndex& index) const
{
    Q_UNUSED(index);
    auto* editor = new QLineEdit(parent);
    editor->setFont(option.font);
    return editor;
}

void LayerRowDelegate::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option,
                                            const QModelIndex& index) const
{
    if (!editor) {
        return;
    }
    const QRect name = nameRect(option.rect, index, option.font);
    const int width = qMin(nameBandRect(option.rect, index).width(), name.width() + kNameGap);
    editor->setGeometry(name.left(), name.top(), width, name.height());
}

} // namespace pictura
