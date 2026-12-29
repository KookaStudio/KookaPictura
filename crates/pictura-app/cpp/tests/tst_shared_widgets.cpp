#include <QtTest/QtTest>
#include <QtTest/QSignalSpy>

#include <QtCore/QPointF>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QWheelEvent>

#include "panels/angle_dial.h"
#include "panels/curve_widget.h"
#include "panels/jump_slider.h"
#include "panels/ramp_slider.h"
#include "panels/spectrum_bar.h"

#include <cmath>
#include <cstdint>

Q_DECLARE_METATYPE(pictura::JumpSlider::PressMode)

class SharedWidgetsTest : public QObject {
    Q_OBJECT

private slots:
    void angleDialWrapsAndEmits();
    void rampSliderRampAndTracking();
    void spectrumBarHueShiftRepaints();
    void curveWidgetDefaultsAndLut();
    void curvesEndpointAndDisplay();
    void curvesPencilSmooth();
    void curveDragMergesNeighbour();
    void curveDragPastPointKeepsIt();
    void curveDragKeepsShieldedPoint();
    void curveDragMergesStackedNeighbours();
    void curveDragMergesWithoutCurvesControls();
    void curveMergeKeepsEndpointsAndNumericClamp();
    void jumpSliderJumpsToClickAndTracks();
    void seekWithTrackingDisabled();
    void grooveSeekingPreservesNativeHandleDrag_data();
    void grooveSeekingPreservesNativeHandleDrag();
    void grooveSeekingFollowsStyleDirection_data();
    void grooveSeekingFollowsStyleDirection();
};

void SharedWidgetsTest::angleDialWrapsAndEmits()
{
    pictura::AngleDial dial;
    dial.setAngle(370.0);
    QVERIFY2(std::abs(dial.angle() - 10.0) < 1e-9, "positive wrap into [0, 360)");
    dial.setAngle(-90.0);
    QVERIFY2(std::abs(dial.angle() - 270.0) < 1e-9, "negative wrap into [0, 360)");

    dial.setMouseTracking(true);
    QSignalSpy spy(&dial, &pictura::AngleDial::angleChanged);
    QVERIFY(spy.isValid());

    QTest::mousePress(&dial, Qt::LeftButton, Qt::NoModifier, QPoint(31, 4));
    QVERIFY2(spy.count() >= 1, "press emits angleChanged");
    const double pressed = spy.takeFirst().at(0).toDouble();
    QVERIFY(std::isfinite(pressed));

    QTest::mouseMove(&dial, QPoint(4, 31));
    QVERIFY2(spy.count() >= 1, "move emits angleChanged");
    QVERIFY(std::isfinite(spy.last().at(0).toDouble()));
}

void SharedWidgetsTest::rampSliderRampAndTracking()
{
    pictura::RampSlider slider;
    slider.setRange(0, 100);
    slider.resize(200, 24);

    slider.setValue(40);
    QCOMPARE(slider.value(), 40);

    const QImage plain = slider.grab().toImage();
    slider.setRamp({QColor(Qt::red), QColor(Qt::blue)});
    const QImage ramp = slider.grab().toImage();
    QVERIFY2(ramp != plain, "a two-stop ramp paints a gradient groove");
    // The left end of the band is red, the right end blue.
    const int y = ramp.height() / 2;
    QVERIFY(qRed(ramp.pixel(12, y)) > qBlue(ramp.pixel(12, y)));
    QVERIFY(qBlue(ramp.pixel(ramp.width() - 12, y)) > qRed(ramp.pixel(ramp.width() - 12, y)));
    QVERIFY2(slider.styleSheet().isEmpty(), "the handle stays the style's own");

    slider.setRamp({QColor(Qt::red)});
    QVERIFY2(slider.grab().toImage() == plain, "fewer than two stops restores the groove");

    slider.setValue(70);
    QCOMPARE(slider.value(), 70);

    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(180, 12));
    QVERIFY2(slider.value() > 50, "press-drag tracks to the clicked position");
}

