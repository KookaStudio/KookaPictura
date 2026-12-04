#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "qt_test_support.h"

#include <QtCore/QLineF>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>

#include <cmath>

namespace {

class PixelAspectRatioTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void pixelAspectAssignmentIsMetadata();
    void pixelAspectCustomPresetPersists();
    void pixelAspectPresetReset();
    void pixelAspectCorrectionIsPerView();
    void pixelAspectFitRotationAndPicking();

private:
    bool openDocument();
    QAction* preset(const QString& name);
    QAction* command(const char* id);
    void addCustom(const QString& name, double factor);
    void deletePreset(const QString& name);
    void resetPresets(const char* button);

    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PixelAspectRatioTest::init()
{
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    QVERIFY(openDocument());
}

void PixelAspectRatioTest::cleanup()
{
    window_.reset();
    stateHome_.reset();
}

bool PixelAspectRatioTest::openDocument()
{
    return window_->newDocument(QStringLiteral("Pixel ratio"), 100, 50, QStringLiteral("rgb"),
                                8, QStringLiteral("white"));
}

QAction* PixelAspectRatioTest::preset(const QString& name)
{
    auto* menu = window_->registry()->menu({QStringLiteral("View"), QStringLiteral("Pixel Aspect Ratio")});
    if (menu) {
        QMetaObject::invokeMethod(menu, "aboutToShow");
        for (auto* action : menu->actions()) {
            const QVariant key = action->property("pixelAspectPreset");
            if (key.isValid() && key.toString() == name) {
                return action;
            }
        }
    }
    return nullptr;
}

QAction* PixelAspectRatioTest::command(const char* id)
{
    return window_->registry()->action(QString::fromLatin1(id));
}

void PixelAspectRatioTest::addCustom(const QString& name, double factor)
{
    QTimer::singleShot(0, window_.get(), [this, name, factor] {
        auto* dialog = window_->findChild<QDialog*>(QStringLiteral("customPixelAspectDialog"));
        QVERIFY(dialog);
        auto* editor = dialog->findChild<QLineEdit*>(QStringLiteral("pixelAspectName"));
        auto* ratio = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("pixelAspectFactor"));
        if (!editor || !ratio) {
            dialog->reject();
            QFAIL("Missing pixel ratio editors");
        }
        editor->setText(name);
        ratio->setValue(factor);
        dialog->accept();
    });
    command(pictura::command_ids::ViewPixelAspectCustom)->trigger();
}

void PixelAspectRatioTest::deletePreset(const QString& name)
{
    QTimer::singleShot(0, window_.get(), [this, name] {
        auto* dialog = window_->findChild<QInputDialog*>(QStringLiteral("deletePixelAspectDialog"));
        QVERIFY(dialog);
        dialog->setTextValue(name);
        dialog->accept();
    });
    command(pictura::command_ids::ViewPixelAspectDelete)->trigger();
}

void PixelAspectRatioTest::resetPresets(const char* button)
{
    QTimer::singleShot(0, window_.get(), [this, button] {
        auto* dialog = window_->findChild<QMessageBox*>(QStringLiteral("resetPixelAspectDialog"));
        QVERIFY(dialog);
        auto* action = button ? dialog->findChild<QPushButton*>(QString::fromLatin1(button))
                              : dialog->button(QMessageBox::Cancel);
        if (!action) {
            dialog->reject();
            QFAIL("Missing reset choice");
        }
        action->click();
    });
    command(pictura::command_ids::ViewPixelAspectReset)->trigger();
}

void PixelAspectRatioTest::pixelAspectAssignmentIsMetadata()
{
    auto* view = window_->activeView();
    const auto history = view->history_count();
    const QImage original = view->image();
    auto* pal = preset(QStringLiteral("DV PAL"));
    QVERIFY(pal && !pal->isChecked());
    pal->trigger();
    QCOMPARE(pictura::pixel_aspect_ratio(*view), 1.09);
    QCOMPARE(view->history_count(), history + 1);
    pal = preset(QStringLiteral("DV PAL"));
    QVERIFY(pal && pal->isChecked());
    pal->trigger();
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(QSize(view->document_width(), view->document_height()), QSize(100, 50));
    QCOMPARE(view->image(), original);
    QVERIFY(view->undo());
    QCOMPARE(pictura::pixel_aspect_ratio(*view), 1.0);
    QVERIFY(view->redo());
    QCOMPARE(pictura::pixel_aspect_ratio(*view), 1.09);
    QCOMPARE(view->image(), original);
}

void PixelAspectRatioTest::pixelAspectCustomPresetPersists()
{
    auto* first = window_->activeView();
    const QString name = QStringLiteral("Studio");
    addCustom(name, 2.25);
    QCOMPARE(pictura::pixel_aspect_ratio(*first), 2.25);
    QVERIFY(openDocument());
    auto* second = window_->activeView();
    QVERIFY(second != first);
    auto* studio = preset(name);
    QVERIFY(studio);
    studio->trigger();
    QCOMPARE(pictura::pixel_aspect_ratio(*second), 2.25);
    window_->saveSessionNow();
    window_.reset();
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    QVERIFY(openDocument());
    studio = preset(name);
    QVERIFY(studio);
    studio->trigger();
    auto* view = window_->activeView();
    QCOMPARE(pictura::pixel_aspect_ratio(*view), 2.25);
    deletePreset(name);
    QVERIFY(!preset(name));
    QCOMPARE(pictura::pixel_aspect_ratio(*view), 2.25);
    const auto* current = preset(QString());
    QVERIFY(current && current->isChecked());
}

