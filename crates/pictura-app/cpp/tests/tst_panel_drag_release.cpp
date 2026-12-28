#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QPointer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QTabBar>

#include "frame.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"

#include "qt_test_support.h"

using namespace pictura;

// A panel drag ends when the mouse button comes up, even when the release
// reaches another window: on macOS the cursor can outrun the moving float, and
// the drag then stayed live with the float dimmed (#1784).
class PanelDragReleaseTest : public QObject {
    Q_OBJECT

private slots:
    void cancelFlyoutTearOff_data();
    void cancelFlyoutTearOff();
    void flyoutDrop_data();
    void flyoutDrop();
    void releaseElsewhereEndsTheDrag();
    void flyoutEmptyDynamicColumnLeavesNoDanglingGroup();
};

void PanelDragReleaseTest::releaseElsewhereEndsTheDrag()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto window = pictura::test::makeMainWindow();
    window->resize(1400, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));

    PanelColumn* column = window->columnForPanel(QStringLiteral("historyPanel"));
    QVERIFY(column);
    QVERIFY(column->tearOffPanelForTest(QStringLiteral("historyPanel")));
    QCoreApplication::processEvents();
    PanelFloat* floatWindow = nullptr;
    for (PanelFloat* candidate : window->findChildren<PanelFloat*>()) {
        if (candidate->isVisible() && candidate->group()
            && candidate->group()->containsPanel(QStringLiteral("historyPanel"))) {
            floatWindow = candidate;
        }
    }
    QVERIFY(floatWindow);
    QWidget* header = floatWindow->group()->floatHeaderForTest();
    QVERIFY(header && header->isVisible());

    // Drive the header with positions fixed in the frame: the header moves
    // with the float, so header-relative steps would run away.
    const auto at = [&](int step) {
        return header->mapFromGlobal(window->mapToGlobal(QPoint(500 - step * 12, 300)));
    };
    QTest::mousePress(header, Qt::LeftButton, {}, at(0));
    for (int step = 1; step <= 8; ++step) {
        QTest::mouseMove(header, at(step));
        QCoreApplication::processEvents();
    }
    QVERIFY(column->dragActiveForTest());
    QVERIFY(column->dragDimOpacityForTest() < 1.0);

    // Release over the canvas, clear of every column, so the drop keeps the
    // float where it is.
    QPointer<PanelFloat> guard(floatWindow);
    QWidget* elsewhere = window->centralWidget();
    QTest::mouseRelease(elsewhere, Qt::LeftButton, {},
                        elsewhere->mapFromGlobal(window->mapToGlobal(QPoint(404, 300))));
    QTRY_VERIFY(!column->dragActiveForTest());
    QVERIFY(guard && floatWindow->isVisible());
    QCOMPARE(floatWindow->dragOpacityForTest(), 1.0);
}

void PanelDragReleaseTest::flyoutEmptyDynamicColumnLeavesNoDanglingGroup()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto window = pictura::test::makeMainWindow();
    window->resize(1100, 700);
    window->show();
    QCoreApplication::processEvents();

    PanelColumn* primary = window->columnForPanel(QStringLiteral("layersPanel"));
    QVERIFY(primary);
    QVERIFY(window->newColumnDropForTest(QStringLiteral("stylesPanel"),
                                         QStringLiteral("left")));
    QCoreApplication::processEvents();
    PanelColumn* dynamic = window->columnForPanel(QStringLiteral("stylesPanel"));
    QVERIFY(dynamic);
    QVERIFY(dynamic != primary);
    dynamic->setRailMode(true);
    QCoreApplication::processEvents();
    QVERIFY(dynamic->openIconFlyoutForTest(QStringLiteral("stylesPanel")));
    QCoreApplication::processEvents();

    PanelGroup* group = dynamic->groupForPanel(QStringLiteral("stylesPanel"));
    QVERIFY(group);
    QPointer<PanelGroup> guard(group);
    const QPoint target = primary->mapToGlobal(primary->rect().center());
    QVERIFY(dynamic->beginTabDragForTest(QStringLiteral("stylesPanel")));
    dynamic->dragToForTest(target);
    QVERIFY(dynamic->dropForTest(target));
    for (int i = 0; i < 4; ++i) {
        QCoreApplication::processEvents();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);

    QVERIFY(guard.isNull());
    QVERIFY(!primary->groups().contains(group));
    QVERIFY(window->columnForPanel(QStringLiteral("layersPanel")));
}

