// The brush outline is drawn in the canvas screen frame at the scaled diameter
// and snapped to the device pixel grid, so it is crisp at every zoom (#980).

#include <QtTest/QtTest>

#include <algorithm>
#include <cmath>
#include <memory>

#include <QtCore/QEvent>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QFocusEvent>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSpinBox>

#include "image_view.h"
#include "panels/brush_preset_picker.h"
#include "selftest_paint_fixture.h"
#include "tools.h"

#include "api/view_bridge.h"

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

constexpr int kDocSize = 60;

struct DarkRun {
    int lo = -1;
    int hi = -1;
    int count = 0;
    bool found() const { return lo >= 0; }
    int extent() const { return hi - lo; }
};

DarkRun scanRow(const QImage& shot, int y, int x0, int x1)
{
    DarkRun run;
    if (y < 0 || y >= shot.height()) {
        return run;
    }
    x0 = std::max(0, x0);
    x1 = std::min(shot.width() - 1, x1);
    for (int x = x0; x <= x1; ++x) {
        if (qGray(shot.pixel(x, y)) < 64) {
            if (!run.found()) {
                run.lo = x;
            }
            run.hi = x;
            ++run.count;
        }
    }
    return run;
}

DarkRun scanColumn(const QImage& shot, int x, int y0, int y1)
{
    DarkRun run;
    if (x < 0 || x >= shot.width()) {
        return run;
    }
    y0 = std::max(0, y0);
    y1 = std::min(shot.height() - 1, y1);
    for (int y = y0; y <= y1; ++y) {
        if (qGray(shot.pixel(x, y)) < 64) {
            if (!run.found()) {
                run.lo = y;
            }
            run.hi = y;
            ++run.count;
        }
    }
    return run;
}

QPointF snappedCentre(const pictura::ImageView* canvas, const QPointF& imagePos)
{
    const QPointF raw = imagePos * canvas->zoom() + canvas->offset();
    return QPointF(std::round(raw.x()), std::round(raw.y()));
}

int docLeft(const pictura::ImageView* canvas)
{
    return int(std::lround(canvas->offset().x())) + 1;
}

int docRight(const pictura::ImageView* canvas, double docWidth)
{
    return int(std::lround(canvas->offset().x() + docWidth * canvas->zoom())) - 1;
}

int docTop(const pictura::ImageView* canvas)
{
    return int(std::lround(canvas->offset().y())) + 1;
}

int docBottom(const pictura::ImageView* canvas, double docHeight)
{
    return int(std::lround(canvas->offset().y() + docHeight * canvas->zoom())) - 1;
}

QImage whiteSeed()
{
    QImage seed(kDocSize, kDocSize, QImage::Format_RGB32);
    seed.fill(Qt::white);
    return seed;
}

bool showWindow(pictura::PicturaMainWindow& frame)
{
    frame.show();
    const bool exposed = QTest::qWaitForWindowExposed(&frame);
    QCoreApplication::processEvents();
    return exposed;
}

void setCentreZoom(pictura::ImageView* canvas, double zoom)
{
    canvas->setZoom(zoom, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    QCoreApplication::processEvents();
}

} // namespace

class BrushOutlineTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void ringTracksBrushSize();
    void ringDiameterMatchesZoom();
    void ringEdgeSnapsToScaledPixelBoundary();
    void ringHaloIsOneDevicePixel();
    void subPixelBrushKeepsAOnePixelRing();
    void ringDrawsPastTheDocumentEdge();
    void noRingForOtherTools();
    void backgroundEraserHotspotPosition();
    void backgroundEraserHotspotScope();
    void pickerPreviewShowsAtLastHover();
    void pickerPreviewFallsBackToCentre();
    void pickerPreviewTracksSizeWhileOpen();
    void pickerPreviewSurvivesPointerLeavingCanvas();
    void pickerPreviewClearsOnClose();
    void hudPreviewAndRelease();
    void hudAltRelease();
    void hudPointerLock();
    void hudTransformedTip();
    void hudFixedTips();
    void hudRouting();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void BrushOutlineTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void BrushOutlineTest::ringTracksBrushSize()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_outline_size"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    setCentreZoom(f.canvas, 1.0);
    const QPointF pos(kDocSize / 2.0, kDocSize / 2.0);

    f.canvas->setBrushOutline(10.0, pos);
    QCoreApplication::processEvents();
    const int cy = int(std::lround(snappedCentre(f.canvas, pos).y()));
    const DarkRun narrow =
        scanRow(f.canvas->grab().toImage(), cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
    QVERIFY2(narrow.found(), "the 10 px ring is drawn");

    f.canvas->setBrushOutline(30.0, pos);
    QCoreApplication::processEvents();
    const DarkRun wide =
        scanRow(f.canvas->grab().toImage(), cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
    QVERIFY2(wide.found(), "the 30 px ring is drawn");

    QCOMPARE(narrow.extent(), 10);
    QCOMPARE(wide.extent(), 30);
    QCOMPARE(wide.extent() - narrow.extent(), 20);
}

void BrushOutlineTest::ringDiameterMatchesZoom()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_outline_zoom"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    const QPointF pos(kDocSize / 2.0, kDocSize / 2.0);
    const double zooms[] = {0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 3.0, 4.0};
    for (const double zoom : zooms) {
        setCentreZoom(f.canvas, zoom);
        f.canvas->setBrushOutline(8.0, pos);
        QCoreApplication::processEvents();
        const QImage shot = f.canvas->grab().toImage();
        const QPointF centre = snappedCentre(f.canvas, pos);
        const int cx = int(std::lround(centre.x()));
        const int cy = int(std::lround(centre.y()));
        const int expected = qRound(8.0 * zoom);
        const DarkRun row =
            scanRow(shot, cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
        const DarkRun column =
            scanColumn(shot, cx, docTop(f.canvas), docBottom(f.canvas, kDocSize));
        QVERIFY2(row.found() && column.found(),
                 qPrintable(QStringLiteral("ring at zoom %1").arg(zoom)));
        QCOMPARE(row.extent(), expected);
        QCOMPARE(column.extent(), expected);
        QCOMPARE(cx - row.lo, row.hi - cx);
        QCOMPARE(cy - column.lo, column.hi - cy);
    }

    // 12.5 rounds to 13: the extent follows round(), not the fractional product.
    setCentreZoom(f.canvas, 1.25);
    f.canvas->setBrushOutline(10.0, pos);
    QCoreApplication::processEvents();
    const QImage shot = f.canvas->grab().toImage();
    const int cy = int(std::lround(snappedCentre(f.canvas, pos).y()));
    const DarkRun row =
        scanRow(shot, cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
    QVERIFY(row.found());
    QVERIFY2(std::abs(row.extent() - 13) <= 1,
             qPrintable(QStringLiteral("D=10 at 1.25x: %1").arg(row.extent())));
}

void BrushOutlineTest::ringEdgeSnapsToScaledPixelBoundary()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_outline_snap"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    const QPointF pos(kDocSize / 2.0, kDocSize / 2.0);
    const double zooms[] = {0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 3.0, 4.0};
    for (const double zoom : zooms) {
        setCentreZoom(f.canvas, zoom);
        f.canvas->setBrushOutline(8.0, pos);
        QCoreApplication::processEvents();
        const QImage shot = f.canvas->grab().toImage();
        const QPointF centre = snappedCentre(f.canvas, pos);
        const int cx = int(std::lround(centre.x()));
        const int cy = int(std::lround(centre.y()));
        const int expected = qRound(8.0 * zoom);
        const DarkRun row =
            scanRow(shot, cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
        const DarkRun column =
            scanColumn(shot, cx, docTop(f.canvas), docBottom(f.canvas, kDocSize));
        QVERIFY2(row.found() && column.found(),
                 qPrintable(QStringLiteral("ring at zoom %1").arg(zoom)));
        QCOMPARE(row.extent(), expected);
        QCOMPARE(column.extent(), expected);
        QCOMPARE(cx - row.lo, row.hi - cx);
        QCOMPARE(cy - column.lo, column.hi - cy);
        QCOMPARE(row.count, 2);
        QCOMPARE(column.count, 2);
        QVERIFY2(qGray(shot.pixel(row.lo + 1, cy)) >= 64,
                 qPrintable(QStringLiteral("left stroke is one pixel at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(row.hi - 1, cy)) >= 64,
                 qPrintable(QStringLiteral("right stroke is one pixel at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(cx, column.lo + 1)) >= 64,
                 qPrintable(QStringLiteral("top stroke is one pixel at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(cx, column.hi - 1)) >= 64,
                 qPrintable(QStringLiteral("bottom stroke is one pixel at zoom %1").arg(zoom)));
    }
}

void BrushOutlineTest::ringHaloIsOneDevicePixel()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(kDocSize, kDocSize, QImage::Format_RGB32);
    seed.fill(QColor(128, 128, 128));
    Fixture f(frame, seed, QStringLiteral("pictura_brush_outline_halo"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    const QPointF pos(kDocSize / 2.0, kDocSize / 2.0);
    const double zooms[] = {0.5, 1.0, 2.0, 4.0};
    for (const double zoom : zooms) {
        setCentreZoom(f.canvas, zoom);
        f.canvas->setBrushOutline(8.0, pos);
        QCoreApplication::processEvents();
        const QImage shot = f.canvas->grab().toImage();
        const int cy = int(std::lround(snappedCentre(f.canvas, pos).y()));
        const DarkRun row =
            scanRow(shot, cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
        QVERIFY2(row.found(), qPrintable(QStringLiteral("ring at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(row.lo - 1, cy)) > 192,
                 qPrintable(QStringLiteral("white halo at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(row.lo - 2, cy)) < 192,
                 qPrintable(QStringLiteral("document past the halo at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(row.hi + 1, cy)) > 192,
                 qPrintable(QStringLiteral("white halo at zoom %1").arg(zoom)));
        QVERIFY2(qGray(shot.pixel(row.hi + 2, cy)) < 192,
                 qPrintable(QStringLiteral("document past the halo at zoom %1").arg(zoom)));
    }
}

void BrushOutlineTest::subPixelBrushKeepsAOnePixelRing()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_outline_subpixel"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    const QPointF pos(kDocSize / 2.0, kDocSize / 2.0);
    setCentreZoom(f.canvas, 0.25);
    f.canvas->setBrushOutline(1.0, pos);
    QCoreApplication::processEvents();

    QCOMPARE(f.canvas->brushOutlineScreenDiameterForTest(), 1.0);
    const QImage shot = f.canvas->grab().toImage();
    const int cy = int(std::lround(snappedCentre(f.canvas, pos).y()));
    const DarkRun row =
        scanRow(shot, cy, docLeft(f.canvas), docRight(f.canvas, kDocSize));
    QVERIFY2(row.found(), "the sub-pixel brush still draws a ring");
    QVERIFY2(row.extent() <= 2,
             qPrintable(QStringLiteral("sub-pixel ring extent %1").arg(row.extent())));
}

void BrushOutlineTest::ringDrawsPastTheDocumentEdge()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_outline_edge"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    f.canvas->setCanvasColor(Qt::white);
    setCentreZoom(f.canvas, 1.0);
    const QPointF pos(55.0, kDocSize / 2.0);
    f.canvas->setBrushOutline(20.0, pos);
    QCoreApplication::processEvents();

    const QImage shot = f.canvas->grab().toImage();
    const int cy = int(std::lround(snappedCentre(f.canvas, pos).y()));
    const int edge = int(std::lround(f.canvas->offset().x() + kDocSize * f.canvas->zoom()));
    int inside = 0;
    int outside = 0;
    for (int x = std::max(0, edge - 20); x < edge; ++x) {
        if (qGray(shot.pixel(x, cy)) < 64) {
            ++inside;
        }
    }
    for (int x = edge + 1; x <= std::min(shot.width() - 1, edge + 20); ++x) {
        if (qGray(shot.pixel(x, cy)) < 64) {
            ++outside;
        }
    }
    QVERIFY2(inside > 0, "the ring is drawn inside the document");
    QVERIFY2(outside > 0, "the ring is drawn past the document edge");
}

void BrushOutlineTest::noRingForOtherTools()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_outline_hidden"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");

    const QPointF pos(kDocSize / 2.0, kDocSize / 2.0);
    f.canvas->mouseMoved(pos);
    QCoreApplication::processEvents();
    QVERIFY2(f.canvas->hasBrushOutline(), "the Brush draws a ring on hover");

    frame.setActiveTool(pictura::ToolId::Move);
    f.canvas->mouseMoved(pos);
    QCoreApplication::processEvents();
    QVERIFY2(!f.canvas->hasBrushOutline(), "the Move tool clears the ring");

    frame.setActiveTool(pictura::ToolId::Brush);
    f.canvas->mouseMoved(pos);
    QCoreApplication::processEvents();
    QVERIFY2(f.canvas->hasBrushOutline(), "the Brush draws the ring again");

    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(f.canvas, &leave);
    QCoreApplication::processEvents();
    QVERIFY2(!f.canvas->hasBrushOutline(), "leaving the canvas clears the ring");
}

void BrushOutlineTest::backgroundEraserHotspotPosition()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("background_eraser_hotspot"));
    QVERIFY(f.ok());
    QVERIFY(showWindow(*window_));
    f.frame.setActiveTool(pictura::ToolId::BackgroundEraser);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint);
    paint->setSize(24);
    const QPointF sample(24.25, 28.5);
    for (double zoom : {1.0, 2.5}) {
        setCentreZoom(f.canvas, zoom);
        f.canvas->setRotation(zoom == 1.0 ? 0.0 : 28.0);
        f.canvas->setOffset(f.canvas->offset() + QPointF(4, -3));
        f.canvas->mouseMoved(sample);
        QCOMPARE(f.canvas->brushOutlineImagePos(), sample);
        const QPixmap shot = f.canvas->grab();
        const QImage pixels = shot.toImage();
        const QPoint center = (f.canvas->imageToWidget(sample) * shot.devicePixelRatio()).toPoint();
        bool found = false;
        for (int dy : {-1, 0, 1}) {
            found |= scanRow(pixels, center.y() + dy, center.x() - 3, center.x() + 3).found();
        }
        QVERIFY(found);
    }
    paint->setSize(1);
    setCentreZoom(f.canvas, 0.75);
    f.canvas->mouseMoved(sample);
    const QPixmap marked = f.canvas->grab();
    const QPoint center = (f.canvas->imageToWidget(sample) * marked.devicePixelRatio()).toPoint();
    const QRect crop(center - QPoint(2, 2), QSize(5, 5));
    f.canvas->setBrushOutline(1, sample);
    const QImage ring = f.canvas->grab().toImage().copy(crop);
    QVERIFY(marked.toImage().copy(crop) != ring);
}

void BrushOutlineTest::backgroundEraserHotspotScope()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("background_eraser_hotspot_scope"));
    QVERIFY(f.ok());
    QVERIFY(showWindow(*window_));
    setCentreZoom(f.canvas, 1.0);
    const QPointF sample(30, 30);
    f.frame.setActiveTool(pictura::ToolId::BackgroundEraser);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(24);
    f.canvas->mouseMoved(sample);
    QVERIFY(f.canvas->hasBrushOutline());
    const auto hasDarkCenter = [&] {
        const QPixmap shot = f.canvas->grab();
        const QPoint center = (f.canvas->imageToWidget(sample) * shot.devicePixelRatio()).toPoint();
        return scanRow(shot.toImage(), center.y(), center.x() - 2, center.x() + 2).found();
    };
    QVERIFY(hasDarkCenter());
    f.canvas->setSpacePan(true);
    QVERIFY(!hasDarkCenter());
    f.canvas->setSpacePan(false);
    f.canvas->mouseMoved(sample);
    QVERIFY(hasDarkCenter());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(f.canvas, &leave);
    QVERIFY(!f.canvas->hasBrushOutline());
    f.frame.setActiveTool(pictura::ToolId::Brush);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(24);
    f.canvas->mouseMoved(sample);
    const QPixmap shot = f.canvas->grab();
    const QPoint center = (f.canvas->imageToWidget(sample) * shot.devicePixelRatio()).toPoint();
    QVERIFY(!scanRow(shot.toImage(), center.y(), center.x() - 1, center.x() + 1).found());
}

void BrushOutlineTest::pickerPreviewShowsAtLastHover()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_picker_preview_hover"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint);
    paint->setSize(18);
    const QPointF hover(22.0, 31.0);
    f.canvas->mouseMoved(hover);
    QVERIFY(f.canvas->hasBrushOutline());

    pictura::BrushPresetPicker picker(f.tools, window_.get());
    picker.popUpAt(QPoint(8, 8));
    QVERIFY(picker.isVisible());
    QVERIFY2(f.canvas->hasBrushOutline(), "opening the picker shows the ring");
    QCOMPARE(f.canvas->brushOutlineImagePos(), hover);
    QCOMPARE(f.canvas->brushOutlineDiameterForTest(), 18.0);
    picker.hide();
}

void BrushOutlineTest::pickerPreviewFallsBackToCentre()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_picker_preview_centre"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(12);

    pictura::BrushPresetPicker picker(f.tools, window_.get());
    picker.popUpAt(QPoint(8, 8));
    QVERIFY(picker.isVisible());
    QVERIFY2(f.canvas->hasBrushOutline(), "the picker shows a ring with no hover");
    QCOMPARE(f.canvas->brushOutlineImagePos(),
             f.canvas->widgetToImage(f.canvas->rect().center()));
    QCOMPARE(f.canvas->brushOutlineDiameterForTest(), 12.0);
    picker.hide();
}

void BrushOutlineTest::pickerPreviewTracksSizeWhileOpen()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_picker_preview_size"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint);
    const QPointF hover(20.0, 24.0);
    f.canvas->mouseMoved(hover);

    pictura::BrushPresetPicker picker(f.tools, window_.get());
    picker.popUpAt(QPoint(8, 8));
    QVERIFY(picker.isVisible());
    // The pointer is on the picker now, so the ring must come from the pin.
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(f.canvas, &leave);

    auto* size = picker.findChild<QSpinBox*>(QStringLiteral("brushPickerSize"));
    QVERIFY(size);
    size->setValue(42);
    QCOMPARE(paint->size(), 42);
    QCOMPARE(f.canvas->brushOutlineDiameterForTest(), 42.0);
    QCOMPARE(f.canvas->brushOutlineImagePos(), hover);

    auto* hardness = picker.findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"));
    QVERIFY(hardness);
    hardness->setValue(30);
    QVERIFY2(f.canvas->hasBrushOutline(), "a hardness change keeps the ring");
    QCOMPARE(f.canvas->brushOutlineDiameterForTest(), 42.0);
    picker.hide();
}

void BrushOutlineTest::pickerPreviewSurvivesPointerLeavingCanvas()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_picker_preview_leave"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");
    const QPointF hover(17.0, 21.0);
    f.canvas->mouseMoved(hover);

    pictura::BrushPresetPicker picker(f.tools, window_.get());
    picker.popUpAt(QPoint(8, 8));
    QVERIFY(picker.isVisible());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(f.canvas, &leave);
    QVERIFY2(f.canvas->hasBrushOutline(), "the pinned ring survives the canvas leave");
    QCOMPARE(f.canvas->brushOutlineImagePos(), hover);
    picker.hide();
}

void BrushOutlineTest::pickerPreviewClearsOnClose()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, whiteSeed(), QStringLiteral("pictura_brush_picker_preview_close"));
    QVERIFY2(f.ok(), "brush outline fixture");
    frame.setActiveTool(pictura::ToolId::Brush);
    QVERIFY2(showWindow(frame), "window exposed");
    f.canvas->mouseMoved(QPointF(19.0, 23.0));

    pictura::BrushPresetPicker picker(f.tools, window_.get());
    picker.popUpAt(QPoint(8, 8));
    QVERIFY(f.canvas->hasBrushOutline());
    picker.hide();
    QVERIFY2(!f.canvas->hasBrushOutline(), "closing the picker clears the ring");
}

