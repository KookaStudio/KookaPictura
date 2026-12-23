// The Info panel's live gesture readouts (#1971): marquee and zoom sizes, the
// crop box and its angle, the start/ΔX/ΔY/A/D of line-like drags, and Free
// Transform's scale, angle, and skew, each driven through the real tool.

#include <QtTest/QtTest>

#include <QtCore/QScopeGuard>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QDrag>
#include <QtWidgets/QCheckBox>

#include "commands.h"
#include "panels/info_panel.h"
#include "panels/numeric_field.h"
#include "selftest_paint_fixture.h"

#include "api/document_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_bridge.h"

#include <memory>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

// 200 × 160 white at 72 ppi (2835 dots per metre).
QImage seed()
{
    QImage image(200, 160, QImage::Format_RGB32);
    image.fill(Qt::white);
    image.setDotsPerMeterX(2835);
    image.setDotsPerMeterY(2835);
    return image;
}

// A new layer holding a filled box, made the active layer.
QString filledLayer(pictura::PicturaMainWindow& frame, pictura::PictureView& view,
                    const QRect& box)
{
    const int added = view.add_layer(0);
    if (added <= 0) {
        return QString();
    }
    const QString layer = QString::number(added);
    frame.selectLayerPath(layer);
    if (!view.select_rect(box.x(), box.y(), box.width(), box.height(), QStringLiteral("new"), 0.0)
        || !pictura::edit_fill(view, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false)) {
        return QString();
    }
    view.deselect();
    return layer;
}

} // namespace

class InfoGestureTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void marqueeDragShowsItsSize();
    void zoomMarqueeShowsItsSize();
    void cropDragShowsSizeAndAngle();
    void cropRotationShowsTheAngle();
    void lineDragShowsStartDeltaAngleAndDistance();
    void gradientDragShowsTheAxis();
    void penHandleDragShowsTheHandle();
    void moveDragShowsTheOffset();
    void selectionMoveShowsTheOffset();
    void lineReadoutFollowsTheUnit();
    void lineReadoutUsesTheNumericLocale();
    void transformDragShowsScaleAngleAndSkew();
    void transformSkewShowsInTheReadout();
    void releaseRestoresTheIdleReadouts();
    void toolChangeClearsTheReadouts();
    // Last: it tiles two documents, which no earlier case expects.
    void moveHandOffClearsTheReadouts();

private:
    // The Info panel bound to `f`'s document, in pixels with the default
    // colour readouts. A first hover syncs the panel with the canvas unit, so
    // a later unit change is not overridden by the next pointer move.
    pictura::InfoPanel* panel(const Fixture& f);
    void showFrame();

    pictura::test::ScopedDefaultLocale baseline_{QLocale::c()};
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void InfoGestureTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void InfoGestureTest::showFrame()
{
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
}

pictura::InfoPanel* InfoGestureTest::panel(const Fixture& f)
{
    auto* info = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    if (!info) {
        return nullptr;
    }
    info->setView(f.view);
    f.canvas->mouseMoved(QPointF(1, 1));
    info->setColorModeForTest(0, QStringLiteral("Actual Color"));
    info->setColorModeForTest(1, QStringLiteral("CMYK"));
    info->setMeasurementUnitForTest(0, QStringLiteral("Pixels"));
    info->setBitDepthForTest(0, 8);
    info->setBitDepthForTest(1, 8);
    return info;
}

// [igr_marquee]
void InfoGestureTest::marqueeDragShowsItsSize()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_marquee"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Marquee);

    f.canvas->mousePressed(QPointF(10, 20), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(40, 35));
    f.canvas->mouseMoved(QPointF(70, 50));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("60 × 30"));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("70, 50"));
    QVERIFY2(!info->measureShownForTest(), "a marquee keeps the colour readout");
    f.canvas->mouseReleased(QPointF(70, 50));
}

// [igr_zoom_marquee]
void InfoGestureTest::zoomMarqueeShowsItsSize()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_zoom"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    auto* zoom = f.tools->optionsFor<pictura::ZoomGroup>(pictura::ToolId::Zoom);
    QVERIFY(zoom);
    pictura::ZoomOptions options = zoom->get();
    const bool scrubby = options.scrubby;
    options.scrubby = false;
    zoom->set(options);
    const auto restore = qScopeGuard([&] {
        pictura::ZoomOptions o = zoom->get();
        o.scrubby = scrubby;
        zoom->set(o);
    });
    window_->setActiveTool(pictura::ToolId::Zoom);

    f.canvas->mousePressed(QPointF(10, 20), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(50, 40));
    f.canvas->mouseMoved(QPointF(90, 60));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("80 × 40"));
    f.canvas->mouseReleased(QPointF(90, 60));
}

