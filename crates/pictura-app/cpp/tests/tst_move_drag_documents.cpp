// Move-tool drags into another document (#1770): the hand-off finds tiled and
// floating canvases, a canvas drop copies into that canvas's document, a
// Move-tool drop lands under the pointer (Shift and a tab drop centre), a
// layerless mode refuses with a status message, and a drag of selected pixels
// becomes a new layer.

#include <QtTest/QtTest>
#include <QtWidgets/QCheckBox>

#include <QtCore/QMimeData>
#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtGui/QAction>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QImage>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabBar>

#include "commands.h"
#include "file_drop_router.h"
#include "frame.h"
#include "image_view.h"
#include "move_drag.h"
#include "panels/layers_panel_internal.h"
#include "tools.h"

#include "api/document_bridge.h"
#include "api/layers_api.h"
#include "api/engine_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_bridge.h"

#include "qt_test_support.h"

namespace {

// Send a drag of `mime` over `target` at `pos` and release it there; whether
// the release was accepted.
bool dropOn(QWidget* target, QMimeData& mime, const QPoint& pos,
            Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    const auto actions = Qt::CopyAction;
    QDragEnterEvent enter(pos, actions, &mime, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(target, &enter);
    QDragMoveEvent move(pos, actions, &mime, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(target, &move);
    QDropEvent release(QPointF(pos), actions, &mime, Qt::LeftButton, mods);
    QCoreApplication::sendEvent(target, &release);
    return release.isAccepted();
}

// A layer drag of `path`, carrying the Move tool's grab point when `grab` is set.
void fillLayerMime(QMimeData& mime, const void* source, const QString& path,
                   const std::optional<QPointF>& grab)
{
    mime.setData(pictura::kLayerMimeType, path.toUtf8());
    mime.setData(pictura::kLayerSourceMimeType,
                 QByteArray::number(reinterpret_cast<quintptr>(source)));
    if (grab) {
        pictura::setMoveGrab(&mime, *grab);
    }
}

QRect contentBox(pictura::PictureView& view, const QString& path)
{
    const ::rust::Vec<int32_t> b = pictura::layer_content_bounds_extents(view, path);
    return b.size() == 4 ? QRect(QPoint(b[0], b[1]), QPoint(b[2] - 1, b[3] - 1)) : QRect();
}

QString topPath(pictura::PictureView& view)
{
    return pictura::layer_selection_anchor(view);
}

} // namespace

class MoveDragDocumentsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void moveToolFindsTiledAndFloatingCanvas();
    void canvasDropCopiesIntoThatDocument();
    void dropZoneFramesTheTargetCanvas();
    void moveDropLandsUnderThePointer();
    void moveDropOnATabCentres();
    void shiftDropCentresOrKeepsPosition();
    void indexedDestinationRefusesWithAMessage();
    void pixelsHandOffRestoresTheSource();
    void selectedPixelsDropBecomeALayer();
    void selectedPixelsOnATabAreCentred();

private:
    // A new RGB document `size` px square, white; returns its view.
    pictura::PictureView* newDoc(const QString& name, int size);
    // A layer named `name` holding a 4x4 red square at (4, 4) in `view`.
    QString redSquare(pictura::PictureView* view, const QString& name);
    bool tile();
    QTabBar* tabBar() const
    {
        return window_->findChild<QTabBar*>(QStringLiteral("documentTabBar"));
    }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void MoveDragDocumentsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void MoveDragDocumentsTest::cleanup()
{
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    QCoreApplication::processEvents();
}

pictura::PictureView* MoveDragDocumentsTest::newDoc(const QString& name, int size)
{
    if (!window_->newDocument(name, size, size, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return nullptr;
    }
    return window_->activeView();
}

QString MoveDragDocumentsTest::redSquare(pictura::PictureView* view, const QString& name)
{
    const QString path = view->add_layer_in(QString());
    view->set_layer_name_path(path, name);
    pictura::set_layer_target(*view, {path}, path);
    if (!view->select_rect(4, 4, 4, 4, QStringLiteral("new"), 0.0)
        || !pictura::edit_fill(*view, qRgba(255, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false)) {
        return {};
    }
    view->deselect();
    return path;
}

bool MoveDragDocumentsTest::tile()
{
    QAction* action = window_->registry()->action(QStringLiteral("window.arrange.tile"));
    if (!action || !action->isEnabled()) {
        return false;
    }
    action->trigger();
    QCoreApplication::processEvents();
    return window_->tileHostForTest() != nullptr;
}

void MoveDragDocumentsTest::moveToolFindsTiledAndFloatingCanvas()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 64);
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 64);
    QVERIFY(a && b);
    QVERIFY(tile());
    window_->activateView(a);
    QCoreApplication::processEvents();
    pictura::ImageView* canvasA = window_->canvasAt(0);
    pictura::ImageView* canvasB = window_->canvasAt(1);
    QVERIFY(canvasA && canvasB);
    QTRY_VERIFY(canvasA->isVisible() && canvasB->isVisible());
    using pictura::FileDropRouter;
    QVERIFY2(FileDropRouter::otherDocumentAt(canvasB->mapToGlobal(canvasB->rect().center()), a,
                                             canvasA),
             "a tiled canvas of another document takes the hand-off");
    QVERIFY2(!FileDropRouter::otherDocumentAt(canvasA->mapToGlobal(canvasA->rect().center()), a,
                                              canvasA),
             "the source canvas does not");

    QVERIFY(window_->floatDocumentForTest(1));
    QCoreApplication::processEvents();
    pictura::ImageView* floating = window_->canvasAt(1);
    QVERIFY(floating && window_->floatWindowForTest(1));
    QVERIFY(QTest::qWaitForWindowExposed(floating->window()));
    floating->window()->raise();
    QCoreApplication::processEvents();
    QVERIFY2(FileDropRouter::otherDocumentAt(floating->mapToGlobal(floating->rect().center()), a,
                                             window_->canvasAt(0)),
             "a floating canvas of another document takes the hand-off");
}

void MoveDragDocumentsTest::canvasDropCopiesIntoThatDocument()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 32);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 32);
    QVERIFY(!sky.isEmpty() && b);
    QVERIFY(tile());
    window_->activateView(a);
    QCoreApplication::processEvents();
    const int aRows = a->layer_count();
    const int bRows = b->layer_count();
    const int bHistory = b->history_count();

    QMimeData mime;
    fillLayerMime(mime, a, sky, std::nullopt);
    pictura::ImageView* canvasB = window_->canvasAt(1);
    QVERIFY(dropOn(canvasB, mime, canvasB->rect().center()));

    QCOMPARE(window_->activeView(), b);
    QCOMPARE(b->layer_count(), bRows + 1);
    QCOMPARE(b->history_count(), bHistory + 1);
    QCOMPARE(a->layer_count(), aRows);
    QCOMPARE(contentBox(*b, topPath(*b)), QRect(4, 4, 4, 4));
}

