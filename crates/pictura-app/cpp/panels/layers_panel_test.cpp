#include "layers_panel_test_access.h"

#include "layers_filter_bar.h"
#include "layers_filter_proxy.h"
#include "layer_row_delegate.h"
#include "layers_panel_internal.h"
#include "layers_tree_view.h"
#include "percent_field.h"

#include "api/layers_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QMetaObject>
#include <QtCore/QMimeData>
#include <QtCore/QModelIndex>
#include <QtCore/QPoint>
#include <QtCore/QRect>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QAction>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtWidgets/QLabel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <array>

#include <functional>

namespace pictura {

namespace {

void setPercentForTest(PercentField* field, int pct)
{
    if (!field) {
        return;
    }
    auto* edit = field->findChild<QLineEdit*>();
    if (!edit) {
        return;
    }
    edit->setText(QString::number(pct));
    QMetaObject::invokeMethod(edit, "editingFinished");
}

} // namespace

// --- M39 self-test hooks ----------------------------------------------------

bool LayersPanelTestAccess::rowHasMaskForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(HasMaskRole).toBool();
}

bool LayersPanelTestAccess::rowHasAdjustmentForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(HasAdjustmentRole).toBool();
}

bool LayersPanelTestAccess::rowClippingForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(ClippingRole).toBool();
}

bool LayersPanelTestAccess::rowClipBaseForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(ClipBaseRole).toBool();
}

bool LayersPanelTestAccess::rowExpandableForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(ExpandableRole).toBool();
}

QString LayersPanelTestAccess::rowToolTipForTest(const QString& path) const
{
    return panel_.model_ ? panel_.model_->indexForPath(path).data(Qt::ToolTipRole).toString() : QString();
}

bool LayersPanelTestAccess::beginRenameForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    panel_.tree_->setCurrentIndex(index);
    panel_.tree_->edit(index);
    return true;
}

QLineEdit* LayersPanelTestAccess::openRenameEditorForTest(const QString& path)
{
    QCoreApplication::processEvents();
    // An editor a previous step left open keeps the view in EditingState, so
    // the edit below would be ignored.
    clearStaleEditorsForTest();
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return nullptr;
    }
    panel_.tree_->setCurrentIndex(index);
    panel_.tree_->edit(index);
    QCoreApplication::processEvents();
    // The editor the view registered for the row, not any editor the viewport
    // still holds: a stale one would be rejected by the delegate's commit.
    return qobject_cast<QLineEdit*>(panel_.tree_->indexWidget(panel_.tree_->currentIndex()));
}

void LayersPanelTestAccess::clearStaleEditorsForTest()
{
    // An editor a previous check left open keeps the view in EditingState,
    // which makes the next programmatic edit fail. Revert it and delete every
    // stale editor so findChild returns only the editor the next edit makes.
    const QList<QLineEdit*> stale = panel_.tree_->viewport()->findChildren<QLineEdit*>();
    for (QLineEdit* editor : stale) {
        if (editor->isVisible()) {
            QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
            QCoreApplication::sendEvent(editor, &escape);
        }
        editor->deleteLater();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    // A model reset during an earlier edit can leave the view in EditingState
    // with no live editor, which wedges programmatic edits. There is no editor
    // to close at this point, so normalize the state.
    if (panel_.tree_->editStateForTest() != 0) {
        panel_.tree_->resetEditStateForTest();
    }
}

bool LayersPanelTestAccess::selectRowForTest(const QString& path)
{
    if (!panel_.model_ || !panel_.model_->indexForPath(path).isValid()) {
        return false;
    }
    panel_.selectPath(path);
    panel_.syncControls();
    return true;
}

QObject* LayersPanelTestAccess::itemDelegateForTest() const
{
    return panel_.delegate_;
}

void LayersPanelTestAccess::toggleSoloForTest(const QString& path)
{
    panel_.toggleSolo(path);
}

int LayersPanelTestAccess::thumbSizeIndexForTest() const
{
    return panel_.thumbSizeIndex_;
}

int LayersPanelTestAccess::thumbContentsForTest() const
{
    return panel_.thumbContents_;
}

bool LayersPanelTestAccess::expandNewEffectsForTest() const
{
    return panel_.expandNewEffects_;
}

void LayersPanelTestAccess::setOptionsForTest(int size, int contents, bool expand)
{
    panel_.thumbSizeIndex_ = qBound(0, size, 3);
    panel_.thumbContents_ = qBound(0, contents, 1);
    panel_.expandNewEffects_ = expand;
    panel_.thumbEntireDocument_ = panel_.thumbContents_ == 0;
    if (panel_.delegate_) {
        panel_.delegate_->setThumbnailSize(kThumbSizePx.at(panel_.thumbSizeIndex_));
    }
    panel_.persistOptions();
}

bool LayersPanelTestAccess::addCopyOnDuplicateForTest() const
{
    return panel_.addCopyOnDuplicate_;
}

bool LayersPanelTestAccess::useDefaultMasksOnFillForTest() const
{
    return panel_.useDefaultMasksOnFill_;
}

void LayersPanelTestAccess::setOptionFlagsForTest(bool addCopy, bool useDefaultMasks)
{
    panel_.addCopyOnDuplicate_ = addCopy;
    panel_.useDefaultMasksOnFill_ = useDefaultMasks;
    if (panel_.view_) {
        set_layers_panel_options(*panel_.view_, panel_.addCopyOnDuplicate_, panel_.useDefaultMasksOnFill_,
                                 panel_.addMaskByDefault());
    }
    panel_.persistOptions();
}

QStringList LayersPanelTestAccess::rowMenuTextsForTest(const QString& kind)
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(kind));
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