// [igr_crop] The box starts over the whole canvas; its right edge is dragged in.
void InfoGestureTest::cropDragShowsSizeAndAngle()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_crop"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Crop);

    f.canvas->mousePressed(QPointF(200, 80), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(160, 80));
    f.canvas->mouseMoved(QPointF(120, 80));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("120 × 160"));
    QVERIFY(info->measureShownForTest());
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("0.0°"));
    f.canvas->mouseReleased(QPointF(120, 80));
    QVERIFY2(!info->measureShownForTest(), "the release restores the colour readout");
    QVERIFY(f.tools->cropCommitSession());
    window_->setActiveTool(pictura::ToolId::Move);
}

// [igr_crop_rotate]
void InfoGestureTest::cropRotationShowsTheAngle()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("InfoCropRotate"), 80, 80, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    const auto close = qScopeGuard([&frame] {
        frame.setActiveTool(pictura::ToolId::Move);
        frame.closeDocument(frame.activeDocumentIndex(), false);
    });
    pictura::ImageView* canvas = frame.imageView();
    auto* tools = frame.findChild<pictura::ToolController*>();
    auto* info = frame.findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(canvas && tools && info);
    info->setView(frame.activeView());
    canvas->actualPixels();
    frame.setActiveTool(pictura::ToolId::Crop);

    // Press in the rotate band just right of the box, then swing downwards.
    canvas->mousePressed(QPointF(95, 40), Qt::LeftButton, int(Qt::NoModifier));
    canvas->mouseMoved(QPointF(95, 60));
    QVERIFY(canvas->cropRotatingForTest());
    const QString hud = canvas->dragSizeHintForTest();
    QVERIFY2(hud.startsWith(QStringLiteral("\u2220: ")), qPrintable(hud));
    QVERIFY(info->measureShownForTest());
    QCOMPARE(info->rulerTextForTest(), hud.mid(3));
    QVERIFY(info->rulerTextForTest() != QStringLiteral("0.0°"));
    canvas->mouseReleased(QPointF(95, 60));
    QVERIFY(!info->measureShownForTest());
}

// [igr_line]
void InfoGestureTest::lineDragShowsStartDeltaAngleAndDistance()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_line"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Line);

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(25, 30));
    f.canvas->mouseMoved(QPointF(40, 50));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("10, 10"));
    QCOMPARE(info->sizeKeysForTest(), (QStringList{QStringLiteral("ΔX"), QStringLiteral("ΔY")}));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("30 × 40"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("-53.1°  50.0"));
    f.canvas->mouseReleased(QPointF(40, 50));
}

// [igr_gradient]
void InfoGestureTest::gradientDragShowsTheAxis()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_gradient"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Gradient);

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(40, 50));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("10, 10"));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("30 × 40"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("-53.1°  50.0"));
    f.canvas->mouseReleased(QPointF(40, 50));
}

// [igr_pen]
void InfoGestureTest::penHandleDragShowsTheHandle()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_pen"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Pen);

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(25, 10));
    f.canvas->mouseMoved(QPointF(40, 10));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("10, 10"));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("30 × 0"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("0.0°  30.0"));
    f.canvas->mouseReleased(QPointF(40, 10));
}

// [igr_move]
void InfoGestureTest::moveDragShowsTheOffset()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_move"));
    QVERIFY(f.ok());
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);
    QVERIFY(!filledLayer(*window_, *f.view, QRect(20, 20, 40, 30)).isEmpty());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Move);

    // Off the transform box: an ordinary Move drag of the active layer.
    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(170, 150));
    f.canvas->mouseMoved(QPointF(186, 158));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("150, 140"));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("36 × 18"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("-26.6°  40.2"));
    f.canvas->mouseReleased(QPointF(186, 158));
}

// [igr_selection_move]
void InfoGestureTest::selectionMoveShowsTheOffset()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_selection_move"));
    QVERIFY(f.ok());
    QVERIFY(f.view->select_rect(10, 10, 40, 40, QStringLiteral("new"), 0.0));
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Marquee);

    f.canvas->mousePressed(QPointF(30, 30), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(45, 30));
    f.canvas->mouseMoved(QPointF(60, 30));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("30, 30"));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("30 × 0"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("0.0°  30.0"));
    f.canvas->mouseReleased(QPointF(60, 30));
}