void MoveDragDocumentsTest::dropZoneFramesTheTargetCanvas()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 32);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 32);
    QVERIFY(!sky.isEmpty() && b);
    QVERIFY(tile());
    window_->activateView(a);
    QCoreApplication::processEvents();
    pictura::ImageView* canvasA = window_->canvasAt(0);
    pictura::ImageView* canvasB = window_->canvasAt(1);
    QVERIFY(canvasA && canvasB);

    QMimeData mime;
    fillLayerMime(mime, a, sky, QPointF(4, 4));
    const QPoint at = canvasB->rect().center();
    QDragEnterEvent enter(at, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvasB, &enter);
    QVERIFY2(canvasB->dropZoneShown(), "the hovered target is framed");
    const QImage framed = canvasB->grab().toImage();
    QCOMPARE(framed.pixelColor(framed.width() / 2, 0), QColor(Qt::white));
    QVERIFY(!canvasA->dropZoneShown());
    QDragLeaveEvent leave;
    QCoreApplication::sendEvent(canvasB, &leave);
    QVERIFY2(!canvasB->dropZoneShown(), "leaving drops the frame");
    const QImage plain = canvasB->grab().toImage();
    QVERIFY(plain.pixelColor(plain.width() / 2, 0) != QColor(Qt::white));

    QDragMoveEvent own(canvasA->rect().center(), Qt::CopyAction, &mime, Qt::LeftButton,
                       Qt::NoModifier);
    QCoreApplication::sendEvent(canvasA, &own);
    QVERIFY2(!canvasA->dropZoneShown(), "the source canvas is no drop zone");

    QVERIFY(dropOn(canvasB, mime, at));
    QVERIFY2(!canvasB->dropZoneShown(), "the release drops the frame");
}