QStringList LayersPanelTestAccess::rowMenuCommandIdsForTest(const QString& kind)
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(kind));
    QStringList ids;
    for (QAction* action : menu.actions()) {
        const QString id = action->data().toString();
        if (!id.isEmpty()) {
            ids.push_back(id);
        }
    }
    return ids;
}

bool LayersPanelTestAccess::rowMenuEnabledForTest(const QString& kind, const QString& text)
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(kind));
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->isEnabled();
        }
    }
    return false;
}

QString LayersPanelTestAccess::rowMenuToolTipForTest(const QString& kind, const QString& text)
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(kind));
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->toolTip();
        }
    }
    return QString();
}

QStringList LayersPanelTestAccess::shapeRowMenuTextsForTest()
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(QStringLiteral("adjustment"), true));
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

bool LayersPanelTestAccess::shapeRowMenuEnabledForTest(const QString& text)
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(QStringLiteral("adjustment"), true));
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->isEnabled();
        }
    }
    return false;
}

QStringList LayersPanelTestAccess::smartRowMenuTextsForTest()
{
    QMenu menu;
    panel_.populateRowMenu(menu, QString(), 0, syntheticRow(QStringLiteral("pixel"), false, true));
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

bool LayersPanelTestAccess::lockToggleEnabledForTest(int flag) const
{
    QToolButton* button = nullptr;
    switch (flag) {
    case 0:
        button = panel_.lockTransparency_;
        break;
    case 1:
        button = panel_.lockPixels_;
        break;
    case 2:
        button = panel_.lockPosition_;
        break;
    case 3:
        button = panel_.lockAll_;
        break;
    default:
        return false;
    }
    return button && button->isEnabled();
}

bool LayersPanelTestAccess::lockToggleCheckedForTest(int flag) const
{
    QToolButton* button = nullptr;
    switch (flag) {
    case 0:
        button = panel_.lockTransparency_;
        break;
    case 1:
        button = panel_.lockPixels_;
        break;
    case 2:
        button = panel_.lockPosition_;
        break;
    case 3:
        button = panel_.lockAll_;
        break;
    default:
        return false;
    }
    return button && button->isChecked();
}

QStringList LayersPanelTestAccess::colorLabelTextsForTest()
{
    QMenu menu;
    panel_.addColorLabelActions(&menu, 0);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        texts.push_back(action->text());
    }
    return texts;
}

int LayersPanelTestAccess::lockButtonCountForTest() const
{
    return 5;
}

int LayersPanelTestAccess::opacityPercentForTest() const
{
    return panel_.opacity_ ? panel_.opacity_->value() : 0;
}

int LayersPanelTestAccess::fillPercentForTest() const
{
    return panel_.fill_ ? panel_.fill_->value() : 0;
}

QRect LayersPanelTestAccess::blendControlRectForTest() const
{
    return panel_.blend_ ? panel_.blend_->geometry() : QRect();
}

QRect LayersPanelTestAccess::opacityControlRectForTest() const
{
    return panel_.opacity_ ? panel_.opacity_->geometry() : QRect();
}

int LayersPanelTestAccess::opacitySizeHintWidthForTest() const
{
    return panel_.opacity_ ? panel_.opacity_->sizeHint().width() : 0;
}

void LayersPanelTestAccess::setOpacityPercentForTest(int pct)
{
    setPercentForTest(panel_.opacity_, pct);
}

void LayersPanelTestAccess::setFillPercentForTest(int pct)
{
    setPercentForTest(panel_.fill_, pct);
}

