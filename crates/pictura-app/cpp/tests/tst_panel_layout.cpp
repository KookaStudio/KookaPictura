#include "../panels/panel_layout_model.h"

#include <QtTest/QTest>

using Model = pictura::PanelLayoutModel;
using pictura::PanelSide;

class PanelLayoutTest : public QObject {
    Q_OBJECT
private slots:
    void dropPrecedence();
    void tabDrops();
    void stripTargets();
    void floatingGroups();
    void adoptColumn();
    void dividerWidths();
    void iconicWidth();
    void roundTrip();
    void legacyColumns();
};

void PanelLayoutTest::dropPrecedence()
{
    const QRect workspace(50, 20, 800, 600);
    const QRect column(70, 20, 180, 600);
    const QPoint left(65, 50);
    Model::Hits hits{true, true, true, Model::workspaceEdge(workspace, left),
                     Model::columnEdge(column, left), true};
    QCOMPARE(hits.preferred(), Model::Surface::Float);
    hits.overlay = false;
    QCOMPARE(hits.preferred(), Model::Surface::Rail);
    hits.rail = false;
    QCOMPARE(hits.preferred(), Model::Surface::Footer);
    hits.footer = false;
    QCOMPARE(hits.preferred(), Model::Surface::WorkspaceEdge);
    hits.workspaceEdge = Model::workspaceEdge(workspace, {78, 50});
    QCOMPARE(hits.preferred(), Model::Surface::ColumnEdge);
    hits.columnEdge = Model::columnEdge(column, {65, 19});
    QCOMPARE(hits.preferred(), Model::Surface::Tools);
    hits.tools = false;
    QCOMPARE(hits.preferred(), Model::Surface::Local);
    QCOMPARE(Model::columnEdge(column, {275, 50}), 1);
    QCOMPARE(Model::columnEdge(column, {276, 50}), -1);
    QCOMPARE(Model::workspaceEdge(workspace, {823, 50}), 1);
}

void PanelLayoutTest::tabDrops()
{
    Model::Group a, b;
    a.insertTab("a", 0);
    a.insertTab("b", 1);
    a.insertTab("c", 2);
    a.showTab("c", false);
    const QRect bounds(0, 0, 80, 200);
    const QList<Model::DockRow> rows{{QRect(0, 0, 80, 70), QRect(0, 0, 72, 18), 3, 3},
                                     {QRect(0, 75, 80, 125), QRect(0, 75, 72, 18), 0, 0}};
    const auto tab = Model::hitColumn(rows, bounds, {20, 5}, true, 0);
    QCOMPARE(Model::hitColumn(rows, bounds, {79, 5}, true, 0).boundary, 0);
    QCOMPARE(Model::hitColumn(rows, bounds, {20, 73}, true, 0).boundary, 1);
    QCOMPARE(Model::hitColumn(rows, bounds, {20, 199}, true, 0).boundary, 2);
    QVERIFY(Model::hitColumn(rows, bounds, {105, 85}, true, 0).outside);
    QCOMPARE(tab.kind, Model::DropKind::Reorder);
    const int from = a.takeTab("a");
    a.insertTab("a", tab.insertionIndex(from));
    QCOMPARE(a.order, QStringList({"b", "c", "a"}));
    QVERIFY(!a.visible.contains("c"));
    const auto body = Model::hitGroup(1, -1, 0, false, false, true, true);
    QCOMPARE(body.kind, Model::DropKind::IntoGroup);
    a.takeTab("b");
    b.insertTab("b", body.tabIndex);
    QCOMPARE(b.order, QStringList({"b"}));
    QCOMPARE(a.order, QStringList({"c", "a"}));
    const auto split = Model::hitGroup(1, -1, 1, true, false, true, true);
    QCOMPARE(split.kind, Model::DropKind::BelowGroup);
    QCOMPARE(split.boundary, 2);
    QCOMPARE(split.groupIndex(0, 3), 1);
    QCOMPARE(split.groupIndex(-1, 3), 2);
    QCOMPARE(tab.groupIndex(0, 3), 0);
    a.reorder({"a", "missing", "a"});
    QCOMPARE(a.order, QStringList({"a", "c"}));
}

void PanelLayoutTest::stripTargets()
{
    const QList<Model::StripRow> rows{
        {QRect(0, 0, 80, 60), QRect(0, 0, 80, 10), {}, 3},
        {QRect(0, 61, 80, 60), {}, QRect(0, 60, 80, 0), 1}};
    const QList<Model::Icon> icons{{QRect(0, 10, 30, 40), 0, 1},
                                   {QRect(0, 70, 30, 40), 1, 0}};
    QCOMPARE(Model::hitStrip(icons, rows, {5, 15}, true).tabIndex, 1);
    QCOMPARE(Model::hitStrip(icons, rows, {5, 42}, true).tabIndex, 3);
    QCOMPARE(Model::hitStrip(icons, rows, {5, 42}, false).boundary, 1);
    QCOMPARE(Model::hitStrip(icons, rows, {5, 60}, true).boundary, 1);
    QCOMPARE(Model::hitStrip(icons, rows, {5, 2}, true).boundary, 0);
    QCOMPARE(Model::hitStrip(icons, rows, {5, 150}, true).boundary, 2);
}

