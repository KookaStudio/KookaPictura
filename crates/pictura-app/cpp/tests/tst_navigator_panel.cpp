// Navigator panel controls (#520): the typed zoom box, Zoom Out / Zoom In,
// proxy colour (Panel Options), the grab-offset proxy drag, click-to-recentre,
// and the Ctrl-drag zoom area.

#include <QtTest/QtTest>

#include <cmath>
#include <functional>
#include <memory>

#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>

#include "frame.h"
#include "image_view.h"
#include "panels/color_swatch_widget.h"
#include "panels/navigator_panel.h"
#include "panels/numeric_field.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "session.h"

#include "qt_test_support.h"

namespace {

constexpr int kDocW = 400;
constexpr int kDocH = 300;
const QColor kLightRed(255, 74, 74);
const QColor kGreen(74, 255, 74);

bool approx(double a, double b, double tolerance)
{
    return std::abs(a - b) <= tolerance;
}

void activateCombo(QComboBox* combo, int index)
{
    combo->setCurrentIndex(index);
    emit combo->activated(index);
}

// Runs `drive` against the Panel Options dialog once it is modal, then lets
// `open` (which blocks in exec) return.
void withOptionsDialog(const std::function<void()>& open,
                       const std::function<void(QDialog*)>& drive)
{
    bool driven = false;
    QTimer::singleShot(0, [&]() {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (dialog && dialog->objectName() == QStringLiteral("navigatorPanelOptionsDialog")) {
            driven = true;
            drive(dialog);
        } else if (dialog) {
            dialog->reject();
        }
    });
    open();
    QVERIFY2(driven, "the Panel Options dialog opened");
}

// Answers the next QColorDialog with `color` (an invalid colour cancels it).
void answerColorPicker(const QColor& color)
{
    QTimer::singleShot(0, [color]() {
        auto* picker = qobject_cast<QColorDialog*>(QApplication::activeModalWidget());
        if (!picker) {
            return;
        }
        if (color.isValid()) {
            picker->setCurrentColor(color);
            picker->accept();
        } else {
            picker->reject();
        }
    });
}

} // namespace

class NavigatorPanelTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void sliderSetsZoom();
    void typedZoomAppliesAndClamps();
    void zoomBoxFollowsCanvas();
    void zoomButtonsStepAndStop();
    void noFitOrActualButtons();
    void proxyDefaultColor();
    void panelMenuOpensOptions();
    void proxyPresetPersists();
    void proxyCustomColor();
    void proxyCancelKeepsColor();
    void proxyDragKeepsGrabOffset();
    void clickOutsideRecentres();
    void ctrlDragZoomsToArea();
    void ctrlClickRecentres();

private:
    // Zoom about the document point `centre`, which lands at the viewport centre.
    void setView(double zoom, const QPointF& centre);
    QPointF viewCentre() const;
    QPointF thumbPoint(const QPointF& imagePoint) const;
    pictura::NavigatorThumbnail* thumb() const { return panel_->thumbnailForTest(); }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::ImageView> canvas_;
    std::unique_ptr<pictura::NavigatorPanel> panel_;
};

void NavigatorPanelTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
}

void NavigatorPanelTest::init()
{
    pictura::SessionState state = pictura::loadSession();
    state.navigatorProxyColor = kLightRed.name();
    pictura::saveSession(state);

    canvas_ = std::make_unique<pictura::ImageView>();
    canvas_->resize(400, 300);
    canvas_->show();
    QVERIFY(QTest::qWaitForWindowExposed(canvas_.get()));
    QImage image(kDocW, kDocH, QImage::Format_ARGB32_Premultiplied);
    QPainter painter(&image);
    for (int y = 0; y < kDocH; y += 25) {
        painter.fillRect(0, y, kDocW, 25, QColor::fromHsv((y * 3) % 360, 120, 200));
    }
    painter.end();
    canvas_->setImage(image);

    panel_ = std::make_unique<pictura::NavigatorPanel>();
    panel_->resize(240, 260);
    panel_->show();
    QVERIFY(QTest::qWaitForWindowExposed(panel_.get()));
    panel_->setCanvas(canvas_.get());
    panel_->setView(nullptr);
    QCoreApplication::processEvents();
}

void NavigatorPanelTest::cleanup()
{
    panel_.reset();
    canvas_.reset();
}

void NavigatorPanelTest::setView(double zoom, const QPointF& centre)
{
    const QPointF viewport(canvas_->width() / 2.0, canvas_->height() / 2.0);
    canvas_->setZoom(zoom, viewport);
    canvas_->setOffset(viewport - centre * zoom);
    panel_->refresh();
    QCoreApplication::processEvents();
}

