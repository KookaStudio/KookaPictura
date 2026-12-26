#include "panel_layout_model.h"
#include "panel_column_internal.h"

#include <algorithm>

namespace pictura {
namespace {

void writeFloat(QJsonObject& entry, const QRect& rect)
{
    entry.insert("floating", true);
    entry.insert("floatGeometry", QJsonArray{rect.x(), rect.y(), rect.width(), rect.height()});
}

QRect readFloat(const QJsonObject& entry)
{
    const auto rect = entry.value("floatGeometry").toArray();
    return rect.size() == 4
        ? QRect(rect[0].toInt(), rect[1].toInt(), rect[2].toInt(), rect[3].toInt())
        : QRect();
}

} // namespace

QJsonObject PanelLayoutModel::Placement::save() const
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

void PanelLayoutModel::Placement::restore(const QJsonObject& state)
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

int PanelLayoutModel::Group::insertTab(const QString& name, int at)
{
    at = qBound(0, at, int(order.size()));
    order.insert(at, name);
    visible.insert(name);
    return at;
}

int PanelLayoutModel::Group::takeTab(const QString& name)
{
    const int index = order.indexOf(name);
    if (index >= 0) {
        order.removeAt(index);
        visible.remove(name);
        placement.unassigned.removeAll(name);
        placement.closedTogether.removeAll(name);
    }
    return index;
}

bool PanelLayoutModel::Group::collapse(bool compact)
{
    collapsed = compact;
    if (compact && minimized) {
        minimized = false;
        return true;
    }
    return false;
}

void PanelLayoutModel::Group::reorder(const QStringList& names)
{
    QStringList result;
    for (const auto& name : names) {
        if (order.removeOne(name)) {
            result.append(name);
        }
    }
    order = result + order;
}

bool PanelLayoutModel::Group::showTab(const QString& name, bool show)
{
    if (!order.contains(name)) {
        return false;
    }
    if (show) {
        visible.insert(name);
        placement.unassigned.removeAll(name);
    } else {
        visible.remove(name);
    }
    return true;
}

QJsonObject PanelLayoutModel::Group::save() const
{
    QJsonArray shown;
    for (const auto& name : order) {
        if (visible.contains(name)) {
            shown.append(name);
        }
    }
    QJsonObject entry{{"name", groupName}, {"order", QJsonArray::fromStringList(order)},
                      {"visible", shown}, {"minimized", minimized}, {"collapsed", collapsed}};
    const auto reopen = placement.save();
    if (!reopen.isEmpty()) {
        entry.insert("reopen", reopen);
    }
    if (detached) {
        writeFloat(entry, floatGeometry);
    } else if (savedHeight > 0) {
        entry.insert("height", savedHeight);
    }
    return entry;
}

PanelLayoutModel::Group PanelLayoutModel::Group::restore(const QJsonObject& entry)
{
    Group result;
    result.groupName = entry.value("name").toString();
    for (const auto& name : entry.value("order").toArray()) {
        result.order.append(name.toString());
    }
    for (const auto& name : entry.value("visible").toArray()) {
        result.visible.insert(name.toString());
    }
    result.placement.restore(entry.value("reopen").toObject());
    result.minimized = entry.value("minimized").toBool();
    result.collapsed = entry.value("collapsed").toBool();
    result.savedHeight = entry.value("height").toInt();
    result.pendingHeight = result.savedHeight > 0;
    result.detached = entry.value("floating").toBool();
    result.floatGeometry = readFloat(entry);
    return result;
}

void PanelLayoutModel::Column::toggleRail(bool compact, int width)
{
    if (compact && !iconic && width > 0) {
        normalWidth = width;
    }
    iconic = compact;
}

int PanelLayoutModel::Column::dock(Group* group, int index)
{
    detach(group);
    index = qBound(0, index, int(docked.size()));
    docked.insert(index, group);
    return index;
}

void PanelLayoutModel::Column::detach(Group* group)
{
    docked.removeOne(group);
    floated.removeOne(group);
    group->detached = false;
    group->floatGeometry = {};
}

void PanelLayoutModel::Column::tearOff(Group* group, const QRect& geometry)
{
    detach(group);
    group->floatGeometry = geometry;
    group->detached = true;
    floated.append(group);
}

PanelLayoutModel::Snapshot PanelLayoutModel::Column::snapshot() const
{
    Snapshot result;
    static_cast<ColumnState&>(result) = *this;
    for (const auto* group : docked) {
        result.groups.append(*group);
    }
    for (const auto* group : floated) {
        result.groups.append(*group);
    }
    return result;
}

int PanelLayoutModel::DropTarget::insertionIndex(int from) const
{
    return from >= 0 && from < tabIndex ? tabIndex - 1 : tabIndex;
}

int PanelLayoutModel::DropTarget::groupIndex(int from, int count) const
{
    // A group dropped on its own tab bar stays put. A boundary is measured
    // before removing the source, so later slots shift back by one.
    const int slot = onTabBar ? row : boundary;
    const int index = slot < 0 ? count : qMin(slot, count);
    return from >= 0 && from < index ? index - 1 : index;
}

PanelLayoutModel::Surface PanelLayoutModel::Hits::preferred() const
{
    // Raised overlays and rail icons can overlap the edge bands. A tools
    // column still accepts a new neighbour, but never a tab or group.
    if (overlay) return Surface::Float;
    if (rail) return Surface::Rail;
    if (footer) return Surface::Footer;
    if (workspaceEdge >= 0) return Surface::WorkspaceEdge;
    if (columnEdge >= 0) return Surface::ColumnEdge;
    return tools ? Surface::Tools : Surface::Local;
}

int PanelLayoutModel::workspaceEdge(QRect workspace, QPoint point)
{
    // ponytail: chosen workspace band, not a sourced CS6 metric.
    constexpr int margin = 28;
    if (point.x() < workspace.left() + margin) {
        return 0;
    }
    return point.x() > workspace.left() + workspace.width() - margin ? 1 : -1;
}

int PanelLayoutModel::columnEdge(QRect column, QPoint point)
{
    // ponytail: chosen column proximity band, not a sourced CS6 metric.
    constexpr int band = 26;
    if (column.width() <= band || point.y() < column.top() || point.y() > column.bottom()) {
        return -1;
    }
    if (point.x() >= column.left() - band && point.x() <= column.left()) {
        return 0;
    }
    return point.x() >= column.right() && point.x() <= column.right() + band ? 1 : -1;
}

PanelLayoutModel::DropKind PanelLayoutModel::newColumn(int side)
{
    return side == 0 ? DropKind::NewColumnLeft : DropKind::NewColumnRight;
}

PanelLayoutModel::DropTarget PanelLayoutModel::hitColumn(
    const QList<DockRow>& rows, QRect viewport, QPoint point, bool panel, int source)
{
    DropTarget target;
    target.valid = true;
    if (!viewport.contains(point)) {
        target.outside = true;
        target.kind = DropKind::Outside;
        return target;
    }
    target.kind = DropKind::AboveGroup;
    // A tab in the top band wins over the otherwise unreachable first boundary.
    if (point.y() <= viewport.top() + kColumnEdgeBand
        && std::none_of(rows.cbegin(), rows.cend(),
                        [point](const DockRow& row) { return row.bar.contains(point); })) {
        target.boundary = 0;
        return target;
    }
    if (point.y() >= viewport.bottom() - kColumnEdgeBand) {
        target.kind = DropKind::BelowGroup;
        target.boundary = rows.size();
        return target;
    }
    target.boundary = rows.size();
    for (int i = 0; i < rows.size(); ++i) {
        const auto& row = rows.at(i);
        if (!row.rect.isValid()) {
            continue;
        }
        const bool below = point.y() >= row.rect.top() + row.rect.height() / 2;
        if (!below && target.boundary == rows.size()) {
            target.boundary = i;
        }
        const int tab = row.bar.contains(point) ? row.insertion : -1;
        if (tab >= 0 || row.rect.contains(point)) {
            auto hit = hitGroup(i, tab, row.tabCount, panel, i == source,
                                point.y() > row.bar.bottom(), below);
            if (tab >= 0) {
                hit.boundary = target.boundary;
            }
            return hit;
        }
    }
    return target;
}

PanelLayoutModel::DropTarget PanelLayoutModel::hitGroup(
    int row, int tab, int count, bool panel, bool same, bool inBody, bool below)
{
    DropTarget target;
    target.valid = true;
    target.row = row;
    if (tab >= 0 || (!panel && !same && inBody)) {
        target.onTabBar = true;
        target.tabIndex = tab >= 0 ? tab : count;
        target.kind = same ? DropKind::Reorder : DropKind::IntoGroup;
    } else {
        target.kind = below ? DropKind::BelowGroup : DropKind::AboveGroup;
        target.boundary = below ? row + 1 : row;
    }
    return target;
}

PanelLayoutModel::DropTarget PanelLayoutModel::hitStrip(
    const QList<Icon>& icons, const QList<StripRow>& rows, QPoint point, bool panel)
{
    DropTarget target;
    target.valid = true;
    target.stripIndex = icons.size();
    for (int i = 0; i < icons.size(); ++i) {
        const auto rect = icons.at(i).rect;
        if (rect.isValid() && point.y() < rect.top() + rect.height() / 2) {
            target.stripIndex = i;
            break;
        }
    }
    const auto boundary = [&](int row, bool below) {
        target.kind = below ? DropKind::BelowGroup : DropKind::AboveGroup;
        target.row = row;
        target.boundary = below ? row + 1 : row;
        return target;
    };
    const auto tab = [&](int row, int index, int stripIndex) {
        target.kind = DropKind::IntoGroup;
        target.onTabBar = true;
        target.row = row;
        target.tabIndex = index;
        target.stripIndex = stripIndex;
        return target;
    };
    // A hit on an icon wins over the adjacent divider. The lower half of
    // the final icon appends even when the next row is close by.
    for (int i = 0; i < icons.size(); ++i) {
        const auto& icon = icons.at(i);
        if (icon.row < 0 || !icon.rect.adjusted(0, 2, 0, -2).contains(point)) {
            continue;
        }
        target.stripIndex = i;
        const bool below = point.y() > icon.rect.center().y();
        if (!panel) {
            return boundary(icon.row, below);
        }
        if (below && (i + 1 == icons.size() || icons.at(i + 1).row != icon.row)) {
            return tab(icon.row, rows.at(icon.row).tabCount, i + 1);
        }
        return tab(icon.row, icon.tab, i);
    }
    for (int i = 0; i < rows.size(); ++i) {
        const auto rect = rows.at(i).divider;
        if (rect.width() > 0
            && rect.adjusted(0, -kCompactNearBand - 1, 0, kCompactNearBand + 1).contains(point)) {
            return boundary(i, false);
        }
    }
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).grip.contains(point)) {
            return boundary(i, false);
        }
    }
    int gap = rows.size();
    for (int i = 0; i < rows.size(); ++i) {
        const QRect rect = rows.at(i).box;
        if (!rect.isValid()) {
            continue;
        }
        if (gap == rows.size() && point.y() < rect.center().y()) {
            gap = i;
        }
        if (!rect.adjusted(0, -kCompactNearBand, 0, kCompactNearBand).contains(point)) {
            continue;
        }
        if (!panel) {
            return boundary(i, point.y() > rect.center().y());
        }
        for (int j = icons.size() - 1; j >= 0; --j) {
            const auto& icon = icons.at(j);
            if (icon.row == i) {
                if (icon.rect.isValid() && point.y() > icon.rect.top() + icon.rect.height() / 2) {
                    return tab(i, rows.at(i).tabCount, j + 1);
                }
                break;
            }
        }
        target.row = i;
        target.kind = DropKind::OnStrip;
        target.onStrip = true;
        return target;
    }
    target.kind = DropKind::AboveGroup;
    target.boundary = gap;
    return target;
}