void PixelAspectRatioTest::pixelAspectPresetReset()
{
    const QString dv = QStringLiteral("DV NTSC");
    const QString custom = QStringLiteral("Studio Wide");
    deletePreset(dv);
    QVERIFY(!preset(dv));
    addCustom(custom, 2.5);
    resetPresets(nullptr);
    QVERIFY(!preset(dv));
    QVERIFY(preset(custom));
    resetPresets("pixelAspectKeepCustom");
    QVERIFY(preset(dv));
    QVERIFY(preset(custom));
    resetPresets("pixelAspectDefaultsOnly");
    QVERIFY(!preset(custom));
    QCOMPARE(pictura::pixel_aspect_ratio(*window_->activeView()), 2.5);
}

void PixelAspectRatioTest::pixelAspectCorrectionIsPerView()
{
    auto* view = window_->activeView();
    QVERIFY(pictura::assign_pixel_aspect_ratio(*view, 2.0));
    const auto history = view->history_count();
    auto* first = window_->imageView();
    QVERIFY(window_->registry()->dispatch(QStringLiteral("window.arrange.new.window.for.file")));
    auto* second = window_->imageView();
    QVERIFY(first && second && first != second);
    QCOMPARE(first->displayDocumentSize().width(), 200.0);
    QCOMPARE(second->displayDocumentSize().width(), 200.0);
    auto* correction = command(pictura::command_ids::ViewPixelAspectCorrection);
    QVERIFY(correction && correction->isChecked());
    correction->trigger();
    QCOMPARE(first->displayDocumentSize().width(), 200.0);
    QCOMPARE(second->displayDocumentSize().width(), 100.0);
    QVERIFY(!correction->isChecked());
    QCOMPARE(pictura::pixel_aspect_ratio(*view), 2.0);
    QCOMPARE(view->history_count(), history);
}

void PixelAspectRatioTest::pixelAspectFitRotationAndPicking()
{
    pictura::ImageView canvas;
    canvas.setPanEnabled(false);
    canvas.resize(360, 240);
    canvas.show();
    QCOMPARE(canvas.size(), QSize(360, 240));
    QImage image(100, 70, QImage::Format_RGB32);
    image.fill(Qt::white);
    canvas.setImage(image);
    canvas.setPixelAspectRatio(3.0);
    canvas.fitOnScreen();
    QVERIFY(std::abs(canvas.zoom() - 1.14) < 1e-6);
    canvas.setRotation(90);
    canvas.fitOnScreen();
    QVERIFY(std::abs(canvas.zoom() - 0.76) < 1e-6);
    for (const QPointF& corner : {QPointF(), QPointF(100, 0), QPointF(0, 70), QPointF(100, 70)}) {
        QVERIFY(QRectF(canvas.rect()).contains(canvas.imageToWidget(corner)));
    }
    const QPointF point(17, 15);
    const QPointF location = canvas.imageToWidget(point);
    QVERIFY(QLineF(canvas.widgetToImage(location), point).length() < 1e-6);
    QSignalSpy mouse(&canvas, &pictura::ImageView::mousePressed);
    QTest::mouseClick(&canvas, Qt::LeftButton, Qt::NoModifier, location.toPoint());
    QCOMPARE(mouse.size(), 1);
    QVERIFY(QLineF(mouse.first().first().toPointF(), point).length() < 1.0);

    const QImage baseline = canvas.grab().toImage();
    canvas.setGrid(true, Qt::black, 0, 20.0, 100.0, 1);
    const QImage withGrid = canvas.grab().toImage();
    const QPoint grid = canvas.imageToWidget(QPointF(40, 35)).toPoint();
    const QRect gridStrip(grid.x() - 5, grid.y() - 1, 11, 3);
    QVERIFY(baseline.copy(gridStrip) != withGrid.copy(gridStrip));
    canvas.setGrid(false, Qt::black, 0, 20.0, 100.0, 1);

    canvas.setLayerEdgesVisible(true);
    canvas.setLayerEdges(QRectF(40, 15, 20, 40));
    const QImage withEdges = canvas.grab().toImage();
    QVERIFY(baseline.copy(gridStrip) != withEdges.copy(gridStrip));

    canvas.setPixelAspectRatio(0.005);
    QCOMPARE(canvas.displayDocumentSize().width(), 0.5);
    canvas.setPixelAspectRatio(101.0);
    QCOMPARE(canvas.displayDocumentSize().width(), 10100.0);
}

} // namespace

PICTURA_QT_TEST_MAIN(PixelAspectRatioTest)
#include "tst_pixel_aspect_ratio.moc"
