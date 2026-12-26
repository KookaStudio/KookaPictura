#include <QtTest/QtTest>
#include <QtGui/QMouseEvent>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>

#include "frame.h"
#include "icons.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "qt_test_support.h"

using namespace pictura;

namespace {

void dragAt(QWidget* flyout, QPoint pos, QPoint delta, Qt::CursorShape shape)
{
    auto* grip = flyout->childAt(pos);
    QVERIFY(grip);
    QVERIFY(grip->cursor() == pictura::cursor(shape));
    const QPoint start = flyout->mapToGlobal(pos);
    const auto send = [grip](QEvent::Type type, QPoint global, Qt::MouseButton button,
                             Qt::MouseButtons buttons) {
        QMouseEvent event(type, QPointF(grip->mapFromGlobal(global)), QPointF(global),
                          button, buttons, Qt::NoModifier);
        QApplication::sendEvent(grip, &event);
    };
    send(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    send(QEvent::MouseMove, start + delta / 2, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseMove, start + delta, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, start + delta, Qt::LeftButton, Qt::NoButton);
}

} // namespace

class FlyoutResizeTest : public QObject {
    Q_OBJECT
private slots:
    void init() { PanelFloat::setForceChildOverlayForTest(true); }
    void cleanup() { PanelFloat::setForceChildOverlayForTest(false); }
    void edgeDrags();
    void cornerDrags_data();
    void cornerDrags();
    void floatingRowBounds_data();
    void floatingRowBounds();
};

void FlyoutResizeTest::edgeDrags()
{
    test::ScopedStateHome home;
    QVERIFY(home.isValid());
    auto window = test::makeMainWindow();
    window->resize(1200, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    auto* column = window->restoreLegacyDefaultForTest();
    QVERIFY(column);
    column->setRailMode(true);
    QTRY_VERIFY(column->iconStripVisibleForTest());
    QVERIFY(column->openIconFlyoutForTest("colorPanel"));
    auto* group = column->iconFlyoutGroupForTest();
    QVERIFY(group);
    auto* flyout = group->parentWidget();
    QTRY_VERIFY(flyout->isVisible());
    QCoreApplication::processEvents();
    const QRect before = flyout->geometry();
    const QPoint bottom(flyout->width() / 2, flyout->height() - 2);
    QVERIFY(!group->geometry().contains(bottom));
    auto* grip = flyout->childAt(bottom);
    QVERIFY(grip);
    QVERIFY(grip->cursor() == pictura::cursor(Qt::SizeVerCursor));
    // Dispatch through the host so Qt has to keep delivering moves after
    // the pointer leaves the grip and the original flyout rectangle.
    auto* host = window->windowHandle();
    QVERIFY(host);
    const QPoint start = flyout->mapTo(window.get(), bottom);
    QTest::mousePress(host, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(host, start + QPoint(15, 20));
    QTest::mouseMove(host, start + QPoint(35, 40));
    QTest::mouseRelease(host, Qt::LeftButton, Qt::NoModifier, start + QPoint(35, 40));
    QCOMPARE(flyout->geometry(), before.adjusted(0, 0, 0, 40));
    dragAt(flyout, {1, flyout->height() / 2}, {-30, 55}, Qt::SizeHorCursor);
    QCOMPARE(flyout->geometry(), before.adjusted(-30, 0, 0, 40));
    QVERIFY(column->triggerFlyoutCloseForTest());
    QVERIFY(column->openIconFlyoutForTest("colorPanel"));
    QTRY_COMPARE(flyout->size(), before.size());
    QCOMPARE(flyout->childAt(bottom), grip);
    QVERIFY(group->geometry().bottom() < grip->geometry().top());
}

void FlyoutResizeTest::cornerDrags_data()
{
    QTest::addColumn<bool>("leftRail");
    QTest::newRow("bottom-left") << false;
    QTest::newRow("bottom-right") << true;
}

void FlyoutResizeTest::cornerDrags()
{
    QFETCH(bool, leftRail);
    test::ScopedStateHome home;
    QVERIFY(home.isValid());
    auto window = test::makeMainWindow();
    window->resize(1200, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    QVERIFY(window->restoreLegacyDefaultForTest());
    if (leftRail) {
        QVERIFY(window->newColumnDropForTest("stylesPanel", "left"));
    }
    const QString name = leftRail ? "stylesPanel" : "colorPanel";
    auto* column = window->columnForPanel(name);
    QVERIFY(column);
    column->setRailMode(true);
    QTRY_VERIFY(column->iconStripVisibleForTest());
    QVERIFY(column->openIconFlyoutForTest(name));
    auto* group = column->iconFlyoutGroupForTest();
    QVERIFY(group);
    auto* flyout = group->parentWidget();
    QTRY_VERIFY(flyout->isVisible());
    const QRect before = flyout->geometry();
    if (leftRail) {
        dragAt(flyout, flyout->rect().bottomRight(), {32, 45}, Qt::SizeFDiagCursor);
        QCOMPARE(flyout->geometry(), before.adjusted(0, 0, 32, 45));
    } else {
        dragAt(flyout, flyout->rect().bottomLeft(), {-32, 45}, Qt::SizeBDiagCursor);
        QCOMPARE(flyout->geometry(), before.adjusted(-32, 0, 0, 45));
    }
}

void FlyoutResizeTest::floatingRowBounds_data()
{
    QTest::addColumn<bool>("child");
    QTest::newRow("platform") << false;
    QTest::newRow("child") << true;
}

void FlyoutResizeTest::floatingRowBounds()
{
    QFETCH(bool, child);
    PanelFloat::setForceChildOverlayForTest(child);
    test::ScopedStateHome home;
    QVERIFY(home.isValid());
    auto window = test::makeMainWindow();
    window->resize(1100, 700);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    auto* column = window->restoreLegacyDefaultForTest();
    QVERIFY(column);
    QVERIFY(column->tearOffPanelForTest("colorPanel"));
    auto* overlay = column->floatForTest(0);
    QVERIFY(overlay);
    auto* group = overlay->group();
    QVERIFY(group);
    group->setCollapsedToIconsForTest(true);
    QVERIFY(column->openIconFlyoutForTest("colorPanel"));
    auto* flyout = group->parentWidget();
    QTRY_VERIFY(flyout->isVisible());
    const QRect bounds = flyout->isWindow() ? flyout->screen()->availableGeometry()
                                            : flyout->parentWidget()->rect();
    const QPoint anchor = flyout->geometry().topRight();
    dragAt(flyout, flyout->rect().bottomLeft(), {-10000, 10000}, Qt::SizeBDiagCursor);
    QCOMPARE(flyout->geometry().topRight(), anchor);
    QCOMPARE(flyout->geometry().bottomLeft(), bounds.bottomLeft());
    dragAt(flyout, flyout->rect().bottomLeft(), {10000, -10000}, Qt::SizeBDiagCursor);
    QCOMPARE(flyout->geometry().topRight(), anchor);
    QCOMPARE(flyout->width(), flyout->minimumWidth());
    QCOMPARE(flyout->height(), qMax(flyout->minimumHeight(), flyout->minimumSizeHint().height()));
    QVERIFY(flyout->height() > PanelFlyout::kBottomGripHeight);
    QVERIFY(column->triggerFlyoutCloseForTest());
    QTRY_VERIFY(overlay->isVisible());
    QCOMPARE(overlay->group(), group);
    QVERIFY(group->isCollapsedToIcons());
}

PICTURA_QT_TEST_MAIN(FlyoutResizeTest)
#include "tst_flyout_resize.moc"