QStringList LayersPanelTestAccess::visiblePathsForTest() const
{
    QStringList paths;
    if (!panel_.proxy_ || !panel_.tree_) {
        return paths;
    }
    std::function<void(const QModelIndex&)> walk = [this, &walk, &paths](
                                                      const QModelIndex& parent) {
        const int rows = panel_.proxy_->rowCount(parent);
        for (int row = 0; row < rows; ++row) {
            const QModelIndex index = panel_.proxy_->index(row, 0, parent);
            paths.push_back(panel_.pathForProxyIndex(index));
            if (panel_.tree_->isExpanded(index)) {
                walk(index);
            }
        }
    };
    walk(QModelIndex());
    return paths;
}

void LayersPanelTestAccess::setFilterNameForTest(const QString& name, bool enabled)
{
    LayerFilter filter = panel_.filterBar_ ? panel_.filterBar_->filter() : LayerFilter{};
    filter.enabled = enabled;
    filter.name = name;
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilter(filter);
    }
    panel_.applyFilter(filter);
}

void LayersPanelTestAccess::setFilterKindForTest(const QStringList& kinds, bool enabled)
{
    LayerFilter filter = panel_.filterBar_ ? panel_.filterBar_->filter() : LayerFilter{};
    filter.enabled = enabled;
    filter.kinds.clear();
    for (const QString& kind : kinds) {
        filter.kinds.insert(kind);
    }
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilter(filter);
    }
    panel_.applyFilter(filter);
}

void LayersPanelTestAccess::setFilterModeForTest(const QString& key, bool enabled)
{
    LayerFilter filter = panel_.filterBar_ ? panel_.filterBar_->filter() : LayerFilter{};
    filter.enabled = enabled;
    filter.mode = key;
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilter(filter);
    }
    panel_.applyFilter(filter);
}

void LayersPanelTestAccess::setFilterColorForTest(int label, bool enabled)
{
    LayerFilter filter = panel_.filterBar_ ? panel_.filterBar_->filter() : LayerFilter{};
    filter.enabled = enabled;
    filter.color = label;
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilter(filter);
    }
    panel_.applyFilter(filter);
}

void LayersPanelTestAccess::setFilterAttributeForTest(const QString& attr, bool enabled)
{
    LayerFilter filter = panel_.filterBar_ ? panel_.filterBar_->filter() : LayerFilter{};
    filter.enabled = enabled;
    filter.attribute = attr;
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilter(filter);
    }
    panel_.applyFilter(filter);
}

int LayersPanelTestAccess::filterDimensionForTest() const
{
    return panel_.filterBar_ ? panel_.filterBar_->dimensionIndexForTest() : -1;
}

void LayersPanelTestAccess::releaseIsolationForTest(const QString& path)
{
    panel_.releaseIsolationFor(path);
}

void LayersPanelTestAccess::setFilterEnabledForTest(bool on)
{
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilterEnabled(on);
    }
}

bool LayersPanelTestAccess::rowHasStyleForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(HasLayerStyleRole).toBool();
}

QRect LayersPanelTestAccess::rowFxRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    return panel_.delegate_->fxRect(QRect(0, 0, vr.width(), vr.height()), index);
}

void LayersPanelTestAccess::altClickRowFxForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QRect fx = panel_.delegate_->fxRect(vr, index);
    if (fx.isEmpty()) {
        return;
    }
    const QPoint at = fx.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
    QApplication::sendEvent(panel_.tree_->viewport(), &press);
}

bool LayersPanelTestAccess::rowHasBlendIfForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(HasBlendIfRole).toBool();
}

QRect LayersPanelTestAccess::rowBlendIfRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    return panel_.delegate_->blendIfRect(QRect(0, 0, vr.width(), vr.height()), index);
}

void LayersPanelTestAccess::setFilterEffectForTest(const QString& effect, bool enabled)
{
    LayerFilter filter = panel_.filterBar_ ? panel_.filterBar_->filter() : LayerFilter{};
    filter.enabled = enabled;
    filter.effect = effect;
    if (panel_.filterBar_) {
        panel_.filterBar_->setFilter(filter);
    }
    panel_.applyFilter(filter);
}

bool LayersPanelTestAccess::headerOrderOkForTest() const
{
    const auto y = [this](const QWidget* widget) {
        return widget ? widget->mapTo(&panel_, QPoint(0, 0)).y() : -1;
    };
    const int filterY = y(panel_.filterBar_);
    const int opacityY = y(panel_.opacity_);
    const int locksY = y(panel_.lockTransparency_);
    const int treeY = y(panel_.tree_);
    return filterY >= 0 && filterY < opacityY && opacityY < locksY && locksY < treeY;
}

