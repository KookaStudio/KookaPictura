#include "panel_column.h"

#include "panel_column_internal.h"

#include "panel_host.h"
#include "icons.h"
#include "panel_group.h"
#include "theme.h"

#include <QtCore/QEvent>
#include <QtCore/QTimer>
#include <QtCore/QJsonObject>
#include <QtCore/QMetaObject>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtGui/QAction>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QCursor>
#include <QtGui/QFontMetrics>
#include <QtGui/QGuiApplication>
#include <QtGui/QHideEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPalette>
#include <QtGui/QScreen>
#include <QtGui/QShowEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGraphicsOpacityEffect>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <functional>
#include <utility>

namespace pictura {

bool PanelColumn::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == resizeGrip_) {
        const QEvent::Type type = event->type();
        if (type == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                if (PanelHost* host = owningHost()) {
                    host->beginWidgetColumnResize(this,
                                                   mouse->globalPosition().toPoint().x());
                }
                return true;
            }
        } else if (type == QEvent::MouseMove) {
            if (PanelHost* host = owningHost()) {
                host->updateWidgetColumnResize(
                    static_cast<QMouseEvent*>(event)->globalPosition().toPoint().x());
            }
            return true;
        } else if (type == QEvent::MouseButtonRelease) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton && owningHost()) {
                owningHost()->updateWidgetColumnResize(mouse->globalPosition().toPoint().x());
                owningHost()->endWidgetColumnResize();
            }
            return true;
        }
    }
    // M47: drag the whole column from its top header onto any side of another
    // column (or a workspace edge). The toggle child is not filtered. The CS6
    // `|||||` grip under a tools title row drives the same drag but never opens
    // the header menu on a click.
    if (watched == header_ || watched == toolsGrip_) {
        const bool fromGrip = watched == toolsGrip_;
        const QEvent::Type type = event->type();
        // M49: a right-click on the column header opens the column menu (the
        // left button belongs to the column drag / click).
        if (!fromGrip && type == QEvent::ContextMenu) {
            auto* context = static_cast<QContextMenuEvent*>(event);
            showColumnHeaderMenu(context->globalPos());
            return true;
        }
        if (type == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                columnPressPending_ = true;
                columnDragging_ = false;
                columnPressGlobal_ = mouse->globalPosition().toPoint();
            }
        } else if (type == QEvent::MouseMove) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const QPoint globalPos = mouse->globalPosition().toPoint();
            if (columnPressPending_ && !columnDragging_
                && (globalPos - columnPressGlobal_).manhattanLength()
                       >= QApplication::startDragDistance()) {
                columnPressPending_ = false;
                columnDragging_ = true;
                columnDragStartedFloating_ = isColumnFloating();
                columnGrabOffset_ = columnPressGlobal_ - mapToGlobal(QPoint(0, 0));
            }
            if (columnDragging_) {
                updateColumnDrag(globalPos);
                return true;
            }
        } else if (type == QEvent::MouseButtonRelease) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const bool wasPending = columnPressPending_;
            columnPressPending_ = false;
            if (columnDragging_) {
                columnDragging_ = false;
                return finishColumnDrag(mouse->globalPosition().toPoint());
            }
            // A press+release under the drag threshold is a click, not a drag:
            // open the column header menu. A release past the threshold was
            // already consumed as a drag above. The grip is a pure drag handle.
            if (!fromGrip && wasPending && mouse->button() == Qt::LeftButton) {
                showColumnHeaderMenu(mouse->globalPosition().toPoint());
                return true;
            }
        }
    }
    if (watched == iconStrip_ && event->type() == QEvent::Resize) {
        updateIconStripLabels();
    }
    // The splitter gets its real height only after the scroll host is shown
    // again (a rail->normal flip or the first window layout). Apply any stored
    // divider positions then, not against the stale pre-show geometry.
    if (watched == splitter_ && event->type() == QEvent::Resize) {
        applyPendingGroupHeights();
    }
    // M44 C3: the group drag-handle grip drags the whole group through the same
    // begin/update/commit path as a panel button.
    if (auto* grip = qobject_cast<QWidget*>(watched);
        grip && grip->objectName() == QStringLiteral("panelIconGroupGrip")) {
        const QEvent::Type type = event->type();
        if (type == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                stripGripGroup_ =
                    findGroupByName(grip->property("groupObjectName").toString());
                stripPressPending_ = true;
                stripDragging_ = false;
                stripDragButton_ = nullptr;
                stripPressGlobal_ = mouse->globalPosition().toPoint();
            }
        } else if (type == QEvent::MouseMove) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const QPoint globalPos = mouse->globalPosition().toPoint();
            if (stripPressPending_ && !stripDragging_ && stripGripGroup_
                && (globalPos - stripPressGlobal_).manhattanLength()
                       >= QApplication::startDragDistance()) {
                stripPressPending_ = false;
                stripDragging_ = true;
                beginGroupDrag(stripGripGroup_, globalPos);
            }
            if (stripDragging_ && stripGripGroup_) {
                updateDrag(globalPos);
                return true;
            }
        } else if (type == QEvent::MouseButtonRelease) {
            stripPressPending_ = false;
            if (stripDragging_ && stripGripGroup_) {
                stripDragging_ = false;
                stripGripGroup_ = nullptr;
                auto* mouse = static_cast<QMouseEvent*>(event);
                const QPoint globalPos = mouse->globalPosition().toPoint();
                QMetaObject::invokeMethod(
                    this, [this, globalPos]() { updateDrag(globalPos); commitDrop(); },
                    Qt::QueuedConnection);
                return true;
            }
            stripGripGroup_ = nullptr;
        }
    }
    // M49: the compact strip's label is part of its icon item, so a click on the
    // text drives the same flyout the icon button does.
    if (auto* label = qobject_cast<QLabel*>(watched);
        label && label->objectName() == QStringLiteral("panelIconLabel")) {
        auto* target = qobject_cast<QToolButton*>(
            label->property("iconButton").value<QObject*>());
        if (target) {
            if (event->type() == QEvent::MouseButtonPress) {
                auto* mouse = static_cast<QMouseEvent*>(event);
                if (mouse->button() == Qt::LeftButton) {
                    target->setDown(true);
                }
            } else if (event->type() == QEvent::MouseButtonRelease) {
                target->setDown(false);
                auto* mouse = static_cast<QMouseEvent*>(event);
                if (mouse->button() == Qt::LeftButton
                    && label->rect().contains(mouse->position().toPoint())) {
                    target->click();
                }
                return true;
            }
        }
    }
    auto* button = qobject_cast<QToolButton*>(watched);
    if (button && button->objectName().startsWith(QStringLiteral("panelIcon_"))) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            if (mouse->button() == Qt::LeftButton) {
                stripPressPending_ = true;
                stripDragging_ = false;
                stripDragButton_ = button;
                stripPressGlobal_ = mouse->globalPosition().toPoint();
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const QPoint globalPos = mouse->globalPosition().toPoint();
            if (stripPressPending_ && !stripDragging_
                && (globalPos - stripPressGlobal_).manhattanLength()
                       >= QApplication::startDragDistance()) {
                stripPressPending_ = false;
                stripDragging_ = true;
                const QString name =
                    button->objectName().mid(QStringLiteral("panelIcon_").size());
                beginPanelDrag(groupForPanel(name), name, globalPos);
            }
            if (stripDragging_) {
                updateDrag(globalPos);
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            stripPressPending_ = false;
            if (stripDragging_) {
                stripDragging_ = false;
                stripDragButton_ = nullptr;
                auto* mouse = static_cast<QMouseEvent*>(event);
                const QPoint globalPos = mouse->globalPosition().toPoint();
                // The commit rebuilds (and deletes) the strip; run it after this
                // event returns instead of inside the button's handler.
                QMetaObject::invokeMethod(
                    this, [this, globalPos]() { updateDrag(globalPos); commitDrop(); },
                    Qt::QueuedConnection);
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

// --- Phase C: drag, drop, the blue line, tear-off and re-dock ---------------

PanelColumn::DropTarget PanelColumn::resolveDrop(const QPoint& globalPos) const
{
    auto* host = owningHost();
    PanelColumn* over = host ? host->columnAtGlobal(globalPos) : nullptr;
    PanelColumn* overlayOwner = nullptr;
    PanelFloat* overlay = nullptr;
    if (host) {
        for (auto* column : host->allPanelColumns()) {
            if (auto hit = column->resolveFlyoutDrop(globalPos, dragSourceGroup_); hit.valid) {
                return hit;
            }
            if (overlay) {
                continue;
            }
            auto* candidate = column->groupFloatAtGlobal(globalPos);
            if (candidate && candidate != dragFloat_ && candidate->group() != dragSourceGroup_) {
                overlayOwner = column;
                overlay = candidate;
            }
        }
    }
    const auto* rail = over && over->railMode() ? over : (Column::iconic ? this : nullptr);
    auto* footer = host ? host->emptyFooterAt(globalPos) : nullptr;
    DropTarget iconic;
    PanelLayoutModel::Hits hits;
    hits.overlay = overlay != nullptr;
    hits.rail = rail && rail->resolveIconicDrop(globalPos, dragIsPanel_, iconic);
    hits.footer = footer != nullptr;
    hits.workspaceEdge = host ? host->newColumnSideAt(globalPos) : -1;
    auto* anchor = host ? host->columnEdgeAnchorAt(globalPos, this, &hits.columnEdge) : nullptr;
    hits.tools = over && over->isToolsColumn();

    using Surface = PanelLayoutModel::Surface;
    DropTarget hit;
    hit.valid = true;
    switch (hits.preferred()) {
    case Surface::Float: {
        auto* group = overlay->group();
        static_cast<PanelLayoutModel::DropTarget&>(hit) = PanelLayoutModel::hitGroup(
            -1, group->tabInsertionIndexAt(globalPos), group->order.size(), false, false, true, false);
        hit.group = group;
        hit.owner = overlayOwner;
        hit.floatTarget = overlay;
        return hit;
    }
    case Surface::Rail:
        iconic.owner = const_cast<PanelColumn*>(rail);
        return iconic;
    case Surface::Footer:
        hit.kind = DropKind::BelowGroup;
        hit.boundary = footer->groups().size();
        hit.owner = footer;
        return hit;
    case Surface::WorkspaceEdge: {
        const int side = hits.workspaceEdge;
        // Draw the line in the physical outermost column on the selected side.
        for (auto* column : host->panelColumns()) {
            if (!column->isVisible()
                || host->sideOf(column) != (side == 0 ? PanelSide::Left : PanelSide::Right)) {
                continue;
            }
            const int x = column->mapToGlobal(QPoint()).x();
            if (!hit.owner || (side == 0 ? x < hit.owner->mapToGlobal(QPoint()).x()
                                         : x > hit.owner->mapToGlobal(QPoint()).x())) {
                hit.owner = column;
            }
        }
        if (!hit.owner) {
            hit.owner = const_cast<PanelColumn*>(this);
        }
        hit.kind = PanelLayoutModel::newColumn(side);
        return hit;
    }
    case Surface::ColumnEdge:
        hit.anchorColumn = anchor;
        hit.owner = anchor;
        hit.kind = PanelLayoutModel::newColumn(hits.columnEdge);
        return hit;
    case Surface::Tools:
        return {};
    case Surface::Local:
        break;
    }
    DropTarget target = resolveLocalDrop(globalPos, dragIsPanel_, dragGroup_);
    target.owner = const_cast<PanelColumn*>(this);
    if (target.outside) {
        // A point inside another column may still land there; that column's own
        // grammar decides the valid non-outside target.
        if (auto* host = owningHost()) {
            if (PanelColumn* other = host->columnAtGlobal(globalPos)) {
                if (other != this) {
                    DropTarget delegated =
                        other->resolveLocalDrop(globalPos, dragIsPanel_, dragGroup_);
                    if (delegated.valid && !delegated.outside) {
                        delegated.owner = other;
                        return delegated;
                    }
                }
            }
        }
        // M48: no in-body target and no other column claimed the point, so a
        // point beside this column docks a panel/group to its own
        // document-facing edge (left of a right column, and vice versa).
        if (auto* host = owningHost()) {
            int selfSide = -1;
            if (PanelColumn* self = host->columnEdgeAnchorAt(globalPos, nullptr, &selfSide)) {
                // Only a point strictly beyond the column's own edge docks a new
                // sibling; the last tab insertion maps a pixel past the edge, so
                // an exact-edge hit must stay an in-column drop.
                const QRect r(self->mapToGlobal(QPoint(0, 0)), self->size());
                const bool beyondEdge = globalPos.x() < r.left() - 2 || globalPos.x() > r.right() + 2;
                if (self == this && beyondEdge) {
                    DropTarget dock;
                    dock.valid = true;
                    dock.anchorColumn = const_cast<PanelColumn*>(this);
                    dock.owner = const_cast<PanelColumn*>(this);
                    dock.kind =
                        PanelLayoutModel::newColumn(selfSide);
                    return dock;
                }
            }
        }
    }
    return target;
}

PanelColumn::DropTarget PanelColumn::resolveLocalDrop(const QPoint& globalPos, bool dragIsPanel,
                                                       PanelGroup* dragGroup) const
{
    DropTarget target;
    if (toolsContent_) {
        // D4 atomic: the tools column has no in-column grouping target.
        return target;
    }
    if (Column::iconic && resolveIconicDrop(globalPos, dragIsPanel, target)) {
        return target;
    }
    auto* viewport = !Column::iconic && scroll_ && scroll_->isVisible() ? scroll_->viewport() : nullptr;
    const QRect bounds = viewport ? QRect(viewport->mapToGlobal(QPoint()), viewport->size()) : QRect();
    const auto ordered = groups();
    QList<PanelLayoutModel::DockRow> rows;
    if (bounds.contains(globalPos)) {
        rows.resize(ordered.size());
        for (int i = 0; i < ordered.size(); ++i) {
            auto* group = ordered.at(i);
            if (!group->isVisible()) {
                continue;
            }
            auto& row = rows[i];
            row.rect = QRect(group->mapToGlobal(QPoint()), group->size());
            row.bar = group->tabBarGlobalRect();
            row.tabCount = group->order.size();
            if (row.bar.contains(globalPos)) {
                row.insertion = group->tabInsertionIndexAt(globalPos);
            }
        }
    }
    static_cast<PanelLayoutModel::DropTarget&>(target) = PanelLayoutModel::hitColumn(
        rows, bounds, globalPos, dragIsPanel, ordered.indexOf(dragGroup));
    target.group = ordered.value(target.row);
    return target;
}

void PanelColumn::updateDragDim()
{
    // Phase 6: the draggable is dimmed for the whole drag. A torn-off transient
    // float is the dim target; otherwise the source group is, whether it sits
    // docked (its own transient effect) or inside a float (the float's effect).
    QWidget* target = dragFloat_;
    if (!target && dragSourceGroup_) {
        target = floatForGroup(dragSourceGroup_);
        if (!target) {
            target = dragSourceGroup_;
        }
    }
    setDragDimTarget(target);
}

void PanelColumn::setDragDimTarget(QWidget* target)
{
    if (target == dimTarget_) {
        return;
    }
    if (auto* floatWindow = qobject_cast<PanelFloat*>(dimTarget_)) {
        floatWindow->setDragDimmed(false);
    } else if (dimTarget_) {
        // The effect is this helper's own; removing it restores full opacity
        // and leaves nothing behind on the docked group.
        dimTarget_->setGraphicsEffect(nullptr);
    }
    dimTarget_ = target;
    if (auto* floatWindow = qobject_cast<PanelFloat*>(target)) {
        floatWindow->setDragDimmed(true);
    } else if (target) {
        auto* effect = new QGraphicsOpacityEffect(target);
        effect->setOpacity(0.6);
        target->setGraphicsEffect(effect);
    }
}

namespace {

// A separate application-wide filter keeps the column's widget filter local.
class DragReleaseWatcher : public QObject {
public:
    DragReleaseWatcher(QObject* parent, std::function<bool(QEvent*)> onEvent)
        : QObject(parent)
        , onEvent_(std::move(onEvent))
    {
    }

protected:
    bool eventFilter(QObject*, QEvent* event) override
    {
        return onEvent_(event);
    }

private:
    std::function<bool(QEvent*)> onEvent_;
};

} // namespace

void PanelColumn::watchDragRelease(bool on)
{
    if (!releaseWatcher_) {
        releaseWatcher_ = new DragReleaseWatcher(this, [this](QEvent* event) {
            if ((event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)
                && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
                event->accept();
                if (event->type() == QEvent::KeyPress) {
                    cancelDrag();
                }
                return true;
            }
            finishDragOnLostRelease(event);
            return false;
        });
    }
    if (on) {
        qApp->installEventFilter(releaseWatcher_);
    } else {
        qApp->removeEventFilter(releaseWatcher_);
    }
}

void PanelColumn::finishDragOnLostRelease(QEvent* event)
{
    // The gesture's own release normally ends the drag. On macOS the release
    // can reach another window when the cursor outruns the moving float, which
    // left the drag live and the float dimmed (#1784). Any release, or a mouse
    // event once the button is already up, ends it here, after the gesture's
    // own handler has had its chance.
    const QEvent::Type type = event->type();
    if (type != QEvent::MouseButtonRelease && type != QEvent::MouseMove
        && type != QEvent::MouseButtonPress) {
        return;
    }
    auto* mouse = static_cast<QMouseEvent*>(event);
    const bool release = type == QEvent::MouseButtonRelease && mouse->button() == Qt::LeftButton;
    // Only input from the window system says the button is really up; a
    // synthetic move sent to a widget carries no button state.
    const bool buttonUp = type != QEvent::MouseButtonRelease && event->spontaneous()
        && !(QGuiApplication::mouseButtons() & Qt::LeftButton);
    if (!dragActive_ || (!release && !buttonUp)) {
        return;
    }
    const QPoint globalPos = mouse->globalPosition().toPoint();
    watchDragRelease(false);
    QTimer::singleShot(0, this, [this, globalPos]() {
        if (dragActive_) {
            updateDrag(globalPos);
            commitDrop();
        }
    });
}

void PanelColumn::beginPanelDrag(PanelGroup* group, const QString& objectName,
                                 const QPoint& globalPos)
{
    if (!group) {
        return;
    }
    // M47: a tab drag out of a one-panel float would build a second one-panel
    // float and leave the source overlay behind as a ghost. The whole overlay is
    // the only meaningful thing to move, so route it through a group drag.
    if (floatForGroup(group) && group->visibleTitles().size() <= 1) {
        beginGroupDrag(group, globalPos);
        return;
    }
    dragActive_ = true;
    watchDragRelease(true);
    dragIsPanel_ = true;
    dragGroup_ = group;
    dragSourceGroup_ = group;
    dragPanel_ = objectName;
    dragOriginalIndex_ = groups().indexOf(group);
    dragOriginalPanelIndex_ = group->indexOfPanel(objectName);
    dragOriginalCurrentPanel_ = group->currentPanelName();
    // M43: a panel drag never reuses the source float. Leaving the column
    // builds a fresh one-panel float (createFloat), so clipping one tab out of
    // a float moves only that panel.
    dragFloat_ = nullptr;
    dragGrabOffset_ = globalPos - group->mapToGlobal(QPoint(0, 0));
    dropTarget_ = {};
    if (indicatorOwner_ && indicatorOwner_ != this) {
        indicatorOwner_->clearIndicator();
    }
    indicatorOwner_ = nullptr;
    clearIndicator();
    updateDragDim();
}

void PanelColumn::beginGroupDrag(PanelGroup* group, const QPoint& globalPos)
{
    if (!group) {
        return;
    }
    // The compact flyout hosts the group itself. A group drag out of it must
    // close the popup, or the now-empty shell is left behind as a rectangle.
    // Capture the offset from the popup position first so the float appears
    // where the group was, not where it gets restored.
    const QPoint grabOffset = globalPos - group->mapToGlobal(QPoint(0, 0));
    if (flyout_ && flyout_->isVisible() && flyoutGroup_ == group) {
        closeIconFlyout();
    }
    dragActive_ = true;
    watchDragRelease(true);
    dragIsPanel_ = false;
    dragGroup_ = group;
    dragSourceGroup_ = group;
    dragPanel_.clear();
    dragOriginalIndex_ = groups().indexOf(group);
    dragOriginalPanelIndex_ = -1;
    dragFloat_ = floatForGroup(group);
    dragGrabOffset_ = grabOffset;
    dropTarget_ = {};
    if (indicatorOwner_ && indicatorOwner_ != this) {
        indicatorOwner_->clearIndicator();
    }
    indicatorOwner_ = nullptr;
    clearIndicator();
    updateDragDim();
}

void PanelColumn::updateDrag(const QPoint& globalPos)
{
    if (!dragActive_) {
        return;
    }
    dropTarget_ = resolveDrop(globalPos);
    // Phase 4: a whole-group drag onto another group's tab bar tabifies into it.
    // The source column knows the drag kind; the target column renders it.
    dropTarget_.groupTabify = !dragIsPanel_ && dropTarget_.valid && !dropTarget_.outside
        && dropTarget_.onTabBar && dropTarget_.group && dropTarget_.group != dragGroup_
        && !dropTarget_.floatTarget;
    // M45 W1/W2: render the resolved target in the column that owns it, so a
    // cross-column drop draws its line in the target column.
    PanelColumn* owner = dropTarget_.owner ? dropTarget_.owner : this;
    if (indicatorOwner_ && indicatorOwner_ != owner) {
        indicatorOwner_->clearIndicator();
    }
    indicatorOwner_ = owner;
    // A drag floats only once it leaves every column (or the workspace): an
    // in-column reorder keeps the group docked and just moves the indicator, so
    // dragging a group does not yank it into an overlay. A cross-column drop
    // resolves a target in the other column and likewise stays docked; once torn
    // off, the overlay follows the cursor for the rest of the drag. An
    // iconic/compact strip keeps its in-strip reorder grammar and only floats
    // once the drag leaves it.
    const bool floatNow = dropTarget_.outside;
    if (floatNow) {
        if (!dragFloat_ && dragGroup_) {
            // A group lifted out of a flyout must leave the flyout and its empty
            // origin overlay behind before the new float is created.
            if (!dragIsPanel_ && dragGroup_ == flyoutGroup_) {
                PanelFloat* origin = flyoutFloat_;
                detachFlyoutForDrag(dragGroup_);
                if (origin) {
                    destroyFloat(origin);
                }
            }
            dragFloat_ = createFloat(dragGroup_, globalPos);
        } else if (dragFloat_) {
            moveFloat(dragFloat_, globalPos - dragGrabOffset_);
        }
    }
    if (dropTarget_.outside) {
        owner->clearIndicator();
        indicatorOwner_ = nullptr;
        updateDragDim();
        return;
    }
    if (dragFloat_) {
        moveFloat(dragFloat_, globalPos - dragGrabOffset_);
    }
    updateDragDim();
    owner->showIndicatorFor(dropTarget_);
}

bool PanelColumn::commitDrop()
{
    if (!dragActive_) {
        return false;
    }
    const DropTarget target = dropTarget_;
    // A drop can create a column or replace a temporary float. Resolve the
    // final group by panel name after the transfer has completed.
    const QString movedPanel = dragIsPanel_ ? dragPanel_ : dragGroup_->currentPanelName();
    PanelGroup* source = dragSourceGroup_;
    bool ok = false;
    setDragDimTarget(nullptr);
    if (indicatorOwner_ && indicatorOwner_ != this) {
        indicatorOwner_->clearIndicator();
    }
    indicatorOwner_ = nullptr;
    clearIndicator();
    if (!dragIsPanel_ && dragGroup_ == flyoutGroup_) {
        PanelFloat* origin = flyoutFloat_;
        detachFlyoutForDrag(dragGroup_);
        if (origin) {
            destroyFloat(origin);
        }
    }
    if (target.valid && !target.outside) {
        if (target.kind == DropKind::NewColumnLeft || target.kind == DropKind::NewColumnRight) {
            ok = applyNewColumnDrop(target.kind == DropKind::NewColumnLeft ? PanelSide::Left
                                                                          : PanelSide::Right,
                                    target.anchorColumn);
        } else if (target.onStrip) {
            ok = applyStripDrop(dragGroup_, dragPanel_, target.stripIndex, target.owner);
        } else if (dragIsPanel_) {
            // A tab drag always moves one panel: from the source tab stack when
            // it never left, or from a one-panel float when it did.
            ok = applyPanelDrop(dragGroup_, dragPanel_, target);
        } else {
            ok = applyGroupDrop(dragGroup_, target);
        }
        if (dragFloat_) {
            destroyFloat(dragFloat_);
        }
        if (ok && target.owner && target.group && target.group == target.owner->flyoutGroup_) {
            target.group->setCurrentPanel(movedPanel);
            target.owner->revealPanelContent(movedPanel);
        }
        if (ok && target.owner && target.owner != this && target.owner->railMode()) {
            target.owner->buildIconStrip();
        }
    } else {
        ok = dragFloat_ != nullptr;
    }
    // M44 W4: the panel's source group was kept alive for the whole drag; clean
    // it up once the panel has landed elsewhere (it is empty when the drag took
    // its only tab).
    if (source && source != dragGroup_ && source->visibleTitles().isEmpty()) {
        cleanupEmptyGroup(source);
    }
    dragActive_ = false;
    dragIsPanel_ = false;
    dragGroup_ = nullptr;
    dragSourceGroup_ = nullptr;
    dragPanel_.clear();
    dragGrabOffset_ = QPoint();
    dragOriginalIndex_ = -1;
    dragOriginalPanelIndex_ = -1;
    dragOriginalCurrentPanel_.clear();
    dragFloat_ = nullptr;
    dropTarget_ = {};
    watchDragRelease(false);
    if (Column::iconic) {
        buildIconStrip();
    }
    emit stateChanged();
    // M45 W4: a dynamic column whose last group just left is torn down; every
    // path funnels through the frame's one cleanup entry point.
    maybeRemoveSelf();
    if (ok && host_) {
        if (PanelColumn* destination = host_->columnForPanel(movedPanel)) {
            host_->activatePanelGroup(destination->resolveFlyoutGroup(movedPanel));
        }
    }
    return ok;
}

void PanelColumn::cancelDrag()
{
    watchDragRelease(false);
    setDragDimTarget(nullptr);
    if (indicatorOwner_ && indicatorOwner_ != this) {
        indicatorOwner_->clearIndicator();
    }
    indicatorOwner_ = nullptr;
    clearIndicator();
    PanelGroup* source = dragSourceGroup_;
    if (dragFloat_ && dragIsPanel_ && source && dragGroup_) {
        // A cancelled single-panel drag tore a transient one-panel group off.
        // Put the panel back into the group it came from at its original index;
        // reinserting the transient group instead would leave a second one.
        QString title;
        QIcon iconValue;
        int from = -1;
        if (QWidget* panel = dragGroup_->takePanel(dragPanel_, &title, &iconValue, &from)) {
            source->insertPanel(panel, title, iconValue,
                                qBound(0, dragOriginalPanelIndex_, int(source->order.size())));
            source->setCurrentPanel(dragOriginalCurrentPanel_);
            // Closing an emptied flyout hid its group in the splitter.
            source->setVisible(!source->visibleTitles().isEmpty());
        }
        wired_.remove(dragGroup_);
        destroyFloat(dragFloat_);
    } else if (dragFloat_ && dragGroup_ && dragOriginalIndex_ >= 0) {
        insertGroupAt(dragGroup_, qBound(0, dragOriginalIndex_, groups().size()));
        destroyFloat(dragFloat_);
    }
    // M44 W4: release the source group held for the drag's lifetime.
    if (source && source != dragGroup_ && source->visibleTitles().isEmpty()) {
        cleanupEmptyGroup(source);
    }
    dragActive_ = false;
    dragIsPanel_ = false;
    dragGroup_ = nullptr;
    dragSourceGroup_ = nullptr;
    dragPanel_.clear();
    dragGrabOffset_ = QPoint();
    dragOriginalIndex_ = -1;
    dragOriginalPanelIndex_ = -1;
    dragOriginalCurrentPanel_.clear();
    dragFloat_ = nullptr;
    dropTarget_ = {};
    if (Column::iconic) {
        buildIconStrip();
    }
    emit stateChanged();
    maybeRemoveSelf();
}

void PanelColumn::moveHiddenPanel(const QString& name, PanelColumn* owner, PanelGroup* destination,
                                  int index)
{
    PanelGroup* source = resolveFlyoutGroup(name);
    if (!source || source == destination || source->isPanelVisible(name)) {
        return;
    }
    DropTarget target;
    target.owner = owner;
    target.group = destination;
    target.onTabBar = true;
    target.tabIndex = index < 0 ? destination->panels().size() : index;
    if (applyPanelDrop(source, name, target)) {
        if (Column::iconic && (owner != this || floatForGroup(destination))) {
            buildIconStrip();
        }
    }
}

bool PanelColumn::applyPanelDrop(PanelGroup* source, const QString& name,
                                 const DropTarget& target)
{
    if (!source) {
        return false;
    }
    QString title;
    QIcon iconValue;
    int sourceIndex = -1;
    QWidget* panel = source->takePanel(name, &title, &iconValue, &sourceIndex);
    if (!panel) {
        return false;
    }
    if (target.onTabBar && target.group) {
        // Adjust a same-group move before clamping: an append resolves to the
        // pre-removal tab count, and clamping first would subtract twice.
        const int index = target.insertionIndex(target.group == source ? sourceIndex : -1);
        target.group->insertPanel(panel, title, iconValue, index);
    } else {
        // A body/boundary drop may resolve into another column; build the new
        // group in the target column so the commit matches the drawn line.
        PanelColumn* owner = target.owner ? target.owner : this;
        auto* group = new PanelGroup(owner);
        group->addPanel(panel, title, iconValue);
        owner->insertGroupAt(group, qBound(0, target.boundary, owner->groups().size()));
    }
    cleanupEmptyGroup(source);
    return true;
}

bool PanelColumn::applyStripDrop(PanelGroup* source, const QString& name, int stripIndex,
                                 PanelColumn* owner)
{
    if (!source) {
        return false;
    }
    auto* destination = owner ? owner : this;
    const auto& entries = destination->stripEntries_;
    // Map the flat strip insertion index to a target group and its local index.
    PanelGroup* targetGroup = nullptr;
    int localIndex = 0;
    const int count = entries.size();
    if (count == 0) {
        targetGroup = source;
        localIndex = qMax(0, source->indexOfPanel(name));
    } else if (stripIndex < count) {
        const int index = qBound(0, stripIndex, count);
        targetGroup = entries.at(index).group;
        for (int i = 0; i < index; ++i) {
            if (entries.at(i).group == targetGroup) {
                ++localIndex;
            }
        }
    } else {
        targetGroup = entries.last().group;
        for (const StripEntry& entry : entries) {
            if (entry.group == targetGroup) {
                ++localIndex;
            }
        }
    }
    if (!targetGroup) {
        targetGroup = source;
    }
    if (targetGroup == source) {
        QStringList order = source->order;
        const int from = order.indexOf(name);
        if (from < 0) {
            return false;
        }
        int target = qBound(0, localIndex, order.size() - 1);
        if (from < target) {
            --target;
        }
        order.move(from, target);
        source->setPanelOrder(order);
        return true;
    }
    QString title;
    QIcon iconValue;
    int sourceIndex = -1;
    QWidget* panel = source->takePanel(name, &title, &iconValue, &sourceIndex);
    if (!panel) {
        return false;
    }
    targetGroup->insertPanel(panel, title, iconValue,
                             qBound(0, localIndex, int(targetGroup->order.size())));
    cleanupEmptyGroup(source);
    return true;
}

bool PanelColumn::applyNewColumnDrop(PanelSide side, PanelColumn* anchor)
{
    auto* host = owningHost();
    if (!host || !dragGroup_) {
        return false;
    }
    PanelGroup* source = dragGroup_;
    PanelGroup* payload = source;
    QWidget* takenPanel = nullptr;
    QString takenTitle;
    QIcon takenIcon;
    int takenIndex = -1;
    if (dragIsPanel_ && !dragPanel_.isEmpty()) {
        takenPanel = source->takePanel(dragPanel_, &takenTitle, &takenIcon, &takenIndex);
        if (!takenPanel) {
            return false;
        }
        payload = new PanelGroup(this);
        payload->addPanel(takenPanel, takenTitle, takenIcon);
    }
    // A whole group is detached from this column's stack; a floating group is
    // already parented to its overlay and is simply adopted by the new column.
    // A single-panel drag leaves its source group in place (it keeps the rest).
    int index = -1;
    if (!dragIsPanel_) {
        // The group stops routing its drags here; the new column wires it. The
        // bookkeeping set must drop it too, or a later move back into this
        // column would early-return in `wireGroup` and leave it dead.
        QObject::disconnect(source, nullptr, this, nullptr);
        wired_.remove(source);
        index = groups().indexOf(source);
        if (index >= 0) {
            detach(source);
            source->setParent(nullptr);
        }
    }
    PanelColumn* destination = host->createPanelColumn(side, anchor);
    if (!destination) {
        if (takenPanel) {
            // No column to adopt the panel: put it back in the stack it was
            // lifted from so a failed drop neither orphans nor loses it. The
            // source group is the original one (createFloat may have swapped
            // dragGroup_ for a transient one-panel float that commitDrop tears
            // down after this returns).
            PanelGroup* home = dragSourceGroup_ ? dragSourceGroup_ : source;
            home->insertPanel(takenPanel, takenTitle, takenIcon,
                              qBound(0, takenIndex, int(home->order.size())));
            payload->deleteLater();
        } else if (index >= 0) {
            insertGroupAt(source, qBound(0, dragOriginalIndex_, groups().size()));
        }
        return false;
    }
    destination->addGroup(payload);
    if (dragIsPanel_) {
        cleanupEmptyGroup(source);
    }
    return true;
}

bool PanelColumn::applyGroupDrop(PanelGroup* group, const DropTarget& target)
{
    if (!group) {
        return false;
    }
    // Phase 3/4: a whole group dropped on another group's tab bar tabifies into
    // it (docked or float), moving every panel across as a tab through the one
    // merge mechanism. The single-panel float redirect is the same result.
    if (target.onTabBar && target.group && target.group != group) {
        return mergeGroupInto(group, target.group, target.tabIndex);
    }
    // A whole-group drop can resolve into another column; move the group there
    // so the commit matches the drawn line.
    PanelColumn* owner = target.owner ? target.owner : this;
    const int current = docked.indexOf(static_cast<PanelLayoutModel::Group*>(group));
    const int boundary = target.groupIndex(owner == this ? current : -1, owner->docked.size());
    if (current >= 0) {
        if (owner == this && boundary == current) {
            return true;
        }
        detach(group);
        group->setParent(nullptr);
    }
    if (owner != this) {
        // The group stops routing its drags through the source column and the
        // destination wires it. `wired_` must be cleared or `wireGroup`'s
        // early-return would leave a later move back dead.
        QObject::disconnect(group, nullptr, this, nullptr);
        wired_.remove(group);
    }
    owner->insertGroupAt(group, boundary);
    return true;
}

bool PanelColumn::mergeGroupInto(PanelGroup* source, PanelGroup* dest,
                                 int at)
{
    if (!source || !dest || source == dest) {
        return false;
    }
    const QStringList names = source->order;
    if (names.isEmpty()) {
        return false;
    }
    int index = qBound(0, at, int(dest->order.size()));
    for (const QString& name : names) {
        QString title;
        QIcon iconValue;
        int from = -1;
        const bool wasVisible = source->isPanelVisible(name);
        QWidget* panel = source->takePanel(name, &title, &iconValue, &from);
        if (!panel) {
            continue;
        }
        dest->insertPanel(panel, title, iconValue, index);
        // Preserve each tab's hidden state across the merge, so tabifying a group
        // does not reveal panels the user had closed inside it.
        if (!wasVisible) {
            dest->setPanelVisible(name, false);
        }
        ++index;
    }
    // The now-empty source is torn down through the one cleanup path (which also
    // destroys a source float).
    cleanupEmptyGroup(source);
    return true;
}

} // namespace pictura
