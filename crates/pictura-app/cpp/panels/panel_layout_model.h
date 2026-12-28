#pragma once

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QRect>
#include <QtCore/QSet>
#include <QtCore/QStringList>

namespace pictura {

enum class PanelSide { Left, Right };

// Nodes have stable addresses for their entire lifetime, including while a
// group is detached during a drag. A snapshot owns values and outlives them.
class PanelLayoutModel {
public:
    struct Placement {
        QStringList unassigned;
        QStringList closedTogether;
        QRect closedFloat;
        QJsonObject removedColumn;
        QJsonObject save() const;
        void restore(const QJsonObject& state);
    };

    struct Group {
        QString groupName;
        QStringList order;
        QSet<QString> visible;
        Placement placement;
        bool minimized = false;
        bool collapsed = false;
        int savedHeight = 0;
        bool pendingHeight = false;
        QRect floatGeometry;
        bool detached = false;

        int insertTab(const QString& name, int at);
        int takeTab(const QString& name);
        void reorder(const QStringList& names);
        bool collapse(bool compact);
        bool showTab(const QString& name, bool show);
        QJsonObject save() const;
        static Group restore(const QJsonObject& entry);
    };

    struct ColumnState {
        PanelSide logicalSide = PanelSide::Right;
        bool iconic = false;
        int normalWidth = 0;
        int stripWidth = 0;
        bool tools = false;
        bool footer = false;
        bool detached = false;
        QRect floatGeometry;
    };

    struct Snapshot : ColumnState {
        QList<Group> groups;
        QJsonArray saveGroups() const;
    };

    struct Column : ColumnState {
        QList<Group*> docked;
        QList<Group*> floated;

        void toggleRail(bool compact, int width);
        int dock(Group* group, int index);
        void detach(Group* group);
        void tearOff(Group* group, const QRect& geometry);
        Snapshot snapshot() const;
    };

    enum class DropKind {
        None, Reorder, IntoGroup, AboveGroup, BelowGroup, OnStrip,
        NewColumnLeft, NewColumnRight, Outside
    };
    struct DropTarget {
        bool valid = false;
        bool outside = false;
        bool onTabBar = false;
        bool onStrip = false;
        int row = -1;
        int tabIndex = -1;
        int boundary = -1;
        int stripIndex = -1;
        DropKind kind = DropKind::None;
        bool groupTabify = false;
        int insertionIndex(int from) const;
        int groupIndex(int from, int count) const;
    };

    enum class Surface { Float, Rail, Footer, WorkspaceEdge, ColumnEdge, Tools, Local };
    struct Hits {
        bool overlay = false;
        bool rail = false;
        bool footer = false;
        int workspaceEdge = -1;
        int columnEdge = -1;
        bool tools = false;
        Surface preferred() const;
    };
    static int workspaceEdge(QRect workspace, QPoint point);
    static int columnEdge(QRect column, QPoint point);
    struct DockRow {
        QRect rect;
        QRect bar;
        int insertion = -1;
        int tabCount = 0;
    };
    static DropTarget hitColumn(const QList<DockRow>& rows, QRect viewport,
                                QPoint point, bool panel, int source);
    static DropKind newColumn(int side);
    struct Icon {
        QRect rect;
        int row;
        int tab;
    };
    struct StripRow {
        QRect box;
        QRect grip;
        QRect divider;
        int tabCount;
    };
    static DropTarget hitStrip(const QList<Icon>& icons, const QList<StripRow>& rows,
                               QPoint point, bool panel);
    static DropTarget hitGroup(int row, int tab, int count, bool panel,
                               bool same, bool inBody, bool below);
    static QList<int> resizeDock(QList<int> sizes, int document, int owner, int growth,
                                 int minimum, int maximum, int documentMinimum);
    static int edgeIndex(PanelSide side, bool rtl, int anchor, int count);
    void insert(int index, Column* column, PanelSide side);
    void remove(Column* column);
    const QList<Column*>& columns() const { return columns_; }
    QList<Snapshot> snapshot() const;
    static QJsonArray save(const QList<Snapshot>& layout);
    static QList<Snapshot> restore(const QJsonArray& layout, const QString& railMode = {},
                                   int primaryWidth = 0, int defaultWidth = 0);

private:
    QList<Column*> columns_;
};

} // namespace pictura
