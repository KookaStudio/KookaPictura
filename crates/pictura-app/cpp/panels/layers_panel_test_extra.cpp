#include "layers_panel_test_access.h"
#include "layer_row_delegate.h"
#include "layers_panel_internal.h"
#include "layers_tree_view.h"

#include "api/engine_bridge.h"
#include "api/layers_bridge.h"
#include "commands.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QMimeData>
#include <QtCore/QModelIndex>
#include <QtGui/QAction>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtGui/QDrag>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include <memory>
#include <utility>

namespace pictura {

bool LayersPanelTestAccess::performRowActionForTest(const QString& id, const QString& path)
{
    if (!panel_.commandRegistry() || !panel_.view_) {
        return false;
    }
    if (id == QStringLiteral("relinkToFile")) {
        if (relink_source_id(*panel_.view_, path).isEmpty()) {
            return false;
        }
        panel_.makeRowAnchor(path);
        emit panel_.smartObjectContentsRequested(QStringLiteral("relink"), path);
        return true;
    }
    static const QHash<QString, const char*> kCommands = {
        {QStringLiteral("moveUp"), command_ids::PanelLayersMoveUp},
        {QStringLiteral("moveDown"), command_ids::PanelLayersMoveDown},
        {QStringLiteral("convertToSmartObject"), command_ids::LayerSmartObjectConvertTo},
        {QStringLiteral("convertToLinked"), command_ids::LayerSmartObjectConvertToLinked},
        {QStringLiteral("inspectLinkedSource"), command_ids::LayerSmartObjectInspectLink},
        {QStringLiteral("editContents"), command_ids::LayerSmartObjectEditContents},
        {QStringLiteral("deleteLayerMask"), command_ids::LayerMaskDelete},
        {QStringLiteral("clearLayerStyle"), command_ids::LayerStyleClearLayerStyle},
    };
    const auto it = kCommands.find(id);
    if (it == kCommands.end()) {
        return false;
    }
    panel_.makeRowAnchor(path);
    return panel_.commandRegistry()->dispatch(QString::fromLatin1(it.value()));
}

const LayerRowNode* LayersPanelTestAccess::menuRowForTest(const QString& path)
{
    const LayerRowNode* row = panel_.model_ ? panel_.model_->rowForPath(path) : nullptr;
    if (!row && panel_.model_) {
        panel_.refresh();
        row = panel_.model_->rowForPath(path);
    }
    return row;
}

LayerRowNode syntheticRow(const QString& kind, bool shape, bool smart)
{
    LayerRowNode row;
    row.kind = kind;
    row.shape = shape;
    row.smartObject = smart;
    return row;
}

QStringList LayersPanelTestAccess::smartFiltersGroupMenuTextsForTest(const QString& path)
{
    QMenu menu;
    panel_.populateSmartFiltersGroupMenu(menu, path);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

QStringList LayersPanelTestAccess::smartFilterRowMenuTextsForTest(const QString& path)
{
    QMenu menu;
    panel_.populateSmartFilterMenu(menu, path);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

bool LayersPanelTestAccess::smartFilterMenuEnabledForTest(const QString& path, const QString& text)
{
    QMenu menu;
    if (path.endsWith(QStringLiteral("/@sf"))) {
        panel_.populateSmartFiltersGroupMenu(menu, path);
    } else {
        panel_.populateSmartFilterMenu(menu, path);
    }
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->isEnabled();
        }
    }
    return false;
}

bool LayersPanelTestAccess::triggerSmartFilterMenuActionForTest(const QString& path, const QString& text)
{
    QMenu menu;
    if (path.endsWith(QStringLiteral("/@sf"))) {
        panel_.populateSmartFiltersGroupMenu(menu, path);
    } else {
        panel_.populateSmartFilterMenu(menu, path);
    }
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            action->trigger();
            return true;
        }
    }
    return false;
}

bool LayersPanelTestAccess::triggerRowMenuActionForPathForTest(const QString& path, const QString& text)
{
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return false;
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            action->trigger();
            return true;
        }
    }
    return false;
}

int LayersPanelTestAccess::rowMenuSeparatorCountForPathForTest(const QString& path)
{
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return 0;
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    int count = 0;
    for (QAction* action : menu.actions()) {
        if (action->isSeparator()) {
            ++count;
        }
    }
    return count;
}

bool LayersPanelTestAccess::rowMenuHasAdjacentSeparatorsForPathForTest(const QString& path)
{
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return false;
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    bool previous = false;
    for (QAction* action : menu.actions()) {
        const bool separator = action->isSeparator();
        if (separator && previous) {
            return true;
        }
        previous = separator;
    }
    return false;
}