void SharedWidgetsTest::spectrumBarHueShiftRepaints()
{
    pictura::SpectrumBar bar;
    bar.resize(200, 14);

    const QImage before = bar.grab().toImage();
    QVERIFY2(!before.isNull(), "spectrum bar renders");

    bar.setHueShift(120);
    const QImage after = bar.grab().toImage();
    QVERIFY2(after != before, "hue shift changes the rendered pixmap");
}

void SharedWidgetsTest::curveWidgetDefaultsAndLut()
{
    pictura::CurveWidget curve;
    QCOMPARE(curve.points().size(), 2);
    QCOMPARE(curve.points().at(0), QPointF(0.0, 0.0));
    QCOMPARE(curve.points().at(1), QPointF(1.0, 1.0));

    uint8_t lut[256];
    curve.buildLut(lut);
    QCOMPARE(int(lut[0]), 0);
    QCOMPARE(int(lut[255]), 255);
    for (int i = 0; i < 256; ++i) {
        QVERIFY2(std::abs(int(lut[i]) - i) <= 1, "default curve is the identity");
        if (i > 0) {
            QVERIFY2(lut[i] >= lut[i - 1], "buildLut is monotonic");
        }
    }

    QVector<QPointF> pts;
    pts << QPointF(0.0, 0.0) << QPointF(0.5, 0.8) << QPointF(1.0, 1.0);
    curve.setPoints(pts);
    uint8_t bent[256];
    curve.buildLut(bent);
    QVERIFY2(bent[128] > lut[128], "a control point changes the LUT");

    curve.resetCurve();
    QCOMPARE(curve.points().size(), 2);
    QCOMPARE(curve.points().at(0), QPointF(0.0, 0.0));
    QCOMPARE(curve.points().at(1), QPointF(1.0, 1.0));
    uint8_t resetLut[256];
    curve.buildLut(resetLut);
    QCOMPARE(int(resetLut[128]), 128);
}

void SharedWidgetsTest::curvesEndpointAndDisplay()
{
    pictura::CurveWidget curve;
    curve.enableCurvesControls();
    curve.setEndpoint(true, 243);
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 243,255"));
    QCOMPARE(curve.outputAt(243), 255);
    QCOMPARE(curve.outputAt(250), 255);
    const QString points = curve.pointsText();
    curve.setGraphOptions(true, true, true);
    curve.setShowHistogram(false);
    QCOMPARE(curve.pointsText(), points);
}

void SharedWidgetsTest::curvesPencilSmooth()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.enableCurvesControls();
    curve.setPencilEnabled(true);
    QTest::mousePress(&curve, Qt::LeftButton, Qt::NoModifier, QPoint(55, 25));
    QTest::mouseMove(&curve, QPoint(155, 55));
    QTest::mouseRelease(&curve, Qt::LeftButton, Qt::NoModifier, QPoint(155, 55));
    QVERIFY(curve.hasDenseCurve());
    QVERIFY(curve.outputAt(100) > 180);
    QCOMPARE(curve.outputAt(0), 0);
    QCOMPARE(curve.outputAt(255), 255);
    const QString drawn = curve.pointsText();
    curve.smoothPencil();
    const QString smoothed = curve.pointsText();
    QVERIFY(smoothed != drawn);
    curve.smoothPencil();
    QVERIFY(curve.pointsText() != smoothed);
}

namespace {

// A 265 px square leaves a 255 px plot inset by 5, so a level maps to one pixel.
QPoint curvePixel(int input, int output) { return {5 + input, 260 - output}; }

void dragCurve(pictura::CurveWidget& curve, QPoint from, QPoint to)
{
    QTest::mousePress(&curve, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(&curve, to);
    QTest::mouseRelease(&curve, Qt::LeftButton, Qt::NoModifier, to);
}

} // namespace

void SharedWidgetsTest::curveDragMergesNeighbour()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.enableCurvesControls();
    curve.setPointsText(QStringLiteral("0,0 100,100 130,180 255,255"));
    QSignalSpy edits(&curve, &pictura::CurveWidget::curveChanged);
    dragCurve(curve, curvePixel(130, 180), curvePixel(102, 97));
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 102,97 255,255"));
    QCOMPARE(curve.selected(), 1);
    QVERIFY(edits.count() >= 1);
}

