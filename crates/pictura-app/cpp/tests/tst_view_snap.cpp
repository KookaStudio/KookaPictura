// View > Snap and Snap To (#305): the snap targets a canvas offers and the
// commands that choose them. The tools that snap are in tst_view_snap_tools.

#include <QtTest/QtTest>

#include "commands.h"
#include "selftest_paint_fixture.h"
#include "session.h"
#include "snap.h"

#include <QtGui/QAction>
#include <QtGui/QImage>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

QImage seed()
{
    QImage image(200, 160, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

QAction* action(pictura::PicturaMainWindow& frame, const char* id)
{
    frame.registry()->refresh();
    return frame.registry()->action(QString::fromLatin1(id));
}

const char* const kTargets[] = {
    pictura::command_ids::ViewSnapToGuides, pictura::command_ids::ViewSnapToGrid,
    pictura::command_ids::ViewSnapToLayers, pictura::command_ids::ViewSnapToSlices,
    pictura::command_ids::ViewSnapToDocumentBounds,
};

// A canvas at 100% with nothing shown but what the test adds.
void plainCanvas(Fixture& f, double zoom = 1.0)
{
    f.canvas->setZoom(zoom, f.canvas->rect().center());
    f.canvas->setGuides({});
    f.canvas->setGuidesVisible(true);
    f.canvas->setGrid(false, Qt::gray, 0, 0, 0, 1);
    f.canvas->setSliceOverlay({});
}

QPointF snap(Fixture& f, const QPointF& p, const pictura::SnapSettings& settings = {})
{
    return pictura::collectSnapTargets(settings, *f.canvas, f.view).snapPoint(p);
}

} // namespace

class ViewSnapTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cs6Defaults();
    void allAndNone();
    void statePersists();
    void disabledWithoutDocument();
    void pointSnapsToGuide();
    void gridSubdivisions();
    void hiddenTargetIgnored();
    void snapOffIgnored();
    void zoomDistance();
    void tieOrder();
    void layerAndDocumentBounds();
    void boxOffsetNearestEdge();
    void typeBoxesNearestWins();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ViewSnapTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void ViewSnapTest::cs6Defaults()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_defaults"));
    QVERIFY(f.ok());
    QAction* snapAction = action(*window_, pictura::command_ids::ViewSnap);
    QVERIFY(snapAction && snapAction->isCheckable() && snapAction->isChecked());
    QVERIFY(snapAction->isEnabled());
    for (const char* id : kTargets) {
        QAction* target = action(*window_, id);
        QVERIFY2(target && target->isCheckable() && target->isChecked(), id);
    }
    const QKeySequence key(QStringLiteral("Shift+Ctrl+;"));
    QCOMPARE(snapAction->shortcut(), key);
    for (QAction* other : window_->findChildren<QAction*>()) {
        if (other != snapAction && other->shortcut() == key) {
            QFAIL(qPrintable(QStringLiteral("%1 also has Shift+Ctrl+;").arg(other->text())));
        }
    }
    QCOMPARE(f.tools->snapSettings(), pictura::SnapSettings{});
}

void ViewSnapTest::allAndNone()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_all_none"));
    QVERIFY(f.ok());
    action(*window_, pictura::command_ids::ViewSnapToNone)->trigger();
    for (const char* id : kTargets) {
        QVERIFY2(!action(*window_, id)->isChecked(), id);
    }
    QVERIFY(action(*window_, pictura::command_ids::ViewSnap)->isChecked());
    QVERIFY(!f.tools->snapSettings().grid);

    action(*window_, pictura::command_ids::ViewSnapToGrid)->trigger();
    for (const char* id : kTargets) {
        const bool grid = id == pictura::command_ids::ViewSnapToGrid;
        QCOMPARE(action(*window_, id)->isChecked(), grid);
    }

    action(*window_, pictura::command_ids::ViewSnapToAll)->trigger();
    for (const char* id : kTargets) {
        QVERIFY2(action(*window_, id)->isChecked(), id);
    }
    QVERIFY(action(*window_, pictura::command_ids::ViewSnap)->isChecked());
    QCOMPARE(f.tools->snapSettings(), pictura::SnapSettings{});
}

void ViewSnapTest::statePersists()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_persist"));
    QVERIFY(f.ok());
    action(*window_, pictura::command_ids::ViewSnap)->trigger();
    action(*window_, pictura::command_ids::ViewSnapToSlices)->trigger();
    QVERIFY(!f.tools->snapSettings().enabled);
    window_->saveSession();
    const pictura::SessionState stored = pictura::loadSession();
    QVERIFY(!stored.snap);
    QVERIFY(!stored.snapToSlices);
    QVERIFY(stored.snapToGuides && stored.snapToGrid && stored.snapToLayers
            && stored.snapToDocumentBounds);

    action(*window_, pictura::command_ids::ViewSnap)->trigger();
    action(*window_, pictura::command_ids::ViewSnapToSlices)->trigger();
    window_->saveSession();
    QVERIFY(pictura::loadSession().snap);
}