namespace {

void mouse(QWidget* canvas, QEvent::Type type, QPoint at, Qt::KeyboardModifiers mods = Qt::AltModifier)
{
    const auto button = type == QEvent::MouseMove ? Qt::NoButton : Qt::RightButton;
    const auto buttons = type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::RightButton;
    QMouseEvent event(type, QPointF(at), QPointF(canvas->mapToGlobal(at)), button, buttons, mods);
    QApplication::sendEvent(canvas, &event);
}

} // namespace

void BrushOutlineTest::hudPreviewAndRelease()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("hud_preview"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::Brush);
    QVERIFY(showWindow(*window_));
    setCentreZoom(f.canvas, 1.0);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    paint->setSize(10);
    paint->setHardness(60);
    paint->setRoundness(100);
    pictura::BrushPresetPicker picker(f.tools, window_.get());
    auto* size = picker.findChild<QSpinBox*>(QStringLiteral("brushPickerSize"));
    auto* hardness = picker.findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"));
    QVERIFY(size && hardness);
    const int history = f.view->history_index();
    const int count = f.view->history_count();
    const QPoint end = f.canvas->imageToWidget({30, 30}).toPoint();
    const QPoint start = end - QPoint(20, 10);
    mouse(f.canvas, QEvent::MouseButtonPress, start);
    auto* hud = f.canvas->findChild<QWidget*>(QStringLiteral("brushSizeHud"));
    QVERIFY(hud && hud->isVisible());
    const auto redAt = [&](QPoint p) {
        const auto shot = f.canvas->grab().toImage();
        const auto color = shot.pixelColor(p * shot.devicePixelRatio());
        return color.red() > color.green() + 40;
    };
    QVERIFY(redAt(start));
    QVERIFY(!redAt(start - QPoint(9, 0)));
    mouse(f.canvas, QEvent::MouseMove, end);
    QVERIFY(redAt(start - QPoint(9, 0)));
    QVERIFY(redAt(start));
    QVERIFY(!redAt(end));
    QCOMPARE(size->value(), 10);
    QCOMPARE(hardness->value(), 60);
    mouse(f.canvas, QEvent::MouseButtonRelease, end, Qt::NoModifier);
    QVERIFY(hud->isHidden());
    QCOMPARE(paint->size(), 30);
    QCOMPARE(size->value(), 30);
    QCOMPARE(paint->hardness(), 70);
    QCOMPARE(hardness->value(), 70);
    QCOMPARE(f.view->history_index(), history);
    QCOMPARE(f.view->history_count(), count);
    for (int y = 0; y < kDocSize; ++y) {
        for (int x = 0; x < kDocSize; ++x) {
            QCOMPARE(f.view->sample_argb(x, y), qRgb(255, 255, 255));
        }
    }
}