// [igr_units]
void InfoGestureTest::lineReadoutFollowsTheUnit()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_units"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    info->setMeasurementUnitForTest(0, QStringLiteral("Inches"));
    const auto pixels = qScopeGuard(
        [info] { info->setMeasurementUnitForTest(0, QStringLiteral("Pixels")); });
    window_->setActiveTool(pictura::ToolId::Line);

    f.canvas->mousePressed(QPointF(0, 0), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(72, 0));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("0.00, 0.00"));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("1.00 × 0.00"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("0.0°  1.00"));
    f.canvas->mouseReleased(QPointF(72, 0));
}

// [igr_locale]
void InfoGestureTest::lineReadoutUsesTheNumericLocale()
{
    const pictura::test::ScopedDefaultLocale numbers{QLocale{QLocale::Finnish}};
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_locale"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Line);

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(40, 50));
    QVERIFY2(info->rulerTextForTest().endsWith(QStringLiteral("50,0")),
             qPrintable(info->rulerTextForTest()));
    QVERIFY2(info->rulerTextForTest().contains(QStringLiteral("53,1°")),
             qPrintable(info->rulerTextForTest()));
    f.canvas->mouseReleased(QPointF(40, 50));
}

// [igr_transform] The box is (20, 20)-(60, 50); its right-middle handle sits at
// (60, 35), so dragging it to (100, 35) doubles the width.
void InfoGestureTest::transformDragShowsScaleAngleAndSkew()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_transform"));
    QVERIFY(f.ok());
    const QString layer = filledLayer(*window_, *f.view, QRect(20, 20, 40, 30));
    QVERIFY(!layer.isEmpty());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    QVERIFY(f.tools->beginFreeTransform(layer));
    const auto cancel = qScopeGuard([&f] { f.tools->cancelFreeTransform(); });
    auto* w = window_->findChild<pictura::NumericField*>(QStringLiteral("optionsTransformW"));
    QVERIFY(w);

    f.canvas->mousePressed(QPointF(60, 35), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(80, 35));
    f.canvas->mouseMoved(QPointF(100, 35));
    QVERIFY(info->measureShownForTest());
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("200.0% × 100.0%"));
    QCOMPARE(info->rulerTextForTest(), QStringLiteral("0.0°  0.0°  0.0°"));
    QCOMPARE(QString::number(w->value(), 'f', 1) + QLatin1Char('%'),
             info->sizeTextForTest().section(QStringLiteral(" × "), 0, 0));
    f.canvas->mouseReleased(QPointF(100, 35));
    QVERIFY(!info->measureShownForTest());
}

// [igr_transform_skew] A press and a move back to the same point changes
// nothing, so the readout shows the session's own skew.
void InfoGestureTest::transformSkewShowsInTheReadout()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_skew"));
    QVERIFY(f.ok());
    const QString layer = filledLayer(*window_, *f.view, QRect(20, 20, 40, 30));
    QVERIFY(!layer.isEmpty());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    QVERIFY(f.tools->beginFreeTransform(layer));
    const auto cancel = qScopeGuard([&f] { f.tools->cancelFreeTransform(); });
    QVERIFY(pictura::transform_set_skew(*f.view, 10.0, 0.0));
    const ::rust::Vec<double> quad = pictura::transform_quad_extents(*f.view);
    QCOMPARE(int(quad.size()), 8);
    // The top-left corner handle of the skewed quad.
    const QPointF corner(quad[0], quad[1]);

    f.canvas->mousePressed(corner, Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(corner + QPointF(1, 0));
    f.canvas->mouseMoved(corner);
    QVERIFY(info->measureShownForTest());
    const QStringList values = info->rulerTextForTest().split(QStringLiteral("  "));
    QCOMPARE(values.size(), 3);
    QCOMPARE(values.at(1), QStringLiteral("10.0°"));
    f.canvas->mouseReleased(corner);
}