QPointF NavigatorPanelTest::viewCentre() const
{
    const QPointF viewport(canvas_->width() / 2.0, canvas_->height() / 2.0);
    return (viewport - canvas_->offset()) / canvas_->zoom();
}

QPointF NavigatorPanelTest::thumbPoint(const QPointF& imagePoint) const
{
    return thumb()->mapFromImage(imagePoint);
}

void NavigatorPanelTest::sliderSetsZoom()
{
    auto* slider = panel_->findChild<QSlider*>(QStringLiteral("navigatorZoomSlider"));
    QVERIFY(slider && slider->isEnabled());
    slider->setValue(slider->maximum());
    QVERIFY(approx(canvas_->zoom(), 32.0, 1e-6));
    // The slider is logarithmic over 0.01x..32x, so its midpoint is sqrt(0.32).
    slider->setValue(slider->maximum() / 2);
    QVERIFY(approx(canvas_->zoom(), std::sqrt(0.01 * 32.0), 1e-6));
    slider->setValue(0);
    QVERIFY(approx(canvas_->zoom(), 0.01, 1e-9));
}

void NavigatorPanelTest::typedZoomAppliesAndClamps()
{
    auto* edit = panel_->findChild<QLineEdit*>(QStringLiteral("navigatorZoomEdit"));
    QVERIFY(edit && edit->isEnabled());
    setView(1.0, QPointF(200, 150));
    const auto type = [edit](const QString& text) {
        edit->selectAll();
        QTest::keyClicks(edit, text);
        QTest::keyClick(edit, Qt::Key_Return);
    };

    type(QStringLiteral("250"));
    QVERIFY(approx(canvas_->zoom(), 2.5, 1e-9));
    QVERIFY2(approx(viewCentre().x(), 200, 1.0) && approx(viewCentre().y(), 150, 1.0),
             "a typed zoom keeps the viewport centre");

    type(QStringLiteral("5000"));
    QVERIFY(approx(canvas_->zoom(), 32.0, 1e-9));

    type(QStringLiteral("0.5"));
    QVERIFY(approx(canvas_->zoom(), 0.01, 1e-9));
}

void NavigatorPanelTest::zoomBoxFollowsCanvas()
{
    auto* field = panel_->findChild<pictura::NumericField*>(QStringLiteral("navigatorZoomField"));
    QVERIFY(field);
    QSignalSpy zooms(canvas_.get(), &pictura::ImageView::zoomChanged);
    canvas_->setZoom(1.5, QPointF(200, 150));
    QCoreApplication::processEvents();
    QVERIFY(approx(field->value(), 150.0, 1e-6));
    QCOMPARE(zooms.count(), 1);
    QVERIFY(approx(canvas_->zoom(), 1.5, 1e-9));
}

void NavigatorPanelTest::zoomButtonsStepAndStop()
{
    auto* zoomIn = panel_->findChild<QToolButton*>(QStringLiteral("navigatorZoomIn"));
    auto* zoomOut = panel_->findChild<QToolButton*>(QStringLiteral("navigatorZoomOut"));
    QVERIFY(zoomIn && zoomOut);
    setView(1.0, QPointF(200, 150));
    QVERIFY(zoomIn->isEnabled() && zoomOut->isEnabled());

    zoomIn->click();
    QVERIFY(approx(canvas_->zoom(), 1.2, 1e-9));
    zoomOut->click();
    QVERIFY(approx(canvas_->zoom(), 1.0, 1e-9));

    for (int i = 0; i < 100 && zoomIn->isEnabled(); ++i) {
        zoomIn->click();
    }
    QVERIFY(!zoomIn->isEnabled());
    QVERIFY(approx(canvas_->zoom(), 32.0, 1e-9));
    QVERIFY(zoomOut->isEnabled());

    for (int i = 0; i < 100 && zoomOut->isEnabled(); ++i) {
        zoomOut->click();
    }
    QVERIFY(!zoomOut->isEnabled());
    QVERIFY(approx(canvas_->zoom(), 0.01, 1e-9));
    QVERIFY(zoomIn->isEnabled());
}

void NavigatorPanelTest::noFitOrActualButtons()
{
    for (QAbstractButton* button : panel_->findChildren<QAbstractButton*>()) {
        QVERIFY2(button->text() != QStringLiteral("Fit"), "no Fit button");
        QVERIFY2(button->text() != QStringLiteral("100%"), "no 100% button");
    }
    QVERIFY(panel_->findChild<QToolButton*>(QStringLiteral("navigatorZoomIn")));
    QVERIFY(panel_->findChild<QToolButton*>(QStringLiteral("navigatorZoomOut")));
}