QList<int> PanelLayoutModel::resizeDock(QList<int> sizes, int document, int owner, int growth,
                                        int minimum, int maximum, int documentMinimum)
{
    const int slack = qMax(0, sizes[document] - documentMinimum);
    const int limit = qMin(maximum, sizes[owner] + slack);
    const int target = qBound(minimum, sizes[owner] + growth, qMax(minimum, limit));
    sizes[document] -= target - sizes[owner];
    sizes[owner] = target;
    return sizes;
}

int PanelLayoutModel::edgeIndex(PanelSide side, bool rtl, int anchor, int count)
{
    const bool before = (side == PanelSide::Left) != rtl;
    return anchor >= 0 ? (before ? anchor : anchor + 1) : (before ? 0 : count);
}

void PanelLayoutModel::insert(int index, Column* column, PanelSide side)
{
    remove(column);
    column->logicalSide = side;
    columns_.insert(qBound(0, index, int(columns_.size())), column);
}

void PanelLayoutModel::remove(Column* column)
{
    columns_.removeOne(column);
}

QList<PanelLayoutModel::Snapshot> PanelLayoutModel::snapshot() const
{
    QList<Snapshot> layout;
    for (const auto* column : columns_) {
        layout.append(column->snapshot());
    }
    return layout;
}

