// Crop pivot (#309): the marker defaults to the box centre, drags freely in
// the active crop, snaps to the nine box anchors, and drives rotation and
// aspect-ratio changes. The preview keeps its draw/adopt press behaviour.

#include <QtTest/QtTest>

#include "frame.h"
#include "image_view.h"
#include "selftest_paint_fixture.h"
#include "tools.h"

#include "qt_test_support.h"

#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>

#include <cmath>
#include <optional>

namespace {
using pictura::CropOptions;
using pictura::ImageView;
using pictura::PicturaMainWindow;
using pictura::ToolController;
using pictura::ToolId;

CropOptions* cropOf(ToolController* tools)
{
    return tools->optionsFor<CropOptions>(ToolId::Crop);
}
} // namespace

class CropPivotTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void pivotStartsAtBoxCentre();
    void pivotMarkerShown();
    void pivotDragMovesFreely();
    void pivotSnapsToAnchors();
    void pivotDoesNotSnapOutsideThreshold();
    void pivotCursor();
    void rotationKeepsTheDraggedPivot();
    void ratioScalesAboutThePivot();
    void pivotUndoRedo();
    void commitUsesThePivot();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;

    static void drag(ImageView* canvas, const QPointF& from, const QPointF& to)
    {
        canvas->mousePressed(from, Qt::LeftButton, int(Qt::NoModifier));
        canvas->mouseMoved(to);
        canvas->mouseReleased(to);
    }

    // Open an 80x80 document with an active crop box (20,20,40,40) and its
    // pivot re-seated to the box centre (40,40).
    void openActiveBox(PicturaMainWindow& frame, int& doc)
    {
        QVERIFY(frame.newDocument(QStringLiteral("Pivot"), 80, 80, QStringLiteral("rgb"), 8,
                                  QStringLiteral("white")));
        doc = frame.activeDocumentIndex();
        ImageView* canvas = frame.imageView();
        auto* tools = frame.findChild<ToolController*>();
        QVERIFY(canvas);
        QVERIFY(tools);
        canvas->actualPixels();
        cropOf(tools)->setRatio(0.0);
        cropOf(tools)->setClassicMode(false);
        frame.setActiveTool(ToolId::Crop);
        // Draw a new box from a point off the preview's centre pivot.
        drag(canvas, QPointF(20, 20), QPointF(60, 60));
        QCOMPARE(tools->pendingCropRect(), QRect(20, 20, 40, 40));
        QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));
    }
};

void CropPivotTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void CropPivotTest::pivotStartsAtBoxCentre()
{
    PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("PivotDefault"), 80, 80, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();
    QVERIFY(canvas && tools);
    const int doc = frame.activeDocumentIndex();

    canvas->actualPixels();
    cropOf(tools)->setRatio(0.0);
    cropOf(tools)->setClassicMode(false);
    frame.setActiveTool(ToolId::Crop);
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));

    drag(canvas, QPointF(20, 20), QPointF(60, 60));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));

    QVERIFY(tools->cropBoxSession()->resetCropBox());
    QCOMPARE(tools->pendingCropRect(), QRect(0, 0, 80, 80));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::pivotMarkerShown()
{
    PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("PivotMarker"), 80, 80, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();
    QVERIFY(canvas && tools);
    const int doc = frame.activeDocumentIndex();

    frame.show();
    QVERIFY(QTest::qWaitForWindowExposed(&frame));
    canvas->actualPixels();
    cropOf(tools)->setRatio(0.0);
    cropOf(tools)->setClassicMode(false);
    frame.setActiveTool(ToolId::Crop);
    QCoreApplication::processEvents();

    QVERIFY(canvas->cropPivotVisibleForTest());
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));
    // The dark shadow of the white target is the only dark mark at the centre
    // of the white canvas.
    const QPointF pivot = canvas->imageToWidget(cropOf(tools)->pivot());
    const QImage shot = canvas->grab().toImage();
    int dark = 0;
    for (int y = -6; y <= 6; ++y) {
        for (int x = -6; x <= 6; ++x) {
            const QPoint p = (pivot + QPointF(x, y)).toPoint();
            if (shot.rect().contains(p) && shot.pixelColor(p).lightness() < 128) {
                ++dark;
            }
        }
    }
    QVERIFY2(dark > 0, "the pivot marker is painted at the box centre");

    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&frame, &esc);
    QVERIFY(!canvas->hasCropBoxForTest());
    QVERIFY(!canvas->cropPivotVisibleForTest());

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::pivotDragMovesFreely()
{
    PicturaMainWindow& frame = *window_;
    int doc = 0;
    openActiveBox(frame, doc);
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();

    drag(canvas, QPointF(40, 40), QPointF(55, 35));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(55, 35));

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::pivotSnapsToAnchors()
{
    PicturaMainWindow& frame = *window_;
    int doc = 0;
    openActiveBox(frame, doc);
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();

    const QPointF anchors[] = {QPointF(20, 20), QPointF(40, 20), QPointF(60, 20),
                               QPointF(20, 40), QPointF(40, 40), QPointF(60, 40),
                               QPointF(20, 60), QPointF(40, 60), QPointF(60, 60)};
    for (const QPointF& anchor : anchors) {
        const QPointF from = cropOf(tools)->pivot();
        drag(canvas, from, anchor + QPointF(2, 2));
        QCOMPARE(cropOf(tools)->pivot(), anchor);
    }

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::pivotDoesNotSnapOutsideThreshold()
{
    PicturaMainWindow& frame = *window_;
    int doc = 0;
    openActiveBox(frame, doc);
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();

    // (30,30) is over 14 px from every anchor.
    drag(canvas, QPointF(40, 40), QPointF(30, 30));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(30, 30));

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::pivotCursor()
{
    PicturaMainWindow& frame = *window_;
    int doc = 0;
    openActiveBox(frame, doc);
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();

    QCOMPARE(tools->cropCursorKindForTest(QPointF(40, 40), 0), 7);  // CursorPivot
    QCOMPARE(tools->cropCursorKindForTest(QPointF(50, 50), 0), 1);  // CursorBox

    // A pivot snapped onto a corner wins over that corner's resize handle.
    drag(canvas, QPointF(40, 40), QPointF(22, 22));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(20, 20));
    QCOMPARE(tools->cropCursorKindForTest(QPointF(20, 20), 0), 7);
    QCOMPARE(tools->cropCursorKindForTest(QPointF(60, 60), 0), 3);  // CursorResize

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::rotationKeepsTheDraggedPivot()
{
    PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("PivotRotate"), 120, 120, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();
    QVERIFY(canvas && tools);
    const int doc = frame.activeDocumentIndex();

    canvas->actualPixels();
    cropOf(tools)->setRatio(0.0);
    cropOf(tools)->setClassicMode(true);
    frame.setActiveTool(ToolId::Crop);
    drag(canvas, QPointF(40, 40), QPointF(80, 80));  // box (40,40,40,40)
    QCOMPARE(cropOf(tools)->pivot(), QPointF(60, 60));

    drag(canvas, QPointF(60, 60), QPointF(42, 42));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));

    // Rotate from the band outside the right edge; the pivot must not snap
    // back to the box centre.
    drag(canvas, QPointF(100, 60), QPointF(100, 80));
    QVERIFY(cropOf(tools)->angle() != 0.0);
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));
    QCOMPARE(canvas->cropStraightenForTest(), cropOf(tools)->angle());

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::ratioScalesAboutThePivot()
{
    PicturaMainWindow& frame = *window_;
    int doc = 0;
    openActiveBox(frame, doc);
    auto* tools = frame.findChild<ToolController*>();

    // 40x40 at the centre pivot becomes 40x20 with the same centre.
    cropOf(tools)->setRatio(2.0);
    QCOMPARE(tools->pendingCropRect(), QRect(20, 30, 40, 20));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::pivotUndoRedo()
{
    PicturaMainWindow& frame = *window_;
    int doc = 0;
    openActiveBox(frame, doc);
    ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<ToolController*>();

    drag(canvas, QPointF(40, 40), QPointF(30, 30));
    QCOMPARE(cropOf(tools)->pivot(), QPointF(30, 30));

    QVERIFY(tools->toolUndo());
    QCOMPARE(cropOf(tools)->pivot(), QPointF(40, 40));
    QVERIFY(tools->toolRedo());
    QCOMPARE(cropOf(tools)->pivot(), QPointF(30, 30));

    frame.setActiveTool(ToolId::Move);
    frame.closeDocument(doc, false);
}

void CropPivotTest::commitUsesThePivot()
{
    PicturaMainWindow& frame = *window_;

    // The same split image and box, rotated about two different pivots, must
    // commit different pixels; the document size is the box either way.
    const auto commitWithPivot =
        [&frame](const QPointF& target, const QString& name) -> std::optional<QVector<QRgb>> {
        QImage seed(80, 80, QImage::Format_RGB32);
        seed.fill(Qt::white);
        QPainter(&seed).fillRect(0, 0, 40, 80, Qt::red);
        paint_fixture::Fixture f(frame, seed, name);
        if (!f.ok()) {
            return std::nullopt;
        }
        ImageView* canvas = f.canvas;
        auto* tools = f.tools;
        canvas->actualPixels();
        cropOf(tools)->setRatio(0.0);
        cropOf(tools)->setClassicMode(false);
        frame.setActiveTool(ToolId::Crop);
        drag(canvas, QPointF(20, 20), QPointF(60, 60));
        if (tools->pendingCropRect() != QRect(20, 20, 40, 40)) {
            return std::nullopt;
        }
        drag(canvas, QPointF(40, 40), target);
        cropOf(tools)->setAngle(30.0);
        if (!tools->cropCommitSession()->commitCrop()) {
            return std::nullopt;
        }
        QVector<QRgb> pixels;
        for (int y = 0; y < 40; ++y) {
            for (int x = 0; x < 40; ++x) {
                pixels.push_back(f.view->composite_argb(x, y));
            }
        }
        return pixels;
    };

    const auto aboutTopLeft =
        commitWithPivot(QPointF(22, 22), QStringLiteral("pictura_crop_pivot_tl"));  // (20,20)
    const auto aboutBottomRight =
        commitWithPivot(QPointF(58, 58), QStringLiteral("pictura_crop_pivot_br"));  // (60,60)
    QVERIFY(aboutTopLeft.has_value());
    QVERIFY(aboutBottomRight.has_value());
    QCOMPARE(aboutTopLeft->size(), aboutBottomRight->size());
    QVERIFY2(*aboutTopLeft != *aboutBottomRight,
             "the straighten commit samples the rotation about the pivot");
}

PICTURA_QT_TEST_MAIN(CropPivotTest)
#include "tst_crop_pivot.moc"