void BrushOutlineTest::hudAltRelease()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("hud_alt_release"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::Brush);
    QVERIFY(showWindow(*window_));
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    paint->setSize(80);
    paint->setHardness(65);
    paint->setOpacity(73);
    const QPoint start = f.canvas->rect().bottomRight() - QPoint(4, 4);
    QTest::keyPress(f.canvas, Qt::Key_Alt);
    QVERIFY(f.canvas->cursor().shape() != Qt::BlankCursor);
    mouse(f.canvas, QEvent::MouseButtonPress, start);
    QCOMPARE(f.canvas->cursor().shape(), Qt::BlankCursor);
    mouse(f.canvas, QEvent::MouseMove, start - QPoint(10, 5));
    auto* label = f.canvas->findChild<QLabel*>(QStringLiteral("brushSizeReadout"));
    QVERIFY(label && label->isVisible());
    QVERIFY(f.canvas->rect().contains(label->geometry()));
    QVERIFY(label->text().contains(QStringLiteral("Diameter:")));
    QVERIFY(label->text().contains(QStringLiteral("70 px")));
    QVERIFY(label->text().contains(QStringLiteral("Hardness:")));
    QVERIFY(label->text().contains(QStringLiteral("60%")));
    QVERIFY(label->text().contains(QStringLiteral("Opacity:")));
    QVERIFY(label->text().contains(QStringLiteral("73%")));
    f.tools->refreshModifierCursor(Qt::AltModifier);
    QCOMPARE(f.canvas->cursor().shape(), Qt::BlankCursor);
    QSignalSpy modifiers(f.tools, &pictura::ToolController::modifiersChanged);
    QTest::keyRelease(window_.get(), Qt::Key_Alt);
    QCOMPARE(modifiers.count(), 1);
    QCOMPARE(modifiers.first().first().toInt(), int(Qt::NoModifier));
    QCoreApplication::processEvents();
    QVERIFY(label->isVisible());
    QCOMPARE(paint->size(), 80);
    QCOMPARE(paint->hardness(), 65);
    const QPoint end = start - QPoint(15, 20);
    mouse(f.canvas, QEvent::MouseMove, end, Qt::NoModifier);
    QVERIFY(label->text().contains(QStringLiteral("65 px")));
    QVERIFY(label->text().contains(QStringLiteral("45%")));
    QCOMPARE(f.canvas->cursor().shape(), Qt::BlankCursor);
    QVERIFY(!f.canvas->hasBrushOutline());
    mouse(f.canvas, QEvent::MouseButtonRelease, end, Qt::NoModifier);
    QVERIFY(!label->isVisible());
    QCOMPARE(paint->size(), 65);
    QCOMPARE(paint->hardness(), 45);
    QCOMPARE(paint->opacity(), 73);
    QVERIFY(f.canvas->hasBrushOutline());
    paint->setOpacity(100);
}