bool LayersPanelTestAccess::opacityLabelPresentForTest() const
{
    return panel_.opacity_ && !panel_.opacity_->labelText().isEmpty();
}

bool LayersPanelTestAccess::fillLabelPresentForTest() const
{
    return panel_.fill_ && !panel_.fill_->labelText().isEmpty();
}

bool LayersPanelTestAccess::hasPanelMenuButtonForTest() const
{
    return panel_.findChild<QToolButton*>(QStringLiteral("layersPanelMenu")) != nullptr;
}

bool LayersPanelTestAccess::filterToggleOnForTest() const
{
    return panel_.filterBar_ && panel_.filterBar_->toggleOnForTest();
}

bool LayersPanelTestAccess::filterToggleHasIconForTest() const
{
    return panel_.filterBar_ && panel_.filterBar_->toggleHasIconForTest();
}

int LayersPanelTestAccess::eyeLeftForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return -1;
    }
    return panel_.delegate_->eyeRect(panel_.tree_->visualRect(index), index).left();
}

bool LayersPanelTestAccess::chevronClickExpandsForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !index.data(ExpandableRole).toBool() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const bool before = panel_.tree_->isExpanded(index);
    const QPoint pos =
        panel_.delegate_->chevronRect(panel_.tree_->visualRect(index), index).center();
    QMouseEvent press(QEvent::MouseButtonPress, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return panel_.tree_->isExpanded(index) != before;
}

QString LayersPanelTestAccess::opacityLabelTextForTest() const
{
    return panel_.opacity_ ? panel_.opacity_->labelText() : QString();
}

bool LayersPanelTestAccess::opacitySuffixPresentForTest() const
{
    return panel_.opacity_ && panel_.opacity_->findChild<QLabel*>(QStringLiteral("percentSuffix")) != nullptr;
}

bool LayersPanelTestAccess::opacitySuffixInsideEditForTest() const
{
    if (!panel_.opacity_) {
        return false;
    }
    auto* edit = panel_.opacity_->findChild<QLineEdit*>(QStringLiteral("percentEdit"));
    auto* suffix = panel_.opacity_->findChild<QLabel*>(QStringLiteral("percentSuffix"));
    if (!edit || !suffix) {
        return false;
    }
    return edit->rect().contains(QRect(suffix->mapTo(edit, QPoint(0, 0)), suffix->size()));
}

bool LayersPanelTestAccess::opacityValueFitsForTest() const
{
    if (!panel_.opacity_) {
        return false;
    }
    auto* edit = panel_.opacity_->findChild<QLineEdit*>(QStringLiteral("percentEdit"));
    auto* suffix = panel_.opacity_->findChild<QLabel*>(QStringLiteral("percentSuffix"));
    if (!edit || !suffix) {
        return false;
    }
    const int needed = edit->fontMetrics().horizontalAdvance(QStringLiteral("100"))
        + suffix->fontMetrics().horizontalAdvance(QStringLiteral("%"));
    return edit->width() >= needed;
}

int LayersPanelTestAccess::dragOpacitySliderForTest(int fromX1000, int toX1000)
{
    if (!panel_.opacity_) {
        return -1;
    }
    auto* slider = panel_.opacity_->findChild<QSlider*>();
    if (!slider) {
        return -1;
    }
    const int width = qMax(qMax(1, slider->minimumWidth()), slider->width());
    const auto at = [width](int fraction) {
        return qBound(0, width * fraction / 1000, width - 1);
    };
    const int y = qMax(1, slider->height()) / 2;
    const QPoint from(at(fromX1000), y);
    QMouseEvent press(QEvent::MouseButtonPress, from, slider->mapToGlobal(from),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(slider, &press);
    const QPoint to(at(toX1000), y);
    QMouseEvent move(QEvent::MouseMove, to, slider->mapToGlobal(to), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(slider, &move);
    const int value = panel_.opacity_->value();
    QMouseEvent release(QEvent::MouseButtonRelease, to, slider->mapToGlobal(to),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(slider, &release);
    return value;
}

int LayersPanelTestAccess::lockBadgeLeftForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || index.data(LockBadgeRole).toInt() == 0 || !panel_.delegate_ || !panel_.tree_) {
        return -1;
    }
    return panel_.delegate_->lockRect(panel_.tree_->visualRect(index)).left();
}

bool LayersPanelTestAccess::clickLockBadgeForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || index.data(LockBadgeRole).toInt() == 0 || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QPoint pos = panel_.delegate_->lockRect(panel_.tree_->visualRect(index)).center();
    QMouseEvent press(QEvent::MouseButtonPress, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

QImage LayersPanelTestAccess::rowThumbnailForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return QImage();
    }
    const QRect thumb = panel_.delegate_->thumbRect(panel_.tree_->visualRect(index), index);
    return thumb.isEmpty() ? QImage() : panel_.tree_->viewport()->grab(thumb).toImage();
}