QString LayersPanelTestAccess::rowMenuToolTipForPathForTest(const QString& path, const QString& text)
{
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return QString();
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->toolTip();
        }
    }
    return QString();
}

bool LayersPanelTestAccess::rowMenuShowsToolTipsForPathForTest(const QString& path)
{
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return false;
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    return menu.toolTipsVisible();
}

bool LayersPanelTestAccess::doubleClickThumbnailForTest(const QString& path)
{
    if (!panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QPoint pos = panel_.delegate_->thumbRect(vr, index).center();
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    return true;
}

bool LayersPanelTestAccess::doubleClickMaskForTest(const QString& path)
{
    if (!panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QRect mask = panel_.delegate_->maskThumbRect(vr, index);
    if (mask.isEmpty()) {
        return false;
    }
    const QPoint pos = mask.center();
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    return true;
}

QRect LayersPanelTestAccess::rowLinkBadgeRectForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    return panel_.delegate_->linkBadgeRect(panel_.tree_->visualRect(index), index);
}

void LayersPanelTestAccess::clickFxButtonForTest(bool alt)
{
    panel_.applyFxButton(alt);
}

QString LayersPanelTestAccess::rowKindForTest(const QString& path) const
{
    const QModelIndex index = panel_.model_ ? panel_.model_->indexForPath(path) : QModelIndex();
    return index.data(KindRole).toString();
}

QString LayersPanelTestAccess::rowNameForTest(const QString& path) const
{
    const QModelIndex index = panel_.model_ ? panel_.model_->indexForPath(path) : QModelIndex();
    return index.data(Qt::DisplayRole).toString();
}

bool LayersPanelTestAccess::rowVisibleForTest(const QString& path) const
{
    const QModelIndex index = panel_.model_ ? panel_.model_->indexForPath(path) : QModelIndex();
    return index.isValid() && index.data(VisibleRole).toBool();
}

bool LayersPanelTestAccess::rowExistsForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).isValid();
}

bool LayersPanelTestAccess::rowExpandedForTest(const QString& path) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    return index.isValid() && panel_.tree_ && panel_.tree_->isExpanded(index);
}

bool LayersPanelTestAccess::clickListToggleForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.tree_ || !panel_.delegate_) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QRect toggle = panel_.delegate_->listToggleRect(vr, index);
    if (toggle.isEmpty()) {
        return false;
    }
    const QPoint at = toggle.center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    return true;
}

QStringList LayersPanelTestAccess::dragPathsForSyntheticForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.tree_ || !panel_.delegate_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QPoint at = panel_.delegate_->nameRect(vr, index).center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    const QStringList paths = panel_.tree_->dragPathsForTest();
    QMouseEvent release(QEvent::MouseButtonRelease, at, panel_.tree_->viewport()->mapToGlobal(at),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &release);
    return paths;
}

bool LayersPanelTestAccess::dropEffectForTest(const QString& dragged, const QString& hover, bool alt)
{
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid() || !panel_.tree_) {
        return false;
    }
    const QPoint pos = panel_.tree_->visualRect(index).center();
    const Qt::KeyboardModifiers modifiers = alt ? Qt::AltModifier : Qt::NoModifier;
    std::unique_ptr<QMimeData> mime(makeEffectDragMime(panel_.view_, dragged));
    const Qt::DropActions actions = Qt::MoveAction | Qt::CopyAction;
    QDragEnterEvent enter(pos, actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    QDropEvent drop(pos, actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &drop);
    return move.isAccepted() && drop.isAccepted();
}

bool LayersPanelTestAccess::dropMimeForTest(const QMimeData* mime, const QString& hover,
                                  Qt::KeyboardModifiers modifiers)
{
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid() || !panel_.tree_) {
        return false;
    }
    panel_.tree_->scrollTo(index);
    const QPoint pos = panel_.tree_->visualRect(index).center();
    const Qt::DropActions actions = Qt::CopyAction;
    QDragEnterEvent enter(pos, actions, mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, actions, mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    QDropEvent drop(pos, actions, mime, Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &drop);
    return move.isAccepted() && drop.isAccepted();
}

