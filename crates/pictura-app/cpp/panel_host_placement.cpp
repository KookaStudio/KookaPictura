#include "panel_host.h"

#include "panels/panel_group.h"

#include <QtCore/QScopedValueRollback>
#include <QtWidgets/QSplitter>

#include <algorithm>

namespace pictura {
namespace {

// Count each missing column once even if it held several groups. Distances
// start at the document and increase outwards independently on either side.
QList<int> dormantSlots(PanelColumn* primary, int offset)
{
    QList<int> slotsByDistance;
    for (PanelGroup* group : primary->groups()) {
        const int position = group->placement.removedColumn.value(QStringLiteral("offset")).toInt();
        if (position && (position < 0) == (offset < 0)) {
            const int distance = qAbs(qBound(-QWIDGETSIZE_MAX, position, QWIDGETSIZE_MAX));
            if (!slotsByDistance.contains(distance)) {
                slotsByDistance.append(distance);
            }
        }
    }
    std::sort(slotsByDistance.begin(), slotsByDistance.end());
    return slotsByDistance;
}

} // namespace

QJsonObject PanelGroup::Placement::save() const
{
    QJsonObject state;
    if (!unassigned.isEmpty()) {
        state.insert(QStringLiteral("unassigned"), QJsonArray::fromStringList(unassigned));
    }
    if (!closedTogether.isEmpty()) {
        state.insert(QStringLiteral("together"), QJsonArray::fromStringList(closedTogether));
    }
    if (closedFloat.isValid()) {
        state.insert(QStringLiteral("float"), QJsonArray{closedFloat.x(), closedFloat.y(),
                                                        closedFloat.width(), closedFloat.height()});
    }
    if (!removedColumn.isEmpty()) {
        state.insert(QStringLiteral("column"), removedColumn);
    }
    return state;
}

void PanelGroup::Placement::restore(const QJsonObject& state)
{
    *this = {};
    for (const auto& name : state.value(QStringLiteral("unassigned")).toArray()) {
        unassigned.append(name.toString());
    }
    for (const auto& name : state.value(QStringLiteral("together")).toArray()) {
        closedTogether.append(name.toString());
    }
    const QJsonArray rect = state.value(QStringLiteral("float")).toArray();
    if (rect.size() == 4) {
        closedFloat = QRect(rect[0].toInt(), rect[1].toInt(), rect[2].toInt(), rect[3].toInt());
    }
    removedColumn = state.value(QStringLiteral("column")).toObject();
}

bool PanelColumn::hasVisiblePanels() const
{
    for (PanelGroup* group : groups_) {
        if (group && !group->visibleTitles().isEmpty()) {
            return true;
        }
    }
    return false;
}

void PanelHost::rememberRemovedColumn(PanelColumn* column)
{
    const int index = centerSplitter_->indexOf(column);
    const int document = centerSplitter_->indexOf(documentPane());
    if (index < 0 || document < 0) {
        return;
    }
    int distance = qAbs(index - document);
    for (int missing : dormantSlots(panelColumn_, index - document)) {
        if (missing <= distance) {
            ++distance;
        }
    }
    QJsonObject location;
    for (PanelGroup* group : column->groups()) {
        if (group->placement.closedFloat.isValid() || group->panels().isEmpty()) {
            continue;
        }
        if (location.isEmpty()) {
            location = QJsonObject{
                {QStringLiteral("key"), group->panels().first()->objectName()},
                {QStringLiteral("offset"), index < document ? -distance : distance},
                {QStringLiteral("rail"), column->railMode()},
                {QStringLiteral("width"), column->persistedWidth()}};
        }
        group->placement.removedColumn = location;
    }
}

void PanelHost::restoreRemovedColumn(PanelColumn* owner, PanelGroup* group)
{
    const QJsonObject location = group->placement.removedColumn;
    const int offset = location.value(QStringLiteral("offset")).toInt();
    if (!offset || owner != panelColumn_) {
        return;
    }
    QScopedValueRollback<bool> restoring(restoringPanelSession_, true);
    const bool left = (offset < 0) != (centerSplitter_->layoutDirection() == Qt::RightToLeft);
    PanelColumn* target = createPanelColumn(left ? PanelSide::Left : PanelSide::Right, nullptr);
    if (!target) {
        return;
    }
    const int document = centerSplitter_->indexOf(documentPane());
    const int distance = qAbs(qBound(-QWIDGETSIZE_MAX, offset, QWIDGETSIZE_MAX));
    int liveDistance = distance;
    for (int missing : dormantSlots(panelColumn_, offset)) {
        if (missing < distance) {
            --liveDistance;
        }
    }
    const int index = offset < 0 ? document - liveDistance : document + liveDistance;
    centerSplitter_->insertWidget(qBound(0, index, centerSplitter_->count() - 1), target);
    for (PanelGroup* candidate : owner->groups()) {
        if (candidate->placement.removedColumn == location && owner->takeGroup(candidate)) {
            candidate->placement.removedColumn = {};
            target->adoptGroup(candidate);
        }
    }
    target->setAutoShowHidden(owner->autoShowHidden());
    target->setAutoCollapseIconic(owner->autoCollapseIconic());
    target->setRailMode(location.value(QStringLiteral("rail")).toBool());
    target->setRestoredWidth(location.value(QStringLiteral("width")).toInt());
    reapplyColumnStretch();
}

void PanelColumn::restoreClosedTabs(PanelGroup* group)
{
    for (const QString& name : group->placement.closedTogether) {
        if (group->setPanelVisible(name, true)) {
            panelVisible_[name] = true;
        }
    }
    group->placement.closedTogether.clear();
}

PanelColumn* PanelHost::createDefaultColumn(const QJsonArray& factory, const QJsonObject& column,
                                            PanelSide side)
{
    PanelColumn* anchor = nullptr;
    qint64 nearest = 0;
    const int order = column.value(QStringLiteral("order")).toInt();
    for (const auto& entry : factory) {
        const auto other = entry.toObject();
        if (other.value(QStringLiteral("side")) != column.value(QStringLiteral("side"))) {
            continue;
        }
        const qint64 delta = qint64(other.value(QStringLiteral("order")).toInt()) - order;
        if (!delta || (anchor && qAbs(delta) >= qAbs(nearest))) {
            continue;
        }
        for (const auto& value : other.value(QStringLiteral("groups")).toArray()) {
            const auto tabs = value.toObject().value(QStringLiteral("order")).toArray();
            for (const auto& tab : tabs) {
                const auto sibling = tab.toString();
                auto* candidate = columnForPanel(sibling);
                auto* landmark = candidate ? candidate->groupForPanel(sibling) : nullptr;
                if (landmark && !landmark->placement.unassigned.contains(sibling)
                    && landmark->placement.removedColumn.isEmpty()
                    && !landmark->placement.closedFloat.isValid() && candidate->side() == side
                    && !candidate->isFooter() && !candidate->isColumnFloating()) {
                    anchor = candidate;
                    nearest = delta;
                    break;
                }
            }
            if (nearest == delta) {
                break;
            }
        }
    }
    if (!anchor) {
        return createPanelColumn(side);
    }
    const bool before = (nearest > 0) != (centerSplitter_->layoutDirection() == Qt::RightToLeft);
    return createPanelColumn(before ? PanelSide::Left : PanelSide::Right, anchor);
}

bool PanelHost::placeAtWorkspaceDefault(const QString& name)
{
    // Older layouts may omit a panel entirely. An explicit saved membership,
    // including an intentionally hidden tab, never reaches this path.
    const int workspace = workspaceIndexOf(activeWorkspace());
    if (workspace < 0) {
        return false;
    }
    const auto& factory = workspaceStore_.workspaces.at(workspace).factory;
    for (const auto& entry : factory) {
        const auto column = entry.toObject();
        const auto groups = column.value(QStringLiteral("groups")).toArray();
        for (int position = 0; position < groups.size(); ++position) {
            const auto group = groups.at(position).toObject();
            const auto order = group.value(QStringLiteral("order")).toArray();
            const auto unassigned = group.value(QStringLiteral("reopen")).toObject()
                                        .value(QStringLiteral("unassigned")).toArray();
            if (!order.contains(name) || unassigned.contains(name)) {
                continue;
            }
            QScopedValueRollback<bool> restoring(restoringPanelSession_, true);
            for (const auto& tab : order) {
                const QString sibling = tab.toString();
                PanelColumn* owner = columnForPanel(sibling);
                PanelGroup* target = owner ? owner->resolveFlyoutGroup(sibling) : nullptr;
                if (!target || target->placement.unassigned.contains(sibling)) {
                    continue;
                }
                restoreRemovedColumn(owner, target);
                owner = columnForPanel(sibling);
                auto* source = columnForPanel(name);
                if (!source || !owner) {
                    return false;
                }
                int index = target->indexOfPanel(sibling);
                for (const auto& member : order) {
                    if (member == name) {
                        break;
                    }
                    const int previous = target->indexOfPanel(member.toString());
                    if (previous >= 0) {
                        index = previous + 1;
                    }
                }
                source->moveHiddenPanel(name, owner, target, index);
                return true;
            }

            // The whole default group is missing. Keep existing columns in
            // their customized modes and supply the factory mode if absent.
            const bool rail = column.value(QStringLiteral("railMode")) == QStringLiteral("iconic");
            const bool left = column.value(QStringLiteral("side")) == QStringLiteral("left");
            const PanelSide side = left != (centerSplitter_->layoutDirection() == Qt::RightToLeft)
                ? PanelSide::Left : PanelSide::Right;
            PanelColumn* owner = nullptr;
            int insertion = -1;
            // Prefer a nearby factory group as a landmark. Leave other
            // groups, including user-created ones, in their current order.
            for (int distance = 1; !owner && distance < groups.size(); ++distance) {
                for (int neighbor : {position - distance, position + distance}) {
                    if (neighbor < 0 || neighbor >= groups.size()) {
                        continue;
                    }
                    const auto adjacent = groups.at(neighbor).toObject();
                    const auto tabs = adjacent.value(QStringLiteral("order")).toArray();
                    for (const auto& tab : tabs) {
                        const auto sibling = tab.toString();
                        auto* candidate = columnForPanel(sibling);
                        auto* landmark = candidate ? candidate->groupForPanel(sibling) : nullptr;
                        if (!landmark || landmark->placement.unassigned.contains(sibling)
                            || landmark->placement.closedFloat.isValid()) {
                            continue;
                        }
                        const auto removed = landmark->placement.removedColumn;
                        if (!removed.isEmpty()) {
                            if (removed.value(QStringLiteral("rail")).toBool() != rail
                                || (removed.value(QStringLiteral("offset")).toInt() < 0) != left) {
                                continue;
                            }
                            restoreRemovedColumn(candidate, landmark);
                            candidate = columnForPanel(sibling);
                        }
                        if (candidate && candidate->side() == side && candidate->railMode() == rail
                            && !candidate->isColumnFloating() && !candidate->isFooter()) {
                            owner = candidate;
                            insertion = owner->groups().indexOf(landmark) + (neighbor < position);
                            break;
                        }
                    }
                    if (owner) {
                        break;
                    }
                }
            }
            if (!owner) {
                for (PanelColumn* candidate : panelColumns()) {
                    if (!candidate->isToolsColumn() && candidate->side() == side
                        && candidate->railMode() == rail) {
                        owner = candidate;
                        break;
                    }
                }
            }
            if (!owner) {
                owner = createDefaultColumn(factory, column, side);
                if (!owner) {
                    return false;
                }
                owner->setRailMode(rail);
                owner->setRestoredWidth(column.value(QStringLiteral("width")).toInt());
            }
            auto* source = columnForPanel(name);
            if (!source) {
                return false;
            }
            auto* target = new PanelGroup(owner);
            target->setObjectName(QStringLiteral("panelGroup_") + name);
            owner->addGroup(target, insertion);
            source->moveHiddenPanel(name, owner, target);
            return true;
        }
    }
    return false;
}

void PanelHost::setPanelVisible(const QString& objectName, bool visible)
{
    PanelColumn* owner = columnForPanel(objectName);
    if (!owner) {
        return;
    }
    if (visible && !owner->isFooter() && !owner->isPanelVisible(objectName)) {
        PanelGroup* group = owner->resolveFlyoutGroup(objectName);
        if (!group) {
            return;
        }
        if (group->placement.unassigned.contains(objectName)) {
            if (!placeAtWorkspaceDefault(objectName)) {
                if (PanelColumn* target = workspaceColumnForGroup(activeGroup_)) {
                    owner->moveHiddenPanel(objectName, target, activeGroup_);
                } else {
                    restoreRemovedColumn(owner, group);
                }
            }
        } else {
            restoreRemovedColumn(owner, group);
        }
        // An empty source column can also rehome a live float.
        owner = columnForPanel(objectName);
        if (!owner) {
            return;
        }
    }
    const bool openingFooter = visible && owner == footerColumn_ && owner->isHidden();
    owner->showPanel(objectName, visible);
    if (openingFooter && !owner->isHidden()) {
        resizeMeasurementLogFooter();
    }
    if (visible && panelChromeVisible_) {
        if (PanelColumn* current = columnForPanel(objectName)) {
            current->revealPanelContent(objectName);
        }
    }
}

} // namespace pictura