void PanelDragReleaseTest::cancelFlyoutTearOff_data()
{
    QTest::addColumn<bool>("rail");
    QTest::newRow("column-rail") << true;
    QTest::newRow("compact-group") << false;
}

void PanelDragReleaseTest::cancelFlyoutTearOff()
{
    QFETCH(bool, rail);
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto window = pictura::test::makeMainWindow();
    window->resize(1400, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));

    const QString panel = QStringLiteral("stylesPanel");
    QVERIFY(window->newColumnDropForTest(panel, QStringLiteral("left")));
    QPointer<PanelColumn> column = window->columnForPanel(panel);
    QVERIFY(column);
    QPointer<PanelGroup> source = column->groupForPanel(panel);
    QVERIFY(source);
    QCOMPARE(source->visiblePanels().size(), 1);
    if (rail) {
        column->setRailMode(true);
    } else {
        source->setCollapsedToIcons(true);
    }
    QCoreApplication::processEvents();
    QVERIFY(column->openIconFlyoutForTest(panel));
    QVERIFY(column->iconFlyoutVisibleForTest());
    QCOMPARE(column->iconFlyoutGroupForTest(), source.data());
    QVERIFY(column->beginTabDragForTest(panel));
    column->dragToForTest(window->mapToGlobal(window->rect().center()));
    QVERIFY(!column->iconFlyoutVisibleForTest());
    QCOMPARE(column->floatCountForTest(), 1);

    QTest::keyClick(window.get(), Qt::Key_Escape);
    QVERIFY(column && source);
    QVERIFY(!column->dragActiveForTest());
    QCOMPARE(column->floatCountForTest(), 0);
    QCOMPARE(column->groupForPanel(panel), source.data());
    if (rail) {
        column->setRailMode(false);
    }
    QTRY_VERIFY(source && source->isVisible());
    QCOMPARE(source->isCollapsedToIcons(), !rail);
    QCOMPARE(source->currentPanelName(), panel);
}

void PanelDragReleaseTest::flyoutDrop_data()
{
    QTest::addColumn<bool>("wholeGroup");
    QTest::addColumn<bool>("body");
    QTest::addColumn<bool>("escape");
    QTest::addColumn<bool>("onlyTab");
    QTest::newRow("last-tab") << false << true << false << true;
    QTest::newRow("cancel-last-tab") << false << true << true << true;
    QTest::newRow("last-group") << true << true << false << true;
    QTest::newRow("cancel-last-group") << true << true << true << true;
    QTest::newRow("tab-bar") << false << false << false << false;
    QTest::newRow("tab-body") << false << true << false << false;
    QTest::newRow("group-bar") << true << false << false << false;
    QTest::newRow("group-body") << true << true << false << false;
    QTest::newRow("cancel-tab") << false << true << true << false;
    QTest::newRow("cancel-group") << true << true << true << false;
}