// [igr_idle]
void InfoGestureTest::releaseRestoresTheIdleReadouts()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_idle"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    info->setColorModeForTest(1, QStringLiteral("Lab"));
    QVERIFY(f.view->select_rect(5, 5, 40, 30, QStringLiteral("new"), 0.0));
    window_->setActiveTool(pictura::ToolId::Line);

    f.canvas->mousePressed(QPointF(100, 100), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(140, 120));
    QVERIFY(info->measureShownForTest());
    f.canvas->mouseReleased(QPointF(140, 120));
    f.canvas->mouseMoved(QPointF(50, 60));

    QVERIFY(!info->measureShownForTest());
    QCOMPARE(info->colorModeForTest(1), QStringLiteral("Lab"));
    QVERIFY2(info->colorBlockTextForTest(1).startsWith(QStringLiteral("L :")),
             qPrintable(info->colorBlockTextForTest(1)));
    QCOMPARE(info->sizeKeysForTest(), (QStringList{QStringLiteral("W"), QStringLiteral("H")}));
    QCOMPARE(info->sizeTextForTest(), QStringLiteral("40 × 30"));
    QCOMPARE(info->positionTextForTest(), QStringLiteral("50, 60"));
}

// [igr_tool_change]
void InfoGestureTest::toolChangeClearsTheReadouts()
{
    Fixture f(*window_, seed(), QStringLiteral("info_gesture_tool_change"));
    QVERIFY(f.ok());
    pictura::InfoPanel* info = panel(f);
    QVERIFY(info);
    window_->setActiveTool(pictura::ToolId::Line);

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(40, 50));
    QVERIFY(info->measureShownForTest());
    window_->setActiveTool(pictura::ToolId::Brush);
    QVERIFY(!info->measureShownForTest());
    QCOMPARE(info->sizeKeysForTest(), (QStringList{QStringLiteral("W"), QStringLiteral("H")}));
    f.canvas->mouseReleased(QPointF(40, 50));
}

// [igr_idle] A Move drag carried onto another document's canvas becomes a
// QDrag that owns the mouse; a cancelled hand-off clears the readout without
// the canvas ever seeing the release.
void InfoGestureTest::moveHandOffClearsTheReadouts()
{
    const auto closeAll = qScopeGuard([this] {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
        QCoreApplication::processEvents();
    });
    showFrame();
    QVERIFY(window_->newDocument(QStringLiteral("InfoHandOffA"), 120, 120, QStringLiteral("rgb"),
                                 8, QStringLiteral("white")));
    pictura::PictureView* a = window_->activeView();
    QVERIFY(window_->newDocument(QStringLiteral("InfoHandOffB"), 120, 120, QStringLiteral("rgb"),
                                 8, QStringLiteral("white")));
    QAction* tileAction = window_->registry()->action(QStringLiteral("window.arrange.tile"));
    QVERIFY(tileAction && tileAction->isEnabled());
    tileAction->trigger();
    QCoreApplication::processEvents();
    window_->activateView(a);
    QCoreApplication::processEvents();
    pictura::ImageView* canvasA = window_->canvasAt(0);
    pictura::ImageView* canvasB = window_->canvasAt(1);
    QVERIFY(a && canvasA && canvasB);
    QTRY_VERIFY(canvasA->isVisible() && canvasB->isVisible());
    canvasA->setSmartGuidesEnabled(false);
    QVERIFY(!filledLayer(*window_, *a, QRect(20, 20, 40, 30)).isEmpty());

    auto* info = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(info);
    info->setView(a);
    window_->setActiveTool(pictura::ToolId::Move);
    auto* controls = window_->findChild<QCheckBox*>(QStringLiteral("optionsMoveTransform"));
    QVERIFY(controls);
    controls->setChecked(false);
    const auto restoreControls = qScopeGuard([controls] { controls->setChecked(true); });

    canvasA->mousePressed(QPointF(30, 30), Qt::LeftButton, int(Qt::NoModifier));
    canvasA->mouseMoved(QPointF(40, 35));
    QVERIFY(info->measureShownForTest());

    // Over B's canvas: the hand-off blocks in QDrag::exec until the cancel.
    const QPointF overB =
        canvasA->widgetToImage(canvasA->mapFromGlobal(canvasB->mapToGlobal(canvasB->rect().center())));
    QTimer::singleShot(0, [] { QDrag::cancel(); });
    canvasA->mouseMoved(overB);

    QVERIFY(!info->measureShownForTest());
    QCOMPARE(info->sizeKeysForTest(), (QStringList{QStringLiteral("W"), QStringLiteral("H")}));
}

PICTURA_QT_TEST_MAIN(InfoGestureTest)
#include "tst_info_gesture.moc"