void MoveDragDocumentsTest::moveDropLandsUnderThePointer()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 32);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 32);
    QVERIFY(!sky.isEmpty() && b);
    pictura::ImageView* canvasB = window_->canvasAt(1);
    QVERIFY(canvasB);

    QMimeData mime;
    fillLayerMime(mime, a, sky, QPointF(4, 4));
    const QPoint at = canvasB->imageToWidget(QPointF(20, 12)).toPoint();
    QVERIFY(dropOn(canvasB, mime, at));

    // Grabbed at (4, 4), released over (20, 12): the copy moved by (16, 8).
    const QRect box = contentBox(*b, topPath(*b));
    QVERIFY2(qAbs(box.left() - 20) <= 1 && qAbs(box.top() - 12) <= 1,
             qPrintable(QStringLiteral("box at %1,%2").arg(box.left()).arg(box.top())));
    QCOMPARE(box.size(), QSize(4, 4));
    QCOMPARE(contentBox(*a, sky), QRect(4, 4, 4, 4));
}

void MoveDragDocumentsTest::moveDropOnATabCentres()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 16);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 32);
    QVERIFY(!sky.isEmpty() && b);
    window_->activateView(a);
    QCoreApplication::processEvents();
    QTabBar* bar = tabBar();
    QVERIFY(bar && bar->count() == 2);

    QMimeData mime;
    fillLayerMime(mime, a, sky, QPointF(5, 5));
    QVERIFY(dropOn(bar, mime, bar->tabRect(1).center()));

    QCOMPARE(window_->activeView(), b);
    QCOMPARE(contentBox(*b, topPath(*b)), QRect(14, 14, 4, 4));
}

void MoveDragDocumentsTest::shiftDropCentresOrKeepsPosition()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 16);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* other = newDoc(QStringLiteral("Other"), 32);
    pictura::PictureView* same = newDoc(QStringLiteral("Same"), 16);
    QVERIFY(!sky.isEmpty() && other && same);

    QMimeData toOther;
    fillLayerMime(toOther, a, sky, QPointF(4, 4));
    pictura::ImageView* canvasOther = window_->canvasAt(1);
    window_->activateView(other);
    QCoreApplication::processEvents();
    QVERIFY(dropOn(canvasOther, toOther, canvasOther->rect().topLeft() + QPoint(2, 2),
                   Qt::ShiftModifier));
    QCOMPARE(contentBox(*other, topPath(*other)), QRect(14, 14, 4, 4));

    QMimeData toSame;
    fillLayerMime(toSame, a, sky, QPointF(4, 4));
    pictura::ImageView* canvasSame = window_->canvasAt(2);
    window_->activateView(same);
    QCoreApplication::processEvents();
    QVERIFY(dropOn(canvasSame, toSame, canvasSame->rect().topLeft() + QPoint(2, 2),
                   Qt::ShiftModifier));
    QCOMPARE(contentBox(*same, topPath(*same)), QRect(4, 4, 4, 4));
}

void MoveDragDocumentsTest::indexedDestinationRefusesWithAMessage()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 16);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* indexed = newDoc(QStringLiteral("Indexed"), 16);
    QVERIFY(!sky.isEmpty() && indexed);
    QVERIFY(pictura::convert_to_indexed(*indexed, 0, 256, 0, 0));
    const int rows = indexed->layer_count();
    const int history = indexed->history_count();
    window_->statusBar()->clearMessage();

    QMimeData mime;
    fillLayerMime(mime, a, sky, QPointF(4, 4));
    QTabBar* bar = tabBar();
    QVERIFY(!dropOn(bar, mime, bar->tabRect(1).center()));

    QCOMPARE(indexed->layer_count(), rows);
    QCOMPARE(indexed->history_count(), history);
    QVERIFY2(window_->statusBar()->currentMessage().contains(QStringLiteral("Indexed Color")),
             qPrintable(window_->statusBar()->currentMessage()));

    // Tiled: hovering the refusing canvas shows no frame, and the refused drop
    // leaves the source document active.
    QVERIFY(tile());
    window_->activateView(a);
    QCoreApplication::processEvents();
    pictura::ImageView* canvas = window_->canvasAt(1);
    QVERIFY(canvas);
    QDragMoveEvent hover(canvas->rect().center(), Qt::CopyAction, &mime, Qt::LeftButton,
                         Qt::NoModifier);
    QCoreApplication::sendEvent(canvas, &hover);
    QVERIFY(!hover.isAccepted());
    QVERIFY2(!canvas->dropZoneShown(), "a refusing target shows no drop zone");
    QVERIFY(!dropOn(canvas, mime, canvas->rect().center()));
    QCOMPARE(window_->activeView(), a);
    QCOMPARE(indexed->layer_count(), rows);
}