void SharedWidgetsTest::curveDragPastPointKeepsIt()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.enableCurvesControls();
    curve.setPointsText(QStringLiteral("0,0 40,170 128,140 180,220 255,255"));
    QTest::mousePress(&curve, Qt::LeftButton, Qt::NoModifier, curvePixel(128, 140));
    QTest::mouseMove(&curve, curvePixel(200, 60));
    QTest::mouseMove(&curve, curvePixel(150, 77));
    QTest::mouseRelease(&curve, Qt::LeftButton, Qt::NoModifier, curvePixel(150, 77));
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 40,170 150,77 180,220 255,255"));
}

void SharedWidgetsTest::curveDragKeepsShieldedPoint()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.enableCurvesControls();
    curve.setPointsText(QStringLiteral("0,0 100,100 150,150 200,200 255,255"));
    dragCurve(curve, curvePixel(100, 100), curvePixel(200, 200));
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 149,200 150,150 200,200 255,255"));
}

void SharedWidgetsTest::curveDragMergesStackedNeighbours()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.enableCurvesControls();
    curve.setPointsText(QStringLiteral("0,0 100,100 101,102 160,180 255,255"));
    dragCurve(curve, curvePixel(160, 180), curvePixel(101, 101));
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 101,101 255,255"));
    QCOMPARE(curve.selected(), 1);
}

void SharedWidgetsTest::curveDragMergesWithoutCurvesControls()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.setPointsText(QStringLiteral("0,0 100,100 130,180 255,255"));
    dragCurve(curve, curvePixel(130, 180), curvePixel(100, 100));
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 100,100 255,255"));
}

void SharedWidgetsTest::curveMergeKeepsEndpointsAndNumericClamp()
{
    pictura::CurveWidget curve;
    curve.resize(265, 265);
    curve.enableCurvesControls();
    curve.setPointsText(QStringLiteral("0,0 100,100 200,200 255,255"));
    dragCurve(curve, curvePixel(200, 200), curvePixel(255, 255));
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 100,100 254,255 255,255"));
    QCOMPARE(curve.selected(), 2);
    curve.moveSelected(100, 120);
    QCOMPARE(curve.pointsText(), QStringLiteral("0,0 100,100 101,120 255,255"));
}

void SharedWidgetsTest::jumpSliderJumpsToClickAndTracks()
{
    pictura::JumpSlider slider(Qt::Horizontal);
    slider.setRange(0, 100);
    slider.setPageStep(10);
    slider.setValue(0);
    slider.resize(200, 24);

    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(190, 12));
    QVERIFY2(slider.value() > 50, "a groove press jumps to the click, not a page step");
    const int pressed = slider.value();

    QTest::mouseMove(&slider, QPoint(15, 12));
    QVERIFY2(slider.value() < pressed, "a held drag tracks the cursor");
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(15, 12));
}

void SharedWidgetsTest::seekWithTrackingDisabled()
{
    pictura::JumpSlider slider(Qt::Horizontal);
    slider.setRange(0, 100);
    slider.resize(200, 24);
    slider.setTracking(false);
    QSignalSpy changes(&slider, &QSlider::valueChanged);
    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(190, 12));
    QVERIFY(slider.isSliderDown());
    QVERIFY(slider.sliderPosition() > 80);
    QTest::mouseMove(&slider, QPoint(100, 12));
    const int position = slider.sliderPosition();
    QVERIFY(position > 45 && position < 55);
    QCOMPARE(slider.value(), 0);
    QCOMPARE(changes.size(), 0);
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, QPoint(100, 12));
    QVERIFY(!slider.isSliderDown());
    QCOMPARE(slider.value(), position);
    QCOMPARE(changes.size(), 1);
}

namespace {
class TestSeekSlider : public pictura::JumpSlider {
public:
    using JumpSlider::JumpSlider;

