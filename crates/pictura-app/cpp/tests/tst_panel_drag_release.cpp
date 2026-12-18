#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QPointer>
#include <QtWidgets/QApplication>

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

PICTURA_QT_TEST_MAIN(PanelDragReleaseTest)
#include "tst_panel_drag_release.moc"
