#include <QtTest/QtTest>
#include <QtGui/QMouseEvent>
#include <QtGui/QPointingDevice>
#include <QtGui/QTabletEvent>

#include "image_view.h"
#include "tools.h"
#include "qt_test_support.h"

class PointerPressureTest : public QObject {
    Q_OBJECT

private slots:
    void tabletAndMouse();
    void tabletWheelEvent();
};

void PointerPressureTest::tabletAndMouse()
{
    pictura::ImageView canvas;
    canvas.setTabletTracking(true);
    canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    pictura::ToolController tools;
    tools.bindCanvas(&canvas);
    QVERIFY(!tools.hasTabletPressure());
    QCOMPARE(tools.pressure(), 1.0);

    QPointingDevice stylus(QStringLiteral("test stylus"), 1, QInputDevice::DeviceType::Stylus,
                           QPointingDevice::PointerType::Pen,
                           QInputDevice::Capability::Position | QInputDevice::Capability::Pressure,
                           1, 1);
    const QPointF pos(10, 10);
    QTabletEvent tablet(QEvent::TabletMove, &stylus, pos, pos, 0.25, 0, 0, 0, 0, 0,
                        Qt::NoModifier, Qt::NoButton, Qt::NoButton);
    QApplication::sendEvent(&canvas, &tablet);
    QVERIFY2(tools.hasTabletPressure(), "The tablet move did not reach ImageView");
    QCOMPARE(tools.pressure(), 0.25);

    QMouseEvent synthetic(QEvent::MouseMove, pos, pos, pos, Qt::NoButton, Qt::NoButton,
                          Qt::NoModifier, Qt::MouseEventSynthesizedByQt);
    QApplication::sendEvent(&canvas, &synthetic);
    QVERIFY2(tools.hasTabletPressure(), "The synthesized mouse move cleared tablet input");
    QCOMPARE(tools.pressure(), 0.25);

    QMouseEvent mouse(QEvent::MouseMove, pos, pos, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &mouse);
    QVERIFY(!tools.hasTabletPressure());
    QCOMPARE(tools.pressure(), 1.0);
}

void PointerPressureTest::tabletWheelEvent()
{
    pictura::ImageView canvas;
    canvas.setTabletTracking(true);
    canvas.show();
    QVERIFY(QTest::qWaitForWindowExposed(&canvas));
    pictura::ToolController tools;
    tools.bindCanvas(&canvas);
    const QPointF pos(10, 10);
    const auto caps = QInputDevice::Capability::Position | QInputDevice::Capability::Pressure;
    QPointingDevice wheel(QStringLiteral("wheel"), 2, QInputDevice::DeviceType::Airbrush,
                          QPointingDevice::PointerType::Pen,
                          caps | QInputDevice::Capability::TangentialPressure, 1, 1);
    QPointingDevice plain(QStringLiteral("plain"), 3, QInputDevice::DeviceType::Stylus,
                          QPointingDevice::PointerType::Pen, caps, 1, 1);
    for (double value : {0.0, 0.75}) {
        QTabletEvent event(QEvent::TabletMove, &wheel, pos, pos, 0.5, 0, 0, value, 0, 0,
                           Qt::NoModifier, Qt::NoButton, Qt::NoButton);
        QApplication::sendEvent(&canvas, &event);
        QCOMPARE(tools.backgroundEraserWheel(), value);
        QCOMPARE(tools.stylusWheel(), 0.0);
    }
    QTabletEvent unsupported(QEvent::TabletMove, &plain, pos, pos, 0.5, 0, 0, 0, 0, 0,
                             Qt::NoModifier, Qt::NoButton, Qt::NoButton);
    QApplication::sendEvent(&canvas, &unsupported);
    QCOMPARE(tools.backgroundEraserWheel(), 1.0);
    QCOMPARE(tools.stylusWheel(), 0.0);
    QPointingDevice wheelOnly(QStringLiteral("wheel only"), 7, QInputDevice::DeviceType::Airbrush,
        QPointingDevice::PointerType::Pen, QInputDevice::Capability::Position | QInputDevice::Capability::TangentialPressure, 1, 1);
    QTabletEvent noPressure(QEvent::TabletMove, &wheelOnly, pos, pos, 0.0, 0, 0, 0.5, 0, 0,
                            Qt::NoModifier, Qt::NoButton, Qt::NoButton);
    QApplication::sendEvent(&canvas, &noPressure);
    QVERIFY(!tools.hasTabletPressure());
    QCOMPARE(tools.pressure(), 1.0);
    QCOMPARE(tools.backgroundEraserWheel(), 0.5);
    QTabletEvent supported(QEvent::TabletMove, &wheel, pos, pos, 0.5, 0, 0, 0.8, 0, 0,
                           Qt::NoModifier, Qt::NoButton, Qt::NoButton);
    QApplication::sendEvent(&canvas, &supported);
    QMouseEvent mouse(QEvent::MouseMove, pos, pos, Qt::NoButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &mouse);
    QCOMPARE(tools.backgroundEraserWheel(), 1.0);
    QCOMPARE(tools.stylusWheel(), 0.0);
}

PICTURA_QT_TEST_MAIN(PointerPressureTest)
#include "tst_pointer_pressure.moc"