    QRect controlRect(QStyle::SubControl control) const
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        return style()->subControlRect(QStyle::CC_Slider, &option, control, this);
    }
};
} // namespace

void SharedWidgetsTest::grooveSeekingPreservesNativeHandleDrag_data()
{
    QTest::addColumn<pictura::JumpSlider::PressMode>("mode");
    QTest::newRow("track") << pictura::JumpSlider::PressMode::Track;
    QTest::newRow("groove") << pictura::JumpSlider::PressMode::GrooveOnly;
}

void SharedWidgetsTest::grooveSeekingPreservesNativeHandleDrag()
{
    QFETCH(pictura::JumpSlider::PressMode, mode);
    TestSeekSlider slider(Qt::Horizontal, mode);
    slider.resize(210, 24);
    slider.setRange(0, 100);
    slider.setValue(50);

    const QRect handle = slider.controlRect(QStyle::SC_SliderHandle);
    const QRect groove = slider.controlRect(QStyle::SC_SliderGroove);
    QVERIFY(handle.width() > 2 && groove.width() > handle.width());
    const QPoint press(handle.left() + 1, handle.center().y());
    const QPoint moved = press + QPoint(25, 0);
    QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, press);
    QVERIFY(slider.isSliderDown());
    QCOMPARE(slider.value(), 50);
    QTest::mouseMove(&slider, moved);
    const int expected = QStyle::sliderValueFromPosition(
        0, 100, handle.left() + 25 - groove.left(), groove.width() - handle.width());
    QCOMPARE(slider.value(), expected);
    QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, moved);
    QVERIFY(!slider.isSliderDown());

    QTest::keyClick(&slider, Qt::Key_Left);
    QCOMPARE(slider.value(), expected - slider.singleStep());
    QWheelEvent wheel(QPointF(moved), QPointF(slider.mapToGlobal(moved)), QPoint(),
                      QPoint(0, 120), Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(&slider, &wheel);
    QVERIFY(slider.value() > expected - slider.singleStep());
}

void SharedWidgetsTest::grooveSeekingFollowsStyleDirection_data()
{
    grooveSeekingPreservesNativeHandleDrag_data();
}

void SharedWidgetsTest::grooveSeekingFollowsStyleDirection()
{
    QFETCH(pictura::JumpSlider::PressMode, mode);
    for (const auto orientation : {Qt::Horizontal, Qt::Vertical}) {
        for (const bool inverted : {false, true}) {
            TestSeekSlider slider(orientation, mode);
            slider.setRange(-20, 80);
            slider.setValue(30);
            slider.setLayoutDirection(Qt::RightToLeft);
            slider.setInvertedAppearance(inverted);
            const bool horizontal = orientation == Qt::Horizontal;
            slider.resize(horizontal ? QSize(210, 24) : QSize(24, 210));

            const QRect handle = slider.controlRect(QStyle::SC_SliderHandle);
            const QRect groove = slider.controlRect(QStyle::SC_SliderGroove);
            const int span = horizontal ? groove.width() - handle.width()
                                        : groove.height() - handle.height();
            QVERIFY(span > 0);
            const QPoint start = horizontal
                ? QPoint(groove.left() + (handle.width() - 1) / 2, groove.center().y())
                : QPoint(groove.center().x(), groove.top() + (handle.height() - 1) / 2);
            const QPoint end = start + (horizontal ? QPoint(span, 0) : QPoint(0, span));
            QTest::mousePress(&slider, Qt::LeftButton, Qt::NoModifier, start);
            QCOMPARE(slider.value(), inverted ? slider.minimum() : slider.maximum());
            QTest::mouseMove(&slider, end);
            QCOMPARE(slider.value(), inverted ? slider.maximum() : slider.minimum());
            QTest::mouseRelease(&slider, Qt::LeftButton, Qt::NoModifier, end);
            QVERIFY(!slider.isSliderDown());
        }
    }
}

#include "qt_test_support.h"

PICTURA_QT_TEST_MAIN(SharedWidgetsTest)
#include "tst_shared_widgets.moc"