QString LayersPanelTestAccess::effectDropOutlineForTest(const QString& dragged, const QString& hover,
                                              bool alt)
{
    const QModelIndex index = panel_.proxyIndexForPath(hover);
    if (!index.isValid() || !panel_.tree_) {
        return {};
    }
    panel_.tree_->scrollTo(index);
    const QPoint pos = panel_.tree_->visualRect(index).center();
    const Qt::KeyboardModifiers modifiers = alt ? Qt::AltModifier : Qt::NoModifier;
    std::unique_ptr<QMimeData> mime(makeEffectDragMime(panel_.view_, dragged));
    const Qt::DropActions actions = Qt::MoveAction | Qt::CopyAction;
    QDragEnterEvent enter(pos, actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
    QDragMoveEvent move(pos, actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    const QRect outline = panel_.tree_->dropRectForTest();
    QDragLeaveEvent leave;
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &leave);
    for (const QString& path : {hover, owningLayerPath(hover)}) {
        if (!outline.isEmpty() && panel_.tree_->visualRect(panel_.proxyIndexForPath(path)) == outline) {
            return path;
        }
    }
    return {};
}

QString LayersPanelTestAccess::mouseDragEffectForTest(const QString& path, const QString& hover, bool alt,
                                            bool* dropped)
{
    *dropped = false;
    const QModelIndex index = panel_.proxyIndexForPath(path);
    const QModelIndex target = panel_.proxyIndexForPath(hover);
    if (!index.isValid() || !target.isValid() || !panel_.tree_ || !panel_.delegate_) {
        return {};
    }
    // The offscreen panel is short: bring the pressed row into view first.
    panel_.tree_->scrollTo(index);
    QString banner;
    panel_.tree_->setDragRunnerForTest([&](QDrag* drag) {
        banner = drag->property("bannerText").toString();
        const QPoint pos = panel_.tree_->visualRect(target).center();
        const Qt::KeyboardModifiers modifiers = alt ? Qt::AltModifier : Qt::NoModifier;
        const Qt::DropActions actions = Qt::MoveAction | Qt::CopyAction;
        QDragEnterEvent enter(pos, actions, drag->mimeData(), Qt::LeftButton, modifiers);
        QCoreApplication::sendEvent(panel_.tree_->viewport(), &enter);
        QDragMoveEvent move(pos, actions, drag->mimeData(), Qt::LeftButton, modifiers);
        QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
        QDropEvent drop(pos, actions, drag->mimeData(), Qt::LeftButton, modifiers);
        QCoreApplication::sendEvent(panel_.tree_->viewport(), &drop);
        *dropped = move.isAccepted() && drop.isAccepted();
        return drop.dropAction();
    });
    const QPoint at = panel_.delegate_->nameRect(panel_.tree_->visualRect(index), index).center();
    const QPoint to = at + QPoint(0, -(QApplication::startDragDistance() + 4));
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    QMouseEvent move(QEvent::MouseMove, to, panel_.tree_->viewport()->mapToGlobal(to), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    QMouseEvent release(QEvent::MouseButtonRelease, to, panel_.tree_->viewport()->mapToGlobal(to),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &release);
    panel_.tree_->setDragRunnerForTest(nullptr);
    return banner;
}

QStringList LayersPanelTestAccess::effectDragBannerTextsForTest(const QString& path, QSize* largestImage)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.tree_ || !panel_.delegate_) {
        return {};
    }
    panel_.tree_->scrollTo(index);
    QStringList texts;
    panel_.tree_->setDragRunnerForTest([&](QDrag* drag) {
        QWidget* banner = nullptr;
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (widget->objectName() == QLatin1String("effectDragBanner") && widget->isVisible()) {
                banner = widget;
            }
        }
        if (!banner) {
            return Qt::IgnoreAction;
        }
        for (const Qt::DropAction action : {Qt::MoveAction, Qt::CopyAction, Qt::MoveAction}) {
            emit drag->actionChanged(action);
            texts.push_back(banner->accessibleName());
        }
        for (const Qt::DropAction action : {Qt::MoveAction, Qt::CopyAction, Qt::IgnoreAction}) {
            *largestImage = largestImage->expandedTo(drag->dragCursor(action).size());
        }
        *largestImage = largestImage->expandedTo(drag->pixmap().size());
        return Qt::IgnoreAction;
    });
    const QPoint at = panel_.delegate_->nameRect(panel_.tree_->visualRect(index), index).center();
    const QPoint to = at + QPoint(0, -(QApplication::startDragDistance() + 4));
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    QMouseEvent move(QEvent::MouseMove, to, panel_.tree_->viewport()->mapToGlobal(to), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &move);
    QMouseEvent release(QEvent::MouseButtonRelease, to, panel_.tree_->viewport()->mapToGlobal(to),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &release);
    panel_.tree_->setDragRunnerForTest(nullptr);
    return texts;
}