void NavigatorPanelTest::proxyDefaultColor()
{
    pictura::SessionState state = pictura::loadSession();
    state.navigatorProxyColor = QString();
    pictura::saveSession(state);
    pictura::NavigatorPanel fresh;
    QCOMPARE(fresh.proxyColor(), kLightRed);
    QCOMPARE(panel_->proxyColor(), kLightRed);

    setView(4.0, QPointF(200, 150));
    const QRectF proxy = thumb()->proxyRect();
    QVERIFY(!proxy.isEmpty());
    const QImage shot = thumb()->grab().toImage();
    const int y = qRound(proxy.center().y());
    bool found = false;
    for (int x = qFloor(proxy.left()); x <= qCeil(proxy.left()) + 2 && !found; ++x) {
        found = QColor(shot.pixel(x, y)) == kLightRed;
    }
    QVERIFY2(found, "the proxy edge is painted Light Red");
}

void NavigatorPanelTest::panelMenuOpensOptions()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    QVERIFY(window->panelColumn()->showPanel(QStringLiteral("navigatorPanel"), true));
    auto* navigator =
        window->findChild<pictura::NavigatorPanel*>(QStringLiteral("navigatorPanel"));
    QVERIFY(navigator);
    pictura::PanelColumn* column = window->columnForPanel(QStringLiteral("navigatorPanel"));
    QVERIFY(column);
    pictura::PanelGroup* group = column->groupForPanel(QStringLiteral("navigatorPanel"));
    QVERIFY(group);
    QVERIFY(group->setCurrentPanel(QStringLiteral("navigatorPanel")));
    QCoreApplication::processEvents();
    QToolButton* header = group->headerMenuButtonForTest();
    QVERIFY(header && header->menu());
    QCOMPARE(header->objectName(), QStringLiteral("panelWidgetMenu_navigatorPanel"));
    QMenu* menu = header->menu();
    emit menu->aboutToShow();
    QAction* options = nullptr;
    for (QAction* action : menu->actions()) {
        if (action->text() == QStringLiteral("Panel Options…")) {
            options = action;
        }
    }
    QVERIFY(options);
    QVERIFY(options->isEnabled());
    QVERIFY(!options->toolTip().contains(QStringLiteral("not implemented")));

    withOptionsDialog([options]() { options->trigger(); }, [](QDialog* dialog) {
        auto* combo = dialog->findChild<QComboBox*>(QStringLiteral("navigatorProxyColorCombo"));
        QVERIFY(combo);
        activateCombo(combo, combo->findData(kGreen));
        dialog->accept();
    });
    QCOMPARE(navigator->proxyColor(), kGreen);
}

void NavigatorPanelTest::proxyPresetPersists()
{
    withOptionsDialog([this]() { panel_->openPanelOptions(); }, [](QDialog* dialog) {
        auto* combo = dialog->findChild<QComboBox*>(QStringLiteral("navigatorProxyColorCombo"));
        auto* swatch = dialog->findChild<pictura::ColorSwatchWidget*>(
            QStringLiteral("navigatorProxyColorSwatch"));
        QVERIFY(combo && swatch);
        QCOMPARE(combo->currentData().value<QColor>(), kLightRed);
        activateCombo(combo, combo->findData(kGreen));
        QCOMPARE(swatch->color(), kGreen);
        dialog->accept();
    });
    QCOMPARE(panel_->proxyColor(), kGreen);
    QCOMPARE(pictura::loadSession().navigatorProxyColor, kGreen.name());
    pictura::NavigatorPanel reopened;
    QCOMPARE(reopened.proxyColor(), kGreen);
}

void NavigatorPanelTest::proxyCustomColor()
{
    const QColor first(0x12, 0x34, 0x56);
    const QColor second(0x65, 0x43, 0x21);
    withOptionsDialog([this]() { panel_->openPanelOptions(); }, [&](QDialog* dialog) {
        auto* combo = dialog->findChild<QComboBox*>(QStringLiteral("navigatorProxyColorCombo"));
        auto* swatch = dialog->findChild<pictura::ColorSwatchWidget*>(
            QStringLiteral("navigatorProxyColorSwatch"));
        QVERIFY(combo && swatch);
        answerColorPicker(first);
        activateCombo(combo, combo->count() - 1);
        QCOMPARE(swatch->color(), first);
        QCOMPARE(combo->currentIndex(), combo->count() - 1);
        answerColorPicker(second);
        swatch->click();
        QCOMPARE(swatch->color(), second);
        dialog->accept();
    });
    QCOMPARE(panel_->proxyColor(), second);
}