void BrushOutlineTest::hudPointerLock()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("hud_pointer_lock"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::Brush);
    QVERIFY(showWindow(*window_));
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    paint->setSize(25);
    const QPoint start = f.canvas->rect().center();
    const QPointF anchor = f.canvas->widgetToImage(start);
    const QPoint end = start + QPoint(f.canvas->width(), 0);
    const auto drag = [&] {
        mouse(f.canvas, QEvent::MouseButtonPress, start);
        mouse(f.canvas, QEvent::MouseMove, start + QPoint(40, 0));
        mouse(f.canvas, QEvent::MouseMove, end, Qt::NoModifier);
    };
    drag();
    mouse(f.canvas, QEvent::MouseButtonRelease, end, Qt::NoModifier);
    QVERIFY(f.canvas->hasBrushOutline());
    QCOMPARE(f.canvas->brushOutlineImagePos(), anchor);
    const int size = std::min(5000, 25 + f.canvas->width());
    QCOMPARE(paint->size(), size);
    drag();
    QTest::keyClick(f.canvas, Qt::Key_Escape);
    mouse(f.canvas, QEvent::MouseButtonRelease, end, Qt::NoModifier);
    QCOMPARE(paint->size(), size);
    QVERIFY(f.canvas->hasBrushOutline());
    QCOMPARE(f.canvas->brushOutlineImagePos(), anchor);
}

