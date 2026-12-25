// Alt-drag duplicates a layer (#312): an Alt drop of a Layers panel row copies
// it to the drop position, and an Alt Move drag copies every selected layer.
// The originals never move.

#include <QtTest/QtTest>

#include "api/layers_api.h"
#include "api/paint_bridge.h"
#include "api/transform_api.h"

#include "frame.h"
#include "image_view.h"
#include "panels/layers_panel_test_access.h"
#include "tools.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QStringList>

#include <memory>

#include "qt_test_support.h"

class AltDragDuplicateTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void altDropCopiesTheRow();
    void altDropIntoGroupCopies();
    void plainDropStillMoves();
    void altDragDuplicatesTheSelection();
    void altDragLeavesLinkedLayersInPlace();
    void plainDragStillMoves();

private:
    QString name(const QString& path) const
    {
        return pictura::layers_api::rowForPath(*view_, path).name;
    }
    // The layer's ink box as "left top right bottom".
    QString ink(const QString& path) const
    {
        const auto r = pictura::transform_api::contentRect(*view_, path);
        return QStringLiteral("%1 %2 %3 %4").arg(r.left).arg(r.top).arg(r.right).arg(r.bottom);
    }
    void square(const QString& path, const QPoint& at);
    // Drag the selected layers by (10, 5) with the Move tool.
    void drag(Qt::KeyboardModifiers modifiers);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::LayersPanel* panel_ = nullptr;
};

void AltDragDuplicateTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

// Three layers, bottom first: A (0) at (4, 4), B (1) at (20, 20), C (2) at
// (40, 40), each a 10 px square on a 64 x 64 canvas.
void AltDragDuplicateTest::init()
{
    QVERIFY(window_->newDocument(QStringLiteral("AltDrag"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("transparent")));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view_ && panel_);
    QCOMPARE(view_->add_layer_in(QStringLiteral("0")), QStringLiteral("1"));
    QCOMPARE(view_->add_layer_in(QStringLiteral("1")), QStringLiteral("2"));
    square(QStringLiteral("0"), QPoint(4, 4));
    square(QStringLiteral("1"), QPoint(20, 20));
    square(QStringLiteral("2"), QPoint(40, 40));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("0"), QStringLiteral("A")));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("1"), QStringLiteral("B")));
    QVERIFY(view_->set_layer_name_path(QStringLiteral("2"), QStringLiteral("C")));
    panel_->refresh();
    QCoreApplication::processEvents();
}

void AltDragDuplicateTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
    panel_ = nullptr;
}

void AltDragDuplicateTest::square(const QString& path, const QPoint& at)
{
    view_->set_active_layer(path);
    QVERIFY(view_->select_rect(at.x(), at.y(), 10, 10, QStringLiteral("new"), 0.0));
    pictura::edit_fill(*view_, 0xFF202020u, -1, QStringLiteral("normal"), 100, false);
    view_->deselect();
}

void AltDragDuplicateTest::drag(Qt::KeyboardModifiers modifiers)
{
    window_->setActiveTool(pictura::ToolId::Move);
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    // The controls box would take a press near a handle.
    auto* move = tools->optionsFor<pictura::MoveGroup>(pictura::ToolId::Move);
    pictura::MoveOptions options = move->get();
    options.showTransformControls = false;
    move->set(options);
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    canvas->setSmartGuidesEnabled(false);
    canvas->mousePressed(QPointF(8, 8), Qt::LeftButton, int(modifiers));
    canvas->mouseMoved(QPointF(18, 13));
    canvas->mouseReleased(QPointF(18, 13));
    QCoreApplication::processEvents();
}

void AltDragDuplicateTest::altDropCopiesTheRow()
{
    const int history = view_->history_count();
    QVERIFY(layersTest(*panel_).dropAtForTest(QStringLiteral("0"), QStringLiteral("2"), true,
                                  Qt::AltModifier));
    QCoreApplication::processEvents();
    QCOMPARE(view_->layer_count(), 4);
    QCOMPARE(name(QStringLiteral("0")), QStringLiteral("A"));
    QCOMPARE(name(QStringLiteral("3")), QStringLiteral("A copy"));
    QCOMPARE(view_->active_layer_path(), QStringLiteral("3"));
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(history), QStringLiteral("Duplicate Layer"));
    QVERIFY(view_->undo());
    QCOMPARE(view_->layer_count(), 3);
    QCOMPARE(name(QStringLiteral("0")), QStringLiteral("A"));
}