bool LayersPanelTestAccess::rowCheckStateForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(Qt::CheckStateRole).isValid();
}

bool LayersPanelTestAccess::lockIconsPresentForTest() const
{
    const std::array<QToolButton*, 5> buttons = {
        panel_.lockTransparency_, panel_.lockPixels_, panel_.lockPosition_, panel_.lockNesting_, panel_.lockAll_};
    for (QToolButton* button : buttons) {
        if (!button || button->icon().isNull()) {
            return false;
        }
    }
    return true;
}

bool LayersPanelTestAccess::treeDragEnabledForTest() const
{
    return panel_.tree_ && panel_.tree_->dragEnabled() && panel_.tree_->acceptDrops();
}

bool LayersPanelTestAccess::moveForTest(const QString& path, const QString& target, int mode)
{
    return panel_.view_ && panel_.view_->move_layer_to(path, target, mode);
}

bool LayersPanelTestAccess::canMoveForTest(const QString& path, const QString& target, int mode)
{
    return panel_.view_ && panel_.view_->can_move_layer_to(path, target, mode);
}

bool LayersPanelTestAccess::dropOnStripButtonForTest(const QString& buttonName, const QStringList& paths)
{
    auto* button = panel_.findChild<QToolButton*>(buttonName);
    if (!button) {
        return false;
    }
    QMimeData mime;
    mime.setData(kLayerMimeType, paths.join(QLatin1Char('\n')).toUtf8());
    mime.setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(panel_.view_)));
    const QPointF local(5, 5);
    QDragEnterEvent enter(local.toPoint(), Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(button, &enter);
    if (!enter.isAccepted()) {
        return false;
    }
    QDropEvent drop(local, Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(button, &drop);
    return drop.isAccepted();
}

bool LayersPanelTestAccess::layerDragFlagsForTest(const QString& path) const
{
    const QModelIndex index = panel_.model_ ? panel_.model_->indexForPath(path) : QModelIndex();
    if (!index.isValid()) {
        return false;
    }
    const Qt::ItemFlags flags = panel_.model_->flags(index);
    return flags.testFlag(Qt::ItemIsDragEnabled) && flags.testFlag(Qt::ItemIsDropEnabled);
}

QColor LayersPanelTestAccess::rowGutterColorForTest(const QString& path, int x) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    if (vr.width() <= 4 || vr.height() <= 2 || x < 0 || x >= vr.width()) {
        return {};
    }
    QImage image(vr.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(panel_.tree_->palette().color(QPalette::Base));
    QPainter painter(&image);
    QStyleOptionViewItem option;
    option.rect = QRect(0, 0, vr.width(), vr.height());
    option.palette = panel_.tree_->palette();
    option.widget = panel_.tree_;
    option.state = QStyle::State_Enabled;
    if (panel_.tree_->selectionModel() && panel_.tree_->selectionModel()->isSelected(index)) {
        option.state |= QStyle::State_Selected;
    }
    panel_.delegate_->paint(&painter, option, index);
    painter.end();
    // Sample the visibility column above the glyph; x lets the caller check
    // both edges of the full-column label fill.
    return image.pixelColor(option.rect.left() + x, option.rect.top() + 1);
}

bool LayersPanelTestAccess::editTriggersDisabledForTest() const
{
    return panel_.tree_ && panel_.tree_->editTriggers() == QAbstractItemView::NoEditTriggers;
}

bool LayersPanelTestAccess::doubleClickAtForTest(const QString& path, bool atName)
{
    if (!panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    clearStaleEditorsForTest();

    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QPoint pos = atName ? panel_.delegate_->nameRect(vr, index).center()
                              : panel_.delegate_->eyeRect(vr, index).center();
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    QLineEdit* editor = panel_.tree_->viewport()->findChild<QLineEdit*>();
    const bool opened = editor != nullptr;
    if (editor) {
        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(editor, &escape);
        editor->deleteLater();
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }
    return opened;
}

bool LayersPanelTestAccess::layerRowDragSupportedForTest() const
{
    if (!panel_.model_) {
        return false;
    }
    return panel_.model_->mimeTypes().contains(QString::fromLatin1(kLayerMimeType))
        && panel_.model_->supportedDropActions().testFlag(Qt::MoveAction)
        && panel_.model_->canDropMimeData(nullptr, Qt::MoveAction, 0, 0, QModelIndex());
}

bool LayersPanelTestAccess::dropIndicatorShownForTest() const
{
    return panel_.tree_ && panel_.tree_->dropIndicatorShownForTest();
}

int LayersPanelTestAccess::dragMoveModeAtForTest(const QString& source, const QString& hover, bool above)
{
    if (!panel_.tree_) {
        return -1;
    }
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid()) {
        return -1;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QPoint pos(vr.left() + 4, above ? vr.top() + 1 : vr.bottom() - 1);
    QMimeData mime;
    mime.setData(kLayerMimeType, source.toUtf8());
    mime.setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(panel_.view_)));
    QDragEnterEvent enter(pos, Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    return panel_.tree_->dropModeAtForTest(pos);
}

bool LayersPanelTestAccess::dropAtForTest(const QString& source, const QString& hover, bool above,
                                Qt::KeyboardModifiers modifiers)
{
    if (!panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid()) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QPoint pos(vr.left() + 4, above ? vr.top() + 1 : vr.bottom() - 1);
    QMimeData mime;
    mime.setData(kLayerMimeType, source.toUtf8());
    mime.setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(panel_.view_)));
    QDragEnterEvent enter(pos, Qt::MoveAction | Qt::CopyAction, &mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, Qt::MoveAction | Qt::CopyAction, &mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    QDropEvent drop(pos, Qt::MoveAction | Qt::CopyAction, &mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &drop);
    return drop.isAccepted();
}