void BrushOutlineTest::hudTransformedTip()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("hud_transform"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::Brush);
    QVERIFY(showWindow(*window_));
    f.canvas->setPixelAspectRatio(2.0);
    f.canvas->setPixelAspectCorrection(true);
    f.canvas->setRotation(90);
    setCentreZoom(f.canvas, 2.0);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    paint->setSize(20);
    paint->setHardness(90);
    paint->setRoundness(0);
    const QPoint start = f.canvas->rect().center();
    const QPoint end = start + QPoint(0, 20);
    mouse(f.canvas, QEvent::MouseButtonPress, start);
    QTest::keyRelease(f.canvas, Qt::Key_Alt);
    mouse(f.canvas, QEvent::MouseMove, end, Qt::NoModifier);
    const auto shot = f.canvas->grab().toImage();
    const auto redAt = [&](QPoint p) {
        const auto color = shot.pixelColor(p * shot.devicePixelRatio());
        return color.red() > color.green() + 40;
    };
    QVERIFY(redAt(start - QPoint(0, 32)));
    QVERIFY(!redAt(start - QPoint(32, 0)));
    QCOMPARE(paint->hardness(), 90);
    mouse(f.canvas, QEvent::MouseButtonRelease, end, Qt::NoModifier);
    QCOMPARE(paint->hardness(), 100);
    mouse(f.canvas, QEvent::MouseButtonPress, start);
    mouse(f.canvas, QEvent::MouseButtonRelease, start - QPoint(0, 110));
    QCOMPARE(paint->hardness(), 0);
    QCOMPARE(paint->size(), 20);
    paint->setRoundness(100);
}