void PanelDragReleaseTest::flyoutDrop()
{
    QFETCH(bool, wholeGroup);
    QFETCH(bool, body);
    QFETCH(bool, escape);
    QFETCH(bool, onlyTab);
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto window = pictura::test::makeMainWindow();
    window->resize(1400, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));

    const QString anchor = QStringLiteral("stylesPanel");
    const QString moved = QStringLiteral("layersPanel");
    QVERIFY(window->newColumnDropForTest(anchor, QStringLiteral("left")));
    if (onlyTab) {
        QCoreApplication::processEvents();
        QVERIFY(window->newColumnDropForTest(moved, QStringLiteral("right")));
    }
    QPointer<PanelColumn> primary = window->columnForPanel(moved);
    PanelColumn* rail = window->columnForPanel(anchor);
    QVERIFY(primary && rail && primary != rail);
    rail->setRailMode(true);
    QCoreApplication::processEvents();
    QVERIFY(rail->openIconFlyoutForTest(anchor));
    QCoreApplication::processEvents();
    PanelGroup* dest = rail->iconFlyoutGroupForTest();
    QPointer<PanelGroup> source = primary->groupForPanel(moved);
    QVERIFY(dest && source && dest->tabBar());
    QVERIFY(source->setCurrentPanel(moved));
    const auto original = source->panels();
    const auto before = dest->panels();
    QCOMPARE(original.size() == 1, onlyTab);
    if (escape && !onlyTab && !wholeGroup) {
        const auto visible = source->visiblePanels();
        QVERIFY(visible.size() > 1);
        const QString other = visible.first()->objectName() == moved
            ? visible.last()->objectName() : visible.first()->objectName();
        QVERIFY(source->setCurrentPanel(other));
    }
    const auto selected = source->currentPanelName();
    QPointer<QWidget> popup = rail->iconFlyoutForTest();
    const int offset = rail->iconFlyoutGeometryForTest().left()
        - rail->stripEntryPointForTest(anchor, 0).x();
    QWidget* tab = original.at(source->indexOfPanel(moved));
    QTabBar* bar = dest->tabBar();
    const QPoint start = bar->tabRect(dest->indexOfPanel(anchor)).topLeft() + QPoint(2, 2);
    const QPoint target = body ? dest->mapToGlobal(dest->rect().center())
                               : bar->mapToGlobal(start);
    const QPoint outside = window->mapToGlobal(QPoint(window->width() / 2, 400));
    QTabBar* sourceBar = source->tabBar();
    const bool mouseDrag = !wholeGroup && !body;
    if (mouseDrag) {
        QVERIFY(sourceBar && sourceBar->isVisible());
        QTest::mousePress(sourceBar, Qt::LeftButton, {},
                          sourceBar->tabRect(source->indexOfPanel(moved)).center());
        QTest::mouseMove(sourceBar, sourceBar->mapFromGlobal(target));
        QVERIFY(primary->dragActiveForTest());
    } else {
        QVERIFY(wholeGroup ? primary->beginGroupDragForTest(moved)
                           : primary->beginTabDragForTest(moved));
        if (body) {
            primary->dragToForTest(outside);
        }
        primary->dragToForTest(target);
    }
    auto* marker = rail->iconFlyoutForTest()->findChild<QWidget*>(
        QStringLiteral("panelFloatDropIndicator"));
    QVERIFY(marker && marker->isVisible());
    if (escape) {
        QTest::keyClick(window.get(), Qt::Key_Escape);
        QVERIFY(!primary->dragActiveForTest());
        QVERIFY(!primary->dropForTest(target));
        QVERIFY(source);
        QCOMPARE(source->panels(), original);
        QCOMPARE(source->currentPanelName(), selected);
        QCOMPARE(dest->currentPanelName(), anchor);
        QCOMPARE(dest->panels(), before);
    } else {
        if (mouseDrag) {
            QTest::mouseRelease(sourceBar, Qt::LeftButton, {}, sourceBar->mapFromGlobal(target));
            QTRY_VERIFY(!primary->dragActiveForTest());
        } else {
            QVERIFY(primary->dropForTest(target));
        }
        const auto payload = wholeGroup ? original : QList<QWidget*>{tab};
        QCOMPARE(dest->panels(), body ? before + payload : payload + before);
        QCOMPARE(dest->currentPanelName(), moved);
        if (wholeGroup || onlyTab) {
            QVERIFY(!primary->groups().contains(source.data()));
        } else {
            QVERIFY(source);
            QVERIFY(!source->containsPanel(moved));
        }
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
    QVERIFY(popup && popup == rail->iconFlyoutForTest());
    QCOMPARE(dest->parentWidget(), popup.data());
    QVERIFY(!marker->isVisible());
    const QString active = escape ? anchor : moved;
    QTRY_COMPARE(rail->iconFlyoutGeometryForTest().left()
                     - rail->stripEntryPointForTest(active, 0).x(), offset);
    QCOMPARE(window->columnForPanel(moved), escape ? primary.data() : rail);
    QCOMPARE(primary.isNull(), onlyTab && !escape);
    QCOMPARE(source.isNull(), !escape && (onlyTab || wholeGroup));
    QVERIFY(rail->iconFlyoutVisibleForTest());
    QCOMPARE(rail->iconFlyoutGroupForTest(), dest);
    if (primary) {
        QCOMPARE(primary->floatCountForTest(), 0);
    }
    if (!escape && !wholeGroup) {
        QVERIFY(rail->beginTabDragForTest(moved));
        QVERIFY(rail->dropForTest(outside));
        QCOMPARE(rail->floatCountForTest(), 1);
        QVERIFY(rail->floatForTest(0)->group()->containsPanel(moved));
        QCOMPARE(dest->panels(), before);
    }
}

PICTURA_QT_TEST_MAIN(PanelDragReleaseTest)
#include "tst_panel_drag_release.moc"