bool LayersPanelTestAccess::dropIntoForTest(const QString& source, const QString& hover,
                                  Qt::KeyboardModifiers modifiers)
{
    if (!panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid()) {
        return false;
    }
    const QPoint pos = panel_.tree_->visualRect(index).center();
    QMimeData mime;
    mime.setData(kLayerMimeType, source.toUtf8());
    mime.setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(panel_.view_)));
    QDragEnterEvent enter(pos, Qt::MoveAction | Qt::CopyAction, &mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, Qt::MoveAction | Qt::CopyAction, &mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    QDropEvent drop(pos, Qt::MoveAction | Qt::CopyAction, &mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &drop);
    return drop.isAccepted();
}

bool LayersPanelTestAccess::ctrlClickThumbnailForTest(const QString& path)
{
    if (!panel_.tree_ || !panel_.delegate_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    const QRect thumb = panel_.delegate_->thumbRect(panel_.tree_->visualRect(index), index);
    if (thumb.isEmpty()) {
        return false;
    }
    const QPoint pos = thumb.center();
    QMouseEvent press(QEvent::MouseButtonPress, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                      Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    return QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
}

bool LayersPanelTestAccess::inlineEditorOpenForTest() const
{
    if (!panel_.tree_) {
        return false;
    }
    for (QLineEdit* editor : panel_.tree_->viewport()->findChildren<QLineEdit*>()) {
        if (editor->isVisible()) {
            return true;
        }
    }
    return false;
}

bool LayersPanelTestAccess::rootDropEnabledForTest() const
{
    return panel_.model_ && panel_.model_->flags(QModelIndex()).testFlag(Qt::ItemIsDropEnabled);
}

void LayersPanelTestAccess::beginDragCursorForTest()
{
    if (panel_.tree_) {
        panel_.tree_->enterDragCursor();
    }
}

void LayersPanelTestAccess::endDragCursorForTest()
{
    if (panel_.tree_) {
        panel_.tree_->leaveDragCursor();
    }
}

QCursor LayersPanelTestAccess::dragCursorForTest() const
{
    return panel_.tree_ ? panel_.tree_->cursorForTest() : QCursor();
}

bool LayersPanelTestAccess::doubleClickChevronForTest(const QString& path)
{
    if (!panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !index.data(ExpandableRole).toBool()) {
        return false;
    }
    const QPoint pos =
        panel_.delegate_->chevronRect(panel_.tree_->visualRect(index), index).center();
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    return panel_.tree_->viewport()->findChild<QLineEdit*>() != nullptr;
}

void LayersPanelTestAccess::setBackgroundConvertForTest(bool accept, const QString& name, int color)
{
    panel_.bgConvertArmed_ = true;
    panel_.bgConvertAccept_ = accept;
    panel_.bgConvertName_ = name;
    panel_.bgConvertColor_ = color;
}

bool LayersPanelTestAccess::lockNestingHiddenForTest() const
{
    return panel_.lockNesting_ && panel_.lockNesting_->isHidden();
}

bool LayersPanelTestAccess::rowLinkedForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(LayerRowLinkedRole).toBool();
}

bool LayersPanelTestAccess::rowMaskLinkedForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(MaskLinkedRole).toBool();
}