void BrushOutlineTest::hudFixedTips()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("hud_fixed"));
    QVERIFY(f.ok());
    QVERIFY(showWindow(*window_));
    window_->setActiveTool(pictura::ToolId::Pencil);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Pencil);
    paint->setHardness(36);
    paint->setSize(8);
    const QPoint start = f.canvas->rect().center();
    mouse(f.canvas, QEvent::MouseButtonPress, start);
    mouse(f.canvas, QEvent::MouseMove, start - QPoint(20, 15));
    auto* label = f.canvas->findChild<QLabel*>(QStringLiteral("brushSizeReadout"));
    QVERIFY(label && label->isVisible());
    QVERIFY(label->text().contains(QStringLiteral("1 px")));
    QVERIFY(label->text().contains(QStringLiteral("36%")));
    mouse(f.canvas, QEvent::MouseButtonRelease, start - QPoint(20, 15));
    QVERIFY(f.canvas->cursor().shape() != Qt::BlankCursor);
    QCOMPARE(paint->size(), 1);
    QCOMPARE(paint->hardness(), 36);

    window_->setActiveTool(pictura::ToolId::Brush);
    paint->setBristleEnabled(true);
    paint->setSize(4998);
    mouse(f.canvas, QEvent::MouseButtonPress, start);
    mouse(f.canvas, QEvent::MouseButtonRelease, start + QPoint(20, 15));
    QCOMPARE(paint->size(), 5000);
    QCOMPARE(paint->hardness(), 36);
    paint->setBristleEnabled(false);
    paint->setSize(10);
    const auto dragFixed = [&] {
        mouse(f.canvas, QEvent::MouseButtonPress, start);
        mouse(f.canvas, QEvent::MouseButtonRelease, start + QPoint(1, 15));
        QCOMPARE(paint->hardness(), 36);
    };
    paint->setSampledPreset(QByteArray("sample"), 10);
    dragFixed();
    paint->setSampledPreset({});
    pictura::BrushMediaOptions media;
    media.kind = 1;
    paint->setMedia(media);
    dragFixed();
    paint->setMedia({});
    paint->setAliased(true);
    dragFixed();
    paint->setAliased(false);
    QCOMPARE(paint->size(), 13);
}