QColor LayersPanelTestAccess::rowHoverColorForTest(const QString& path, bool hovered) const
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.delegate_ || !panel_.tree_) {
        return {};
    }
    const QRect vr = panel_.tree_->visualRect(index);
    QImage image(vr.size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QPainter painter(&image);
    QStyleOptionViewItem option;
    option.rect = QRect(QPoint(0, 0), vr.size());
    option.palette = panel_.tree_->palette();
    option.widget = panel_.tree_;
    option.state = QStyle::State_Enabled;
    if (hovered) {
        option.state |= QStyle::State_MouseOver;
    }
    panel_.delegate_->paint(&painter, option, index);
    painter.end();
    // Just right of the eye gutter, on the top pixel row (clear of any text).
    return image.pixelColor(LayerRowDelegate::kEyeColumn + 2, 1);
}

bool LayersPanelTestAccess::clickRowEyeForTest(const QString& path)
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

bool LayersPanelTestAccess::clickRowForTest(const QString& path)
{
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid() || !panel_.tree_ || !panel_.delegate_) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    if (vr.isEmpty()) {
        return false;
    }
    const QPointF at = panel_.delegate_->nameRect(vr, index).center();
    QMouseEvent press(QEvent::MouseButtonPress, at, panel_.tree_->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &press);
    QMouseEvent release(QEvent::MouseButtonRelease, at, panel_.tree_->viewport()->mapToGlobal(at),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &release);
    return true;
}

QStringList LayersPanelTestAccess::layerStyleMenuTextsForTest(const QString& path)
{
    QMenu menu;
    panel_.populateLayerStyleMenu(menu, path);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

bool LayersPanelTestAccess::layerStyleMenuEnabledForTest(const QString& path, const QString& text)
{
    QMenu menu;
    panel_.populateLayerStyleMenu(menu, path);
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->isEnabled();
        }
    }
    return false;
}

bool LayersPanelTestAccess::triggerLayerStyleMenuActionForTest(const QString& path, const QString& text)
{
    QMenu menu;
    panel_.populateLayerStyleMenu(menu, path);
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            action->trigger();
            return true;
        }
    }
    return false;
}

bool LayersPanelTestAccess::doubleClickFxBadgeForTest(const QString& path)
{
    if (!panel_.delegate_ || !panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    const QRect vr = panel_.tree_->visualRect(index);
    const QRect fx = panel_.delegate_->fxRect(vr, index);
    if (fx.isEmpty()) {
        return false;
    }
    const QPoint pos = fx.center();
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    return true;
}

bool LayersPanelTestAccess::doubleClickRowCenterForTest(const QString& path)
{
    if (!panel_.tree_) {
        return false;
    }
    const QModelIndex index = panel_.proxyIndexForPath(path);
    if (!index.isValid()) {
        return false;
    }
    const QPoint pos = panel_.tree_->visualRect(index).center();
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    return true;
}

bool LayersPanelTestAccess::doubleClickRightOfNameForTest(const QString& path)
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
    const QPoint pos(qMin(vr.right(), panel_.delegate_->nameRect(vr, index).right() + 8),
                     vr.center().y());
    QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, panel_.tree_->viewport()->mapToGlobal(pos),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(panel_.tree_->viewport(), &dbl);
    return true;
}

QStringList LayersPanelTestAccess::rowMenuCommandIdsForPathForTest(const QString& path)
{
    panel_.makeRowAnchor(path);
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return {};
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    QStringList ids;
    for (QAction* action : menu.actions()) {
        const QString id = action->data().toString();
        if (!id.isEmpty()) {
            ids.push_back(id);
        }
    }
    return ids;
}


QStringList LayersPanelTestAccess::rowMenuSubmenuTextsForPathForTest(const QString& path,
                                                           const QString& submenuText)
{
    panel_.makeRowAnchor(path);
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return {};
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    for (QAction* action : menu.actions()) {
        if (action->menu() && action->text() == submenuText) {
            QStringList texts;
            for (QAction* item : action->menu()->actions()) {
                if (!item->isSeparator()) {
                    texts.push_back(item->text());
                }
            }
            return texts;
        }
    }
    return {};
}

bool LayersPanelTestAccess::rowMenuSubmenuItemEnabledForPathForTest(const QString& path,
                                                          const QString& submenuText,
                                                          const QString& itemText)
{
    panel_.makeRowAnchor(path);
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return false;
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    for (QAction* action : menu.actions()) {
        if (!action->menu() || action->text() != submenuText) {
            continue;
        }
        for (QAction* item : action->menu()->actions()) {
            if (!item->isSeparator() && item->text() == itemText) {
                return item->isEnabled();
            }
        }
    }
    return false;
}