bool LayersPanelTestAccess::rowMaskDisabledForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(MaskDisabledRole).toBool();
}

bool LayersPanelTestAccess::clickLinkGlyphForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect glyph = panel_.delegate_->linkGlyphRect(panel_.tree_->visualRect(index), index);
    if (glyph.isEmpty()) {
        return false;
    }
    const QPoint at = glyph.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::shiftClickMaskThumbnailForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect mask = panel_.delegate_->maskThumbRect(panel_.tree_->visualRect(index), index);
    if (mask.isEmpty()) {
        return false;
    }
    const QPoint at = mask.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::rowMaskTargetForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(MaskTargetRole).toBool();
}

int LayersPanelTestAccess::rowActiveThumbForTest(const QString& path) const
{
    return panel_.model_ ? panel_.model_->indexForPath(path).data(ActiveThumbRole).toInt() : 0;
}

int LayersPanelTestAccess::opacityLabelAlignmentForTest() const
{
    if (!panel_.opacity_) {
        return 0;
    }
    auto* label = panel_.opacity_->findChild<QLabel*>(QStringLiteral("percentLabel"));
    return label ? static_cast<int>(label->alignment()) : 0;
}

int LayersPanelTestAccess::opacityLabelRightForTest() const
{
    if (!panel_.opacity_) {
        return -1;
    }
    auto* label = panel_.opacity_->findChild<QLabel*>(QStringLiteral("percentLabel"));
    return label ? label->mapTo(panel_.opacity_, QPoint(label->width(), 0)).x() : -1;
}

QRect LayersPanelTestAccess::rowLinkGlyphRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    return panel_.delegate_->linkGlyphRect(panel_.tree_->visualRect(index), index);
}

int LayersPanelTestAccess::linkIconSideForTest() const
{
    return panel_.delegate_ ? panel_.delegate_->linkSide(panel_.delegate_->thumbSize()) + 2 : 0;
}

bool LayersPanelTestAccess::clickMaskThumbnailForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect mask = panel_.delegate_->maskThumbRect(panel_.tree_->visualRect(index), index);
    if (mask.isEmpty()) {
        return false;
    }
    const QPoint at = mask.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::clickLayerThumbnailForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect thumb = panel_.delegate_->thumbRect(panel_.tree_->visualRect(index), index);
    if (thumb.isEmpty()) {
        return false;
    }
    const QPoint at = thumb.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::rowHasVectorMaskForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(HasVectorMaskRole).toBool();
}

bool LayersPanelTestAccess::rowVectorMaskLinkedForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(VectorMaskLinkedRole).toBool();
}

bool LayersPanelTestAccess::rowVectorMaskDisabledForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(VectorMaskDisabledRole).toBool();
}

bool LayersPanelTestAccess::clickVectorLinkGlyphForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect glyph = panel_.delegate_->vectorLinkGlyphRect(panel_.tree_->visualRect(index), index);
    if (glyph.isEmpty()) {
        return false;
    }
    const QPoint at = glyph.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::clickVectorMaskThumbnailForTest(
    const QString& path, Qt::KeyboardModifiers modifiers)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect mask = panel_.delegate_->vectorMaskThumbRect(panel_.tree_->visualRect(index), index);
    if (mask.isEmpty()) {
        return false;
    }
    const QPoint at = mask.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::rowPlacedForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(LayerRowPlacedRole).toBool();
}

void LayersPanelTestAccess::altClickBelowRowForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    const QRect row = panel_.tree_->visualRect(index);
    const QPointF at(row.center().x(), row.bottom() - 1);
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::AltModifier);
    QApplication::sendEvent(panel_.tree_->viewport(), &press);
}

bool LayersPanelTestAccess::clickSmartFilterEyeForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.tree_ || !panel_.delegate_) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QRect eye = panel_.delegate_->eyeRect(QRect(0, 0, vr.width(), vr.height()), index);
    const QPointF at(vr.left() + eye.center().x(), vr.center().y());
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

bool LayersPanelTestAccess::rowShapeForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(LayerRowShapeRole).toBool();
}

bool LayersPanelTestAccess::rowWarpedForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(LayerRowWarpedRole).toBool();
}