void ViewSnapTest::disabledWithoutDocument()
{
    QCOMPARE(window_->documentCount(), 0);
    QVERIFY(!action(*window_, pictura::command_ids::ViewSnap)->isEnabled());
    for (const char* id : kTargets) {
        QVERIFY2(!action(*window_, id)->isEnabled(), id);
    }
    QVERIFY(!action(*window_, pictura::command_ids::ViewSnapToAll)->isEnabled());
    QVERIFY(!action(*window_, pictura::command_ids::ViewSnapToNone)->isEnabled());
}

void ViewSnapTest::pointSnapsToGuide()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_guide"));
    QVERIFY(f.ok());
    plainCanvas(f);
    f.canvas->setGuides({{true, 40.0}});
    QCOMPARE(snap(f, {36, 10}), QPointF(40, 10));
}

void ViewSnapTest::gridSubdivisions()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_grid"));
    QVERIFY(f.ok());
    plainCanvas(f);
    f.canvas->setGrid(true, Qt::gray, 0, 40, 40, 4);
    QCOMPARE(snap(f, {21, 29}), QPointF(20, 30));
}

void ViewSnapTest::hiddenTargetIgnored()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_hidden"));
    QVERIFY(f.ok());
    plainCanvas(f);
    f.canvas->setGrid(false, Qt::gray, 0, 40, 40, 4);
    QCOMPARE(snap(f, {21, 29}), QPointF(21, 29));
    f.canvas->setGuides({{true, 24.0}});
    f.canvas->setGuidesVisible(false);
    QCOMPARE(snap(f, {21, 29}), QPointF(21, 29));
}

void ViewSnapTest::snapOffIgnored()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_off"));
    QVERIFY(f.ok());
    plainCanvas(f);
    f.canvas->setGuides({{true, 40.0}});
    pictura::SnapSettings off;
    off.enabled = false;
    QCOMPARE(snap(f, {38, 10}, off), QPointF(38, 10));
    QVERIFY(pictura::collectSnapTargets(off, *f.canvas, f.view).empty());
}

void ViewSnapTest::zoomDistance()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_zoom"));
    QVERIFY(f.ok());
    plainCanvas(f, 2.0);
    f.canvas->setGuides({{true, 40.0}});
    QCOMPARE(snap(f, {37, 80}), QPointF(40, 80));
    QCOMPARE(snap(f, {35, 80}), QPointF(35, 80));
}

void ViewSnapTest::tieOrder()
{
    pictura::SnapTargets targets;
    targets.xs = {{44.0, pictura::SnapKind::Document}, {40.0, pictura::SnapKind::Guide}};
    QCOMPARE(targets.snapPoint({42, 100}).x(), 40.0);
    targets.xs = {{40.0, pictura::SnapKind::Guide}, {44.0, pictura::SnapKind::Document}};
    QCOMPARE(targets.snapPoint({42, 100}).x(), 40.0);
}

void ViewSnapTest::layerAndDocumentBounds()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_snap_layers"));
    QVERIFY(f.ok());
    plainCanvas(f);
    f.view->select_rect(50, 60, 40, 40, QStringLiteral("new"), 0.0);
    QVERIFY(!f.view->layer_via_copy(QStringLiteral("0")).isEmpty());
    f.view->deselect();
    QCOMPARE(snap(f, {53, 80}).x(), 50.0);
    QCOMPARE(snap(f, {87, 80}).x(), 90.0);
    QCOMPARE(snap(f, {196, 80}).x(), 200.0);
    pictura::SnapSettings noLayers;
    noLayers.layers = false;
    QCOMPARE(snap(f, {53, 80}, noLayers).x(), 53.0);
}

void ViewSnapTest::boxOffsetNearestEdge()
{
    pictura::SnapTargets targets;
    targets.xs = {{64.0, pictura::SnapKind::Guide}};
    QCOMPARE(targets.snapOffset(QRectF(10, 0, 30, 10), {25, 0}), QPointF(24, 0));
    // A point is a zero-size box.
    QCOMPARE(targets.snapOffset(QRectF(60, 5, 0, 0), {1, 0}), QPointF(4, 0));
}

void ViewSnapTest::typeBoxesNearestWins()
{
    pictura::SnapTargets targets;
    targets.xs = {{50.0, pictura::SnapKind::Guide}, {103.0, pictura::SnapKind::Guide}};
    const QRectF ink(47, 10, 20, 10);
    const auto snap = [&targets, &ink](const QRectF& dashed) {
        return pictura::snapTypeBoxes(ink, dashed, {}, QSizeF(200, 200), 1.0, 8.0, false, targets)
            .snap;
    };
    // Ink left 47 -> 50 is +3; dashed right 102 -> 103 is +1: the dashed box wins.
    QCOMPARE(snap(QRectF(40, 0, 62, 40)), QPointF(1, 0));
    // Dashed right 106 -> 103 is -3, a tie: the ink box wins.
    QCOMPARE(snap(QRectF(40, 0, 66, 40)), QPointF(3, 0));
    // A dashed box with no area takes no part.
    QCOMPARE(snap(QRectF()), QPointF(3, 0));
    QCOMPARE(snap(QRectF(101, 0, 0, 40)), QPointF(3, 0));
}

PICTURA_QT_TEST_MAIN(ViewSnapTest)
#include "tst_view_snap.moc"