void BrushOutlineTest::hudRouting()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("hud_routes"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::Brush);
    QVERIFY(showWindow(*window_));
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    paint->setSize(12);
    const int history = f.view->history_count();
    QSignalSpy releases(f.canvas, &pictura::ImageView::mouseReleased);
    QSignalSpy picker(f.tools, &pictura::ToolController::brushPickerRequested);
    QSignalSpy sample(f.tools, &pictura::ToolController::foregroundSampled);
    const QPoint p = f.canvas->imageToWidget({30, 30}).toPoint();
    const auto menu = [&] {
        QContextMenuEvent event(QContextMenuEvent::Mouse, p, f.canvas->mapToGlobal(p));
        QApplication::sendEvent(f.canvas, &event);
    };
    mouse(f.canvas, QEvent::MouseButtonPress, p);
    menu();
    mouse(f.canvas, QEvent::MouseMove, p + QPoint(10, 0));
    QTest::keyClick(f.canvas, Qt::Key_Escape);
    mouse(f.canvas, QEvent::MouseButtonRelease, p + QPoint(10, 0));
    menu();
    mouse(f.canvas, QEvent::MouseButtonPress, p);
    QFocusEvent focusOut(QEvent::FocusOut);
    QApplication::sendEvent(f.canvas, &focusOut);
    mouse(f.canvas, QEvent::MouseButtonRelease, p + QPoint(10, 0));
    mouse(f.canvas, QEvent::MouseButtonPress, p);
    window_->setActiveTool(pictura::ToolId::Pencil);
    mouse(f.canvas, QEvent::MouseButtonRelease, p + QPoint(10, 0));
    window_->setActiveTool(pictura::ToolId::Brush);
    QCOMPARE(releases.count(), 0);
    QCOMPARE(f.view->history_count(), history);
    QCOMPARE(picker.count(), 0);
    QCOMPARE(sample.count(), 0);
    QCOMPARE(paint->size(), 12);
    QTest::mouseClick(f.canvas, Qt::LeftButton, Qt::AltModifier, p);
    QCOMPARE(sample.count(), 1);
    QCOMPARE(sample.first().first().value<QColor>(), QColor(Qt::white));
    mouse(f.canvas, QEvent::MouseButtonPress, p, Qt::NoModifier);
    mouse(f.canvas, QEvent::MouseButtonRelease, p, Qt::NoModifier);
    menu();
    QCOMPARE(picker.count(), 1);
    if (auto* popup = QApplication::activePopupWidget()) popup->close();
}

PICTURA_QT_TEST_MAIN(BrushOutlineTest)
#include "tst_brush_outline.moc"