void PanelLayoutTest::floatingGroups()
{
    Model::Column c;
    Model::Group a, b;
    a.insertTab("layers", 0);
    a.insertTab("channels", 1);
    a.showTab("channels", false);
    c.dock(&a, 0);
    c.dock(&b, 1);
    c.tearOff(&a, QRect(10, 20, 200, 300));
    QCOMPARE(c.docked.size(), 1);
    QCOMPARE(c.floated.first(), &a);
    QCOMPARE(a.floatGeometry.x(), 10);
    const auto detached = c.snapshot();
    c.dock(&a, 1);
    QVERIFY(detached.groups.last().detached);
    QCOMPARE(detached.groups.last().floatGeometry, QRect(10, 20, 200, 300));
    QVERIFY(c.floated.isEmpty());
    QCOMPARE(c.docked.last(), &a);
    QVERIFY(!a.floatGeometry.isValid());
    QCOMPARE(a.order, QStringList({"layers", "channels"}));
    QVERIFY(!a.visible.contains("channels"));
}

void PanelLayoutTest::adoptColumn()
{
    Model model;
    Model::Column first, edge;
    Model::Group a;
    first.dock(&a, 0);
    model.insert(0, &first, PanelSide::Right);
    QCOMPARE(Model::newColumn(0), Model::DropKind::NewColumnLeft);
    QCOMPARE(Model::newColumn(1), Model::DropKind::NewColumnRight);
    model.insert(Model::edgeIndex(PanelSide::Left, false, -1, 1), &edge, PanelSide::Left);
    QCOMPARE(model.columns().first(), &edge);
    QCOMPARE(edge.logicalSide, PanelSide::Left);
    QCOMPARE(Model::edgeIndex(PanelSide::Left, true, 0, 2), 1);
    first.detach(&a);
    edge.dock(&a, 0);
    model.remove(&first);
    QCOMPARE(model.columns().size(), 1);
    QCOMPARE(model.snapshot().first().groups.size(), 1);
}

void PanelLayoutTest::dividerWidths()
{
    const QList<int> start{600, 280, 42, 320};
    QCOMPARE(Model::resizeDock(start, 0, 3, 80, 280, 400, 160), QList<int>({520, 280, 42, 400}));
    QCOMPARE(Model::resizeDock(start, 0, 2, 48, 40, 400, 160), QList<int>({552, 280, 90, 320}));
    QCOMPARE(Model::resizeDock(start, 0, 1, 100, 280, 400, 160), QList<int>({500, 380, 42, 320}));
    QCOMPARE(Model::resizeDock(start, 0, 2, -90, 40, 400, 160), QList<int>({602, 280, 40, 320}));
    QCOMPARE(Model::resizeDock(start, 0, 3, 200, 280, 400, 160), QList<int>({520, 280, 42, 400}));
    QCOMPARE(Model::resizeDock({320, 42, 280, 180}, 3, 0, 80, 280, 400, 160),
             QList<int>({340, 42, 280, 160}));
}

void PanelLayoutTest::iconicWidth()
{
    Model::Column c;
    c.toggleRail(true, 312);
    QVERIFY(c.iconic);
    c.toggleRail(true, 36);
    c.toggleRail(false, 40);
    QVERIFY(!c.iconic);
    QCOMPARE(c.normalWidth, 312);
}

void PanelLayoutTest::roundTrip()
{
    Model model;
    Model::Column c;
    Model::Group g;
    model.insert(0, &c, PanelSide::Left);
    c.toggleRail(true, 320);
    g.groupName = "layers";
    g.insertTab("a", 0);
    g.insertTab("b", 1);
    g.showTab("a", false);
    g.minimized = true;
    QVERIFY(g.collapse(true));
    QVERIFY(!g.minimized);
    g.placement.closedTogether << "a";
    c.tearOff(&g, QRect(-5, 6, 250, 300));
    const QJsonArray saved = Model::save(model.snapshot());
    const QJsonObject entry = saved.first().toObject();
    QCOMPARE(entry.value("railMode").toString(), QString("iconic"));
    QCOMPARE(entry.value("width").toInt(), 320);
    const auto restored = Model::restore(saved);
    QCOMPARE(restored.size(), 1);
    const auto group = restored.first().groups.first();
    QCOMPARE(group.order, g.order);
    QCOMPARE(group.visible, g.visible);
    QCOMPARE(group.floatGeometry, g.floatGeometry);
    QVERIFY(group.collapsed);
    QCOMPARE(group.placement.closedTogether, g.placement.closedTogether);
    QCOMPARE(Model::save(restored), saved);
}

void PanelLayoutTest::legacyColumns()
{
    const QJsonArray layout{
        QJsonObject{{"order", 4}, {"side", "right"}, {"railMode", "normal"}},
        QJsonObject{{"order", 1}, {"side", "left"}, {"width", 270}},
        QJsonObject{{"order", 0}, {"side", "right"}, {"tools", true}, {"floating", true},
                    {"floatGeometry", QJsonArray{-17, 25, 50, 400}}},
        QJsonObject{{"order", 2}, {"side", "bottom"}},
        QJsonObject{{"order", 3}, {"side", "right"}}};
    const auto entries = Model::restore(layout, "iconic", 330, 300);
    QCOMPARE(entries.size(), 5);
    QVERIFY(entries[0].tools && entries[0].detached && !entries[0].iconic);
    QCOMPARE(entries[0].floatGeometry, QRect(-17, 25, 50, 400));
    QCOMPARE(entries[1].normalWidth, 270);
    QVERIFY(entries[2].footer);
    QCOMPARE(entries[3].normalWidth, 330);
    QVERIFY(entries[3].iconic);
    QCOMPARE(entries[4].normalWidth, 300);
    QVERIFY(!entries[4].iconic);
    const auto saved = Model::save(entries);
    QVERIFY(!saved.at(2).toObject().contains("width"));
    QCOMPARE(Model::save(Model::restore(saved)), saved);
}

QTEST_APPLESS_MAIN(PanelLayoutTest)
#include "tst_panel_layout.moc"