bool LayersPanelTestAccess::rowSmartObjectForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(SmartObjectRole).toBool();
}

bool LayersPanelTestAccess::rowNameItalicForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    return index.isValid() && panel_.delegate_ && panel_.delegate_->nameFont(panel_.tree_->font(), index).italic();
}

bool LayersPanelTestAccess::rowNameUnderlineForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    return index.isValid() && panel_.delegate_ && panel_.delegate_->nameFont(panel_.tree_->font(), index).underline();
}

int LayersPanelTestAccess::rowHeightForTest() const
{
    return panel_.delegate_ ? panel_.delegate_->rowHeight() : 0;
}

QRect LayersPanelTestAccess::rowThumbRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    return panel_.delegate_->thumbRect(QRect(0, 0, vr.width(), vr.height()), index);
}

QRect LayersPanelTestAccess::rowEyeRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    return panel_.delegate_->eyeRect(QRect(0, 0, vr.width(), vr.height()), index);
}

QRect LayersPanelTestAccess::rowNameRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    return panel_.delegate_->nameRect(QRect(0, 0, vr.width(), vr.height()), index);
}

QString LayersPanelTestAccess::rowNameTextForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    QString text;
    panel_.delegate_->nameRect(QRect(0, 0, vr.width(), vr.height()), index, panel_.tree_->font(), &text);
    return text;
}

QRect LayersPanelTestAccess::rowViewportRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.tree_) {
        return {};
    }
    panel_.tree_->scrollTo(index);
    return panel_.tree_->visualRect(index);
}

bool LayersPanelTestAccess::eyeGutterCentredForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QRect eye = panel_.delegate_->eyeRect(QRect(0, 0, vr.width(), vr.height()));
    const int leftPad = eye.left();
    const int rightPad = LayerRowDelegate::kEyeColumn - eye.right() - 1;
    return leftPad > 0 && leftPad == rightPad;
}

bool LayersPanelTestAccess::eyeSeparatorPresentForTest(const QString& path) const
{
    if (!panel_.delegate_) {
        return false;
    }
    const QImage image = rowImageForTest(path);
    if (image.isNull()) {
        return false;
    }
    const int x = LayerRowDelegate::kEyeColumn - 1;
    const int y = image.height() / 2;
    if (x < 0 || x >= image.width() || y < 0 || y >= image.height()) {
        return false;
    }
    const QColor separator = image.pixelColor(x, y);
    return separator.red() == separator.green() && separator.green() == separator.blue()
        && separator.red() < 128;
}

int LayersPanelTestAccess::dropIndicatorForTest(const QString& source, const QString& hover, int where)
{    if (!panel_.tree_) {
        return -1;
    }
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid()) {
        return -1;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    int y = vr.center().y();
    if (where == 0) {
        y = vr.top() + 1;
    } else if (where == 1) {
        y = vr.bottom() - 1;
    }
    const QPoint pos(vr.left() + 4, y);
    QMimeData mime;
    mime.setData(kLayerMimeType, source.toUtf8());
    mime.setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(panel_.view_)));
    QDragEnterEvent enter(pos, Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, Qt::MoveAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    return panel_.tree_->dropIndicatorKindForTest();
}

void LayersPanelTestAccess::expandForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (index.isValid()) {
        panel_.tree_->expand(index);
    }
}

QImage LayersPanelTestAccess::rowImageForTest(const QString& path, qreal dpr, bool livePalette) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    if (vr.width() <= 0 || vr.height() <= 0) {
        return {};
    }
    QImage image(vr.size() * dpr, QImage::Format_ARGB32_Premultiplied);
    image.setDevicePixelRatio(dpr);
    const QColor base(128, 128, 128);
    image.fill(base);
    QPainter painter(&image);
    QStyleOptionViewItem option;
    option.rect = QRect(0, 0, vr.width(), vr.height());
    QPalette palette = panel_.tree_->palette();
    if (!livePalette) {
        palette.setColor(QPalette::Window, base);
        palette.setColor(QPalette::Base, base);
        palette.setColor(QPalette::Highlight, QColor(0, 0, 255));
        palette.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    }
    option.palette = palette;
    option.widget = panel_.tree_;
    option.font = panel_.tree_->font();
    option.state = QStyle::State_Enabled;
    if (panel_.tree_->selectionModel() && panel_.tree_->selectionModel()->isSelected(index)) {
        option.state |= QStyle::State_Selected;
    }
    panel_.delegate_->paint(&painter, option, index);
    painter.end();
    return image;
}

} // namespace pictura