void MoveDragDocumentsTest::pixelsHandOffRestoresTheSource()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 32);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    QVERIFY(!sky.isEmpty());
    QVERIFY(a->select_rect(4, 4, 4, 4, QStringLiteral("new"), 0.0));
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    tools->setActiveTool(pictura::ToolId::Move);
    // The transform box round a 4 × 4 square puts a handle under every press.
    auto* controls = window_->findChild<QCheckBox*>(QStringLiteral("optionsMoveTransform"));
    QVERIFY(controls);
    controls->setChecked(false);
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    const int history = a->history_count();
    QTest::mousePress(canvas, Qt::LeftButton, Qt::NoModifier,
                      canvas->imageToWidget(QPointF(6, 6)).toPoint());
    QVERIFY(tools->contentMoveActiveForTest());
    QVERIFY(tools->preparePixelsDocumentDragForTest());
    QVERIFY(!tools->contentMoveActiveForTest());
    QTest::mouseRelease(canvas, Qt::LeftButton, Qt::NoModifier,
                        canvas->imageToWidget(QPointF(6, 6)).toPoint());
    QCOMPARE(a->history_count(), history);
    QCOMPARE(a->selection_coverage(5, 5), 255);
    QCOMPARE(contentBox(*a, sky), QRect(4, 4, 4, 4));
    controls->setChecked(true);
}

void MoveDragDocumentsTest::selectedPixelsDropBecomeALayer()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 32);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 32);
    QVERIFY(!sky.isEmpty() && b);
    pictura::set_layer_target(*a, {sky}, sky);
    QVERIFY(a->select_rect(4, 4, 4, 4, QStringLiteral("new"), 0.0));
    const int aHistory = a->history_count();
    const int bRows = b->layer_count();
    const int bHistory = b->history_count();
    pictura::ImageView* canvasB = window_->canvasAt(1);

    std::unique_ptr<QMimeData> mime(pictura::makeMovePixelsDragMime(a, QPointF(4, 4)));
    QVERIFY(dropOn(canvasB, *mime, canvasB->imageToWidget(QPointF(10, 20)).toPoint()));

    QCOMPARE(b->layer_count(), bRows + 1);
    QCOMPARE(b->history_count(), bHistory + 1);
    const QString created = topPath(*b);
    QCOMPARE(pictura::layers_api::rowAt(*b, 0).name, QStringLiteral("Layer 1"));
    const QRect box = contentBox(*b, created);
    QVERIFY2(qAbs(box.left() - 10) <= 1 && qAbs(box.top() - 20) <= 1,
             qPrintable(QStringLiteral("box at %1,%2").arg(box.left()).arg(box.top())));
    QCOMPARE(box.size(), QSize(4, 4));
    QCOMPARE(a->history_count(), aHistory);
    QCOMPARE(contentBox(*a, sky), QRect(4, 4, 4, 4));

    // A selection over transparent pixels copies nothing.
    QVERIFY(a->select_rect(20, 20, 4, 4, QStringLiteral("new"), 0.0));
    const int before = b->layer_count();
    std::unique_ptr<QMimeData> empty(pictura::makeMovePixelsDragMime(a, QPointF(20, 20)));
    QVERIFY(!dropOn(canvasB, *empty, canvasB->rect().center()));
    QCOMPARE(b->layer_count(), before);
}

void MoveDragDocumentsTest::selectedPixelsOnATabAreCentred()
{
    pictura::PictureView* a = newDoc(QStringLiteral("A"), 16);
    const QString sky = redSquare(a, QStringLiteral("Sky"));
    pictura::PictureView* b = newDoc(QStringLiteral("B"), 32);
    QVERIFY(!sky.isEmpty() && b);
    pictura::set_layer_target(*a, {sky}, sky);
    QVERIFY(a->select_rect(4, 4, 4, 4, QStringLiteral("new"), 0.0));
    window_->activateView(a);
    QCoreApplication::processEvents();

    std::unique_ptr<QMimeData> mime(pictura::makeMovePixelsDragMime(a, QPointF(4, 4)));
    QTabBar* bar = tabBar();
    QVERIFY(dropOn(bar, *mime, bar->tabRect(1).center()));

    QCOMPARE(window_->activeView(), b);
    QCOMPARE(contentBox(*b, topPath(*b)), QRect(14, 14, 4, 4));
}

PICTURA_QT_TEST_MAIN(MoveDragDocumentsTest)
#include "tst_move_drag_documents.moc"