QJsonArray PanelLayoutModel::Snapshot::saveGroups() const
{
    QJsonArray result;
    for (const auto& group : groups) {
        result.append(group.save());
    }
    return result;
}

QJsonArray PanelLayoutModel::save(const QList<Snapshot>& layout)
{
    QJsonArray result;
    for (const auto& column : layout) {
        QJsonObject entry{{"order", int(result.size())}, {"groups", column.saveGroups()}};
        if (column.footer) {
            entry.insert("side", "bottom");
        } else {
            entry.insert("side", column.logicalSide == PanelSide::Left ? "left" : "right");
            entry.insert("width", column.normalWidth);
            if (column.iconic && column.stripWidth > 0) {
                entry.insert("stripWidth", column.stripWidth);
            }
            entry.insert("railMode", column.iconic ? "iconic" : "normal");
            if (column.detached) {
                writeFloat(entry, column.floatGeometry);
            }
            if (column.tools) {
                entry.insert("tools", true);
            }
        }
        result.append(entry);
    }
    return result;
}

QList<PanelLayoutModel::Snapshot> PanelLayoutModel::restore(
    const QJsonArray& layout, const QString& railMode, int primaryWidth, int defaultWidth)
{
    QList<QJsonObject> entries;
    for (const auto& item : layout) {
        if (item.isObject()) {
            entries.append(item.toObject());
        }
    }
    std::stable_sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
        return a.value("order").toInt() < b.value("order").toInt();
    });
    QList<Snapshot> result;
    bool primarySeen = false;
    for (const auto& entry : entries) {
        Snapshot column;
        column.tools = entry.value("tools").toBool();
        column.footer = entry.value("side").toString() == "bottom";
        column.logicalSide = entry.value("side").toString() == "left"
            ? PanelSide::Left : PanelSide::Right;
        column.normalWidth = entry.value("width").toInt();
        column.stripWidth = entry.value("stripWidth").toInt();
        column.iconic = entry.value("railMode").toString() == "iconic";
        if (!column.tools && !column.footer) {
            // Before per-column widths, only the first logical right column
            // inherited the global normal width. A stored width still wins.
            const bool primary = !primarySeen && column.logicalSide == PanelSide::Right;
            primarySeen |= primary;
            if (column.normalWidth <= 0) {
                column.normalWidth = primary && primaryWidth > 0 ? primaryWidth : defaultWidth;
            }
            if (!entry.contains("railMode")) {
                column.iconic = railMode == "iconic";
            }
        }
        column.detached = entry.value("floating").toBool();
        column.floatGeometry = readFloat(entry);
        for (const auto& group : entry.value("groups").toArray()) {
            column.groups.append(Group::restore(group.toObject()));
        }
        result.append(column);
    }
    return result;
}

} // namespace pictura