void AltDragDuplicateTest::altDropIntoGroupCopies()
{
    const QString group = view_->add_group_in(QStringLiteral("2"));
    QCOMPARE(group, QStringLiteral("3"));
    panel_->refresh();
    QCoreApplication::processEvents();
    QVERIFY(layersTest(*panel_).dropIntoForTest(QStringLiteral("0"), group, Qt::AltModifier));
    QCoreApplication::processEvents();
    QCOMPARE(view_->layer_count(), 4);
    QCOMPARE(name(QStringLiteral("0")), QStringLiteral("A"));
    QCOMPARE(name(QStringLiteral("3/0")), QStringLiteral("A copy"));
}

void AltDragDuplicateTest::plainDropStillMoves()
{
    QVERIFY(layersTest(*panel_).dropAtForTest(QStringLiteral("0"), QStringLiteral("2"), true));
    QCoreApplication::processEvents();
    QCOMPARE(view_->layer_count(), 3);
    QCOMPARE(name(QStringLiteral("0")), QStringLiteral("B"));
    QCOMPARE(name(QStringLiteral("2")), QStringLiteral("A"));
}

void AltDragDuplicateTest::altDragDuplicatesTheSelection()
{
    panel_->selectPaths({QStringLiteral("0"), QStringLiteral("1")}, QStringLiteral("0"));
    QCoreApplication::processEvents();
    const int history = view_->history_count();
    drag(Qt::AltModifier);
    // Each copy sits above its source: A, A copy, B, B copy, C.
    QCOMPARE(view_->layer_count(), 5);
    QCOMPARE(name(QStringLiteral("1")), QStringLiteral("A copy"));
    QCOMPARE(name(QStringLiteral("3")), QStringLiteral("B copy"));
    QCOMPARE(ink(QStringLiteral("0")), QStringLiteral("4 4 14 14"));
    QCOMPARE(ink(QStringLiteral("1")), QStringLiteral("14 9 24 19"));
    QCOMPARE(ink(QStringLiteral("2")), QStringLiteral("20 20 30 30"));
    QCOMPARE(ink(QStringLiteral("3")), QStringLiteral("30 25 40 35"));
    QCOMPARE(ink(QStringLiteral("4")), QStringLiteral("40 40 50 50"));
    QStringList selected = panel_->selectedPaths();
    selected.sort();
    QCOMPARE(selected, QStringList({QStringLiteral("1"), QStringLiteral("3")}));
    QCOMPARE(view_->history_count(), history + 1);
    QVERIFY(view_->undo());
    QCOMPARE(view_->layer_count(), 3);
}

void AltDragDuplicateTest::altDragLeavesLinkedLayersInPlace()
{
    // The copy of A lands on B's old path "1", which must not make it B's link.
    QCOMPARE(view_->link_layers({QStringLiteral("0"), QStringLiteral("1")}, true), 2);
    panel_->selectPaths({QStringLiteral("0")}, QStringLiteral("0"));
    QCoreApplication::processEvents();
    drag(Qt::AltModifier);
    QCOMPARE(view_->layer_count(), 4);
    QCOMPARE(ink(QStringLiteral("0")), QStringLiteral("4 4 14 14"));
    QCOMPARE(ink(QStringLiteral("1")), QStringLiteral("14 9 24 19"));
    QCOMPARE(ink(QStringLiteral("2")), QStringLiteral("20 20 30 30"));
    QVERIFY(view_->linked_together({QStringLiteral("0"), QStringLiteral("2")}));
    QVERIFY(!view_->linked_together({QStringLiteral("0"), QStringLiteral("1")}));
}

void AltDragDuplicateTest::plainDragStillMoves()
{
    panel_->selectPaths({QStringLiteral("0"), QStringLiteral("1")}, QStringLiteral("0"));
    QCoreApplication::processEvents();
    drag(Qt::NoModifier);
    QCOMPARE(view_->layer_count(), 3);
    QCOMPARE(ink(QStringLiteral("0")), QStringLiteral("14 9 24 19"));
    QCOMPARE(ink(QStringLiteral("1")), QStringLiteral("30 25 40 35"));
}

PICTURA_QT_TEST_MAIN(AltDragDuplicateTest)
#include "tst_alt_drag_duplicate.moc"
