#include "acr/acr_preview_pane.h"
#include "qt_test_support.h"

#include <QtCore/QDir>
#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtGui/QWheelEvent>
#include <QtTest/QtTest>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>

using namespace pictura;

namespace {

QImage pattern(bool before)
{
    QImage image(960, 640, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.fillRect(image.rect(), before ? QColor("#42658a") : QColor("#56a8b8"));
    painter.setPen(Qt::NoPen);
    painter.setBrush(before ? QColor("#e6bc8a") : QColor("#ffc050"));
    painter.drawEllipse(QPoint(680, 180), 85, 85);
    painter.setBrush(QColor("#174761"));
    painter.drawPolygon(QPolygon{{0, 420}, {275, 160}, {720, 640}, {0, 640}});
    painter.setBrush(before ? QColor("#283340") : QColor("#06404c"));
    painter.drawPolygon(QPolygon{{300, 640}, {760, 320}, {960, 430}, {960, 640}});
    painter.fillRect(QRect(526, 354, 4, 4), before ? Qt::magenta : Qt::green);
    return image;
}

void capture(QWidget& widget, const QString& file)
{
    const QString path = qEnvironmentVariable("PICTURA_RAW_SCREENSHOT_DIR");
    if (path.isEmpty()) return;
    QVERIFY(QDir().mkpath(path));
    QVERIFY(widget.grab().save(QDir(path).filePath(file)));
}

void prepare(AcrPreviewPane& pane)
{
    pane.resize(720, 668);
    pane.setPreviewImageForTest(pattern(false));
    pane.setBeforeImage(pattern(true));
    pane.show();
    QCoreApplication::processEvents();
}

void drag(AcrPreviewPane& pane, Qt::MouseButton button, QPoint start, QPoint delta)
{
    QTest::mousePress(&pane, button, {}, start);
    QTest::mouseMove(&pane, start + delta);
    QTest::mouseRelease(&pane, button, {}, start + delta);
    QCoreApplication::processEvents();
}

} // namespace

class AcrPreviewTest : public QObject {
    Q_OBJECT

private slots:
    void pairedFit();
    void pairedNavigation();
    void zoomPopup();
    void comparisonMenu();
};

void AcrPreviewTest::pairedFit()
{
    AcrPreviewPane pane(nullptr, {});
    prepare(pane);
    auto* cycle = pane.findChild<QToolButton*>(QStringLiteral("acrCompareCycle"));
    QVERIFY(cycle);
    for (bool stacked : {true, false}) {
        cycle->click();
        const auto frame = pane.grab().toImage();
        const auto after = pane.imageRectForTest();
        QRect before = after;
        if (stacked) before.moveTop(640 - after.bottom() - 1);
        else before.moveLeft(720 - after.right() - 1);
        QCOMPARE(before.size(), after.size());
        QVERIFY(!before.intersects(after));
        QVERIFY(pane.rect().contains(before) && pane.rect().contains(after));
        if (stacked) {
            QVERIFY(before.bottom() < after.top());
            QCOMPARE(before.center().x(), pane.rect().center().x());
            capture(pane, QStringLiteral("raw-stacked.png"));
        } else {
            QVERIFY(before.right() < after.left());
            QCOMPARE(before.center().y(), after.center().y());
        }
        for (bool first : {true, false}) {
            const QRect rect = first ? before : after;
            const auto source = pattern(first);
            for (const QPoint& point : {QPoint(40, 40), QPoint(680, 180), QPoint(40, 590),
                                        QPoint(880, 560)}) {
                const QPoint sample = rect.topLeft() + QPoint(point.x() * rect.width() / 960,
                                                               point.y() * rect.height() / 640);
                QCOMPARE(frame.pixelColor(sample * frame.devicePixelRatio()), source.pixelColor(point));
            }
        }
    }
    cycle->click();
    pane.repaint();
    QVERIFY(!cycle->isChecked());
    QCOMPARE(pane.imageRectForTest().width(), pane.width());
}

void AcrPreviewTest::pairedNavigation()
{
    AcrPreviewPane pane(nullptr, {});
    prepare(pane);
    pane.findChild<QToolButton*>(QStringLiteral("acrCompareCycle"))->click();
    QPointF expectedPan;
    for (bool first : {true, false}) {
        pane.zoomEditForTest()->setText(QStringLiteral("100%"));
        emit pane.zoomEditForTest()->editingFinished();
        pane.repaint();
        const QPoint offset(48, 36);
        const QRect original = pane.imageRectForTest();
        const QPoint bottom = original.center() + offset;
        // The 640 px canvas has two equal views and a 2 px divider.
        const QPoint top = bottom - QPoint(0, 321);
        const auto checkMarkers = [&](QPoint shift) {
            const auto frame = pane.grab().toImage();
            QCOMPARE(frame.pixelColor((top + shift) * frame.devicePixelRatio()), QColor(Qt::magenta));
            QCOMPARE(frame.pixelColor((bottom + shift) * frame.devicePixelRatio()), QColor(Qt::green));
        };
        checkMarkers({});
        const QPoint anchor = first ? top : bottom;
        QWheelEvent wheel(anchor, pane.mapToGlobal(anchor), {}, QPoint(0, 120), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(&pane, &wheel);
        pane.repaint();
        QCOMPARE(pane.imageRectForTest().width(), 1920);
        if (first) expectedPan = pane.panForTest();
        else QCOMPARE(pane.panForTest(), expectedPan);
        const auto after = pane.imageRectForTest();
        checkMarkers({});
        QCOMPARE(bottom - after.topLeft(), 2 * (bottom - original.topLeft()));
        const QPoint delta(23, -18);
        drag(pane, Qt::MiddleButton, anchor, delta);
        checkMarkers(delta);
        QCOMPARE(pane.imageRectForTest(), after.translated(delta));
        pane.findChild<QToolButton*>(QStringLiteral("acrZoomFit"))->click();
        pane.repaint();
        QCOMPARE(pane.panForTest(), QPointF());
    }

    // After a tight crop the larger Before view can still pan to either edge.
    pane.setPreviewImageForTest(pattern(false).scaled(96, 64));
    pane.findChild<QToolButton*>(QStringLiteral("acrZoomActual"))->click();
    pane.repaint();
    const auto cropped = pane.imageRectForTest();
    drag(pane, Qt::MiddleButton, QPoint(359, 80), QPoint(0, 200));
    QVERIFY(pane.panForTest().y() > 100);
    QCOMPARE(pane.imageRectForTest(), cropped);
    pane.setActiveTool(AcrTool::ColorSampler);
    QTest::mouseClick(&pane, Qt::LeftButton, {}, cropped.topLeft() + QPoint(4, 4));
    QCOMPARE(pane.colorSampleForTest(0), QColor("#56a8b8"));
}

void AcrPreviewTest::zoomPopup()
{
    AcrPreviewPane pane(nullptr, {});
    prepare(pane);
    auto* arrow = pane.findChild<QToolButton*>(QStringLiteral("acrZoomPresets"));
    QVERIFY(arrow && arrow->menu());
    auto* menu = arrow->menu();
    bool visible = false;
    QTimer::singleShot(0, menu, [&] {
        visible = menu->isVisible();
        capture(*menu, QStringLiteral("raw-zoom-menu.png"));
        menu->close();
    });
    QTest::mouseClick(arrow, Qt::LeftButton);
    QVERIFY(visible);
    QStringList items;
    for (auto* action : menu->actions())
        items << (action->isSeparator() ? QStringLiteral("|") : action->text());
    QCOMPARE(items.join(' '),
             QStringLiteral("6% 12% 25% 33% 50% 66% | 100% | 200% 300% 400% 800% 1600% | "
                            "Fit in View | Scrubby Zoom"));
    auto* scrub = menu->actions().last();
    QVERIFY(scrub->isCheckable() && scrub->isChecked());
    menu->actions().at(7)->trigger();
    QCOMPARE(pane.zoomEditForTest()->text(), QStringLiteral("100%"));
    pane.repaint();
    const QPoint anchor(300, 200);
    const auto original = pane.imageRectForTest();
    QTest::mousePress(&pane, Qt::LeftButton, {}, anchor);
    for (int dx = 1; dx <= 60; ++dx)
        QTest::mouseMove(&pane, anchor + QPoint(dx, 0));
    QTest::mouseRelease(&pane, Qt::LeftButton, {}, anchor + QPoint(60, 0));
    pane.repaint();
    const auto zoomed = pane.imageRectForTest();
    const auto offset = anchor - original.topLeft();
    QCOMPARE(anchor - zoomed.topLeft(),
             QPoint(qRound(double(offset.x()) * zoomed.width() / original.width()),
                    qRound(double(offset.y()) * zoomed.height() / original.height())));
    const auto scrubbed = pane.imageRectForTest().width();
    QVERIFY(scrubbed > 960 && scrubbed < 1920);
    scrub->trigger();
    QVERIFY(!scrub->isChecked());
    menu->actions().at(7)->trigger();
    drag(pane, Qt::LeftButton, QPoint(300, 200), QPoint(60, 0));
    QCOMPARE(pane.imageRectForTest().width(), 1920);
    drag(pane, Qt::LeftButton, QPoint(240, 260), QPoint(90, 75));
    QVERIFY(pane.imageRectForTest().width()>1920);
    const auto position=pane.panForTest();
    QTest::keyPress(&pane,Qt::Key_Space);
    drag(pane, Qt::LeftButton, QPoint(240, 260), QPoint(12, 12));
    QTest::keyRelease(&pane,Qt::Key_Space);
    QVERIFY(pane.panForTest()!=position);
    menu->actions().at(15)->trigger();
    QCOMPARE(pane.zoomEditForTest()->text(), QStringLiteral("Fit"));
}

void AcrPreviewTest::comparisonMenu()
{
    AcrPreviewPane pane(nullptr, {});
    prepare(pane);
    auto* cycle = pane.findChild<QToolButton*>(QStringLiteral("acrCompareCycle"));
    QVERIFY(cycle && cycle->menu());
    const auto actions = cycle->menu()->actions();
    QCOMPARE(actions.size(), 5);
    for (int index : {3, 4}) {
        actions.at(index)->trigger();
        const auto frame = pane.grab().toImage();
        QCOMPARE(pane.imageRectForTest().width(), pane.width());
        QCOMPARE(frame.pixelColor(QPoint(50, 120) * frame.devicePixelRatio()), pattern(true).pixelColor(0, 0));
        const QPoint sample = index == 3 ? QPoint(440, 130) : QPoint(250, 355);
        const auto pos = sample - pane.imageRectForTest().topLeft();
        QCOMPARE(frame.pixelColor(sample * frame.devicePixelRatio()),
                 pattern(false).pixelColor(pos * (960.0 / pane.width())));
        pane.zoomEditForTest()->setText(QStringLiteral("4000%"));
        emit pane.zoomEditForTest()->editingFinished();
        QCOMPARE(pane.zoomEditForTest()->text(), QStringLiteral("3200%"));
        drag(pane, Qt::MiddleButton, QPoint(240, 260), QPoint(25, 30));
        QVERIFY(!pane.panForTest().isNull());
        pane.findChild<QToolButton*>(QStringLiteral("acrZoomFit"))->click();
    }
}

PICTURA_QT_TEST_MAIN(AcrPreviewTest)
#include "tst_acr_preview.moc"