QStringList LayersPanelTestAccess::rowMenuTextsForPathForTest(const QString& path)
{
    panel_.makeRowAnchor(path);
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return {};
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

bool LayersPanelTestAccess::rowMenuEnabledForPathForTest(const QString& path, const QString& text)
{
    panel_.makeRowAnchor(path);
    const LayerRowNode* row = menuRowForTest(path);
    if (!row) {
        return false;
    }
    QMenu menu;
    panel_.populateRowMenu(menu, path, row->color, *row);
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->isEnabled();
        }
    }
    return false;
}


bool LayersPanelTestAccess::rowMissingFontForTest(const QString& path) const
{
    return panel_.model_ && panel_.model_->indexForPath(path).data(LayerRowMissingFontRole).toBool();
}

bool LayersPanelTestAccess::patternActionEnabledForTest() const
{
    return panel_.patternFill_ && panel_.patternFill_->isEnabled();
}

QStringList LayersPanelTestAccess::maskMenuTextsForPathForTest(const QString& path)
{
    panel_.makeRowAnchor(path);
    const QModelIndex index = panel_.model_ ? panel_.model_->indexForPath(path) : QModelIndex();
    QMenu menu;
    panel_.populateMaskMenu(menu, path, index);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

bool LayersPanelTestAccess::maskMenuEnabledForPathForTest(const QString& path, const QString& text)
{
    panel_.makeRowAnchor(path);
    const QModelIndex index = panel_.model_ ? panel_.model_->indexForPath(path) : QModelIndex();
    QMenu menu;
    panel_.populateMaskMenu(menu, path, index);
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action->isEnabled();
        }
    }
    return false;
}

bool LayersPanelTestAccess::performMaskActionForTest(const QString& id, const QString& path)
{
    if (!panel_.view_) {
        return false;
    }
    if (id == QLatin1String("enableLayerMask")) {
        return layer_mask_set_enabled_path(*panel_.view_, path, layer_mask_disabled_path(*panel_.view_, path));
    }
    if (id == QLatin1String("deleteLayerMask")) {
        return layer_mask_delete_path(*panel_.view_, path);
    }
    if (id == QLatin1String("applyLayerMask")) {
        return layer_mask_apply_path(*panel_.view_, path);
    }
    if (id == QLatin1String("maskAdd")) {
        return panel_.view_->mask_selection(path, QStringLiteral("add"));
    }
    if (id == QLatin1String("maskSubtract")) {
        return panel_.view_->mask_selection(path, QStringLiteral("subtract"));
    }
    if (id == QLatin1String("maskIntersect")) {
        return panel_.view_->mask_selection(path, QStringLiteral("intersect"));
    }
    if (id == QLatin1String("vectorToggleEnabled")) {
        return vector_mask_set_enabled_path(*panel_.view_, path, vector_mask_disabled_path(*panel_.view_, path));
    }
    if (id == QLatin1String("vectorDelete")) {
        return vector_mask_delete_path(*panel_.view_, path);
    }
    if (id == QLatin1String("vectorRasterize")) {
        return vector_mask_rasterize_path(*panel_.view_, path);
    }
    if (id == QLatin1String("refineMask")) {
        panel_.openRefineMask(path);
        return true;
    }
    if (id == QLatin1String("maskOptions")) {
        panel_.openMaskOptions();
        return true;
    }
    return false;
}

QString LayersPanelTestAccess::maskButtonToolTipForTest() const
{
    return panel_.maskButton_ ? panel_.maskButton_->toolTip() : QString();
}

bool LayersPanelTestAccess::maskButtonEnabledForTest() const
{
    return panel_.maskButton_ && panel_.maskButton_->isEnabled();
}

void LayersPanelTestAccess::clickMaskButtonForTest()
{
    if (panel_.maskButton_) {
        panel_.maskButton_->click();
    }
}

void LayersPanelTestAccess::altClickMaskButtonForTest()
{
    panel_.addMaskFromButton(true);
}

bool LayersPanelTestAccess::deleteButtonEnabledForTest() const
{
    return panel_.deleteButton_ && panel_.deleteButton_->isEnabled();
}

void LayersPanelTestAccess::clickDeleteButtonForTest()
{
    if (panel_.deleteButton_) {
        panel_.deleteButton_->click();
    }
}

QStringList LayersPanelTestAccess::vectorMenuTextsForTest(const QString& path)
{
    QMenu menu;
    panel_.populateVectorMaskMenu(menu, path);
    QStringList texts;
    for (QAction* action : menu.actions()) {
        if (!action->isSeparator()) {
            texts.push_back(action->text());
        }
    }
    return texts;
}

void LayersPanelTestAccess::setDialogDriverForTest(std::function<bool(QDialog&)> driver)
{
    panel_.dialogDriver_ = std::move(driver);
}

} // namespace pictura