void NavigatorPanelTest::proxyCancelKeepsColor()
{
    withOptionsDialog([this]() { panel_->openPanelOptions(); }, [](QDialog* dialog) {
        auto* combo = dialog->findChild<QComboBox*>(QStringLiteral("navigatorProxyColorCombo"));
        QVERIFY(combo);
        const int before = combo->currentIndex();
        answerColorPicker(QColor());
        activateCombo(combo, combo->count() - 1);
        QCOMPARE(combo->currentIndex(), before);
        activateCombo(combo, combo->findData(kGreen));
        dialog->reject();
    });
    QCOMPARE(panel_->proxyColor(), kLightRed);
    QCOMPARE(pictura::loadSession().navigatorProxyColor, kLightRed.name());
}

void NavigatorPanelTest::proxyDragKeepsGrabOffset()
{
    setView(4.0, QPointF(200, 150));
    const QRectF proxy = thumb()->proxyRect();
    QVERIFY(!proxy.isEmpty());
    const double docPerThumb = kDocW / (thumbPoint(QPointF(kDocW, 0)).x()
                                        - thumbPoint(QPointF(0, 0)).x());
    const QPoint press = (proxy.center() + QPointF(10, 0)).toPoint();
    QVERIFY(proxy.contains(press));

    QTest::mousePress(thumb(), Qt::LeftButton, Qt::NoModifier, press);
    QVERIFY2(approx(viewCentre().x(), 200, 0.5) && approx(viewCentre().y(), 150, 0.5),
             "pressing inside the proxy does not jump the view");
    QTest::mouseMove(thumb(), press + QPoint(20, 0));
    QTest::mouseRelease(thumb(), Qt::LeftButton, Qt::NoModifier, press + QPoint(20, 0));

    QVERIFY(approx(viewCentre().x(), 200 + 20 * docPerThumb, 1.0));
    QVERIFY(approx(viewCentre().y(), 150, 0.5));
    QVERIFY(approx(canvas_->zoom(), 4.0, 1e-9));
}

void NavigatorPanelTest::clickOutsideRecentres()
{
    setView(4.0, QPointF(200, 150));
    const QPointF target(80, 60);
    const QPoint click = thumbPoint(target).toPoint();
    QVERIFY(!thumb()->proxyRect().contains(click));
    const double docPerThumb = kDocW / (thumbPoint(QPointF(kDocW, 0)).x()
                                        - thumbPoint(QPointF(0, 0)).x());
    QTest::mouseClick(thumb(), Qt::LeftButton, Qt::NoModifier, click);
    QVERIFY(approx(viewCentre().x(), target.x(), docPerThumb));
    QVERIFY(approx(viewCentre().y(), target.y(), docPerThumb));
    QVERIFY(approx(canvas_->zoom(), 4.0, 1e-9));
}

void NavigatorPanelTest::ctrlDragZoomsToArea()
{
    setView(1.0, QPointF(200, 150));
    // 200×50 document pixels: the width constrains against a 400×300 viewport.
    const QPoint from = thumbPoint(QPointF(50, 50)).toPoint();
    const QPoint to = thumbPoint(QPointF(250, 100)).toPoint();
    QTest::mousePress(thumb(), Qt::LeftButton, Qt::ControlModifier, from);
    QTest::mouseMove(thumb(), to);
    QVERIFY2(approx(canvas_->zoom(), 1.0, 1e-9), "the zoom waits for the release");
    QTest::mouseRelease(thumb(), Qt::LeftButton, Qt::ControlModifier, to);

    QVERIFY2(approx(canvas_->zoom(), 2.0, 0.05), qPrintable(QString::number(canvas_->zoom())));
    QVERIFY(approx(viewCentre().x(), 150, 3.0));
    QVERIFY(approx(viewCentre().y(), 75, 3.0));
    panel_->refresh();
    const QRectF proxy = thumb()->proxyRect();
    QVERIFY(approx(proxy.width(), to.x() - from.x(), 2.0));
}

void NavigatorPanelTest::ctrlClickRecentres()
{
    setView(2.0, QPointF(200, 150));
    const QPointF target(120, 100);
    const QPoint click = thumbPoint(target).toPoint();
    const double docPerThumb = kDocW / (thumbPoint(QPointF(kDocW, 0)).x()
                                        - thumbPoint(QPointF(0, 0)).x());
    QTest::mousePress(thumb(), Qt::LeftButton, Qt::ControlModifier, click);
    QTest::mouseRelease(thumb(), Qt::LeftButton, Qt::ControlModifier, click);
    QVERIFY(approx(canvas_->zoom(), 2.0, 1e-9));
    QVERIFY(approx(viewCentre().x(), target.x(), docPerThumb));
    QVERIFY(approx(viewCentre().y(), target.y(), docPerThumb));
}

PICTURA_QT_TEST_MAIN(NavigatorPanelTest)
#include "tst_navigator_panel.moc"
