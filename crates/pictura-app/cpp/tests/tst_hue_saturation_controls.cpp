#include <QtTest/QtTest>

#include "adjustment_dialog.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"
#include "frame.h"
#include "image_view.h"
#include "panels/color_range_bar.h"
#include "panels/layers_panel_test_access.h"
#include "panels/properties_panel.h"
#include "qt_test_support.h"
#include "tools.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QEventLoop>
#include <QtCore/QTemporaryDir>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

namespace {

::rust::Slice<const std::uint8_t> asSlice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()),
            std::size_t(bytes.size())};
}

QByteArray defaultBlock()
{
    const auto block = pictura::image_adjustment_default(
        QStringLiteral("hue-saturation"), 0, 0xffffff, false);
    return QByteArray(reinterpret_cast<const char*>(block.data()), qsizetype(block.size()));
}

void waitForPreview(pictura::PictureView& view)
{
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    QElapsedTimer elapsed;
    elapsed.start();
    while (pictura::image_adjust_preview_busy(view) && elapsed.elapsed() < 5000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    pictura::image_adjust_preview_poll(view);
    QCoreApplication::processEvents();
}

QVector<int> bandOf(const pictura::AdjustmentDialog& dialog, int slot)
{
    const QString text = pictura::image_adjustment_hue_band(asSlice(dialog.block()), slot);
    QVector<int> band;
    for (const QString& part : text.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        bool ok = false;
        const int value = part.toInt(&ok);
        if (ok) {
            band.append(value);
        }
    }
    return band;
}

int wrap360(int v) { return ((v % 360) + 360) % 360; }
int rel360(int from, int to) { return wrap360(to - from); }
int bandMid(const QVector<int>& band)
{
    return wrap360(band[1] + rel360(band[1], band[2]) / 2);
}
int circularDistance(int a, int b)
{
    const int d = qAbs(a - b) % 360;
    return qMin(d, 360 - d);
}

int xForDegree(pictura::ColorRangeBar* bar, int degree)
{
    const int span = qMax(1, bar->width() - 1);
    return qRound(double(wrap360(degree)) * span / 360.0);
}

void sendBarDrag(pictura::ColorRangeBar* bar, int fromDegree, int toDegree,
                 Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    const QPoint from(xForDegree(bar, fromDegree), bar->height() / 2);
    const QPoint to(xForDegree(bar, toDegree), bar->height() / 2);
    const auto send = [bar](QEvent::Type type, const QPoint& pos, Qt::MouseButton button,
                            Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers) {
        QMouseEvent event(type, QPointF(pos), QPointF(bar->mapToGlobal(pos)), button, buttons,
                          modifiers);
        QApplication::sendEvent(bar, &event);
    };
    send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, mods);
    send(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, mods);
    send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, mods);
    QCoreApplication::processEvents();
}

} // namespace

class HueSaturationControlsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void colorizePreviewsAndApplies();
    void colorizeSeedsForegroundHue();
    void propertiesColorizeToggleAndReset();
    void rangeBarEditsBand();
    void rangeBarOuterHandleCollapsesWithoutWrap();
    void rangeBarRenamesMovedRange();
    void eyedroppersSetAddAndSubtract();
    void samplesThePixelUnderThePointer();
    void onImageDragsSaturation();
    void onImageCtrlDragsHue();
    void colorizePresetsApply();

private:
    bool open(const QImage& image);
    bool openColor(const QColor& color);
    bool setupAdjustment();
    std::unique_ptr<pictura::AdjustmentDialog> makeDialog();
    void pickAt(const QPointF& imagePos, Qt::KeyboardModifiers mods = Qt::NoModifier);
    void dragCanvas(const QPointF& start, const QPointF& end, Qt::KeyboardModifiers mods);

    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::ImageView* canvas_ = nullptr;
    pictura::ToolController* tools_ = nullptr;
    pictura::PropertiesPanel* panel_ = nullptr;
    pictura::LayersPanel* layers_ = nullptr;
};

void HueSaturationControlsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->resize(900, 700);
    window_->show();
    tools_ = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools_);
}

void HueSaturationControlsTest::cleanup()
{
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
    canvas_ = nullptr;
    panel_ = nullptr;
    layers_ = nullptr;
}

bool HueSaturationControlsTest::open(const QImage& image)
{
    const QString path = dir_.filePath(QStringLiteral("hue.png"));
    if (!image.save(path) || !window_->openDocumentAtPath(path)) {
        return false;
    }
    view_ = window_->activeView();
    canvas_ = window_->imageView();
    QCoreApplication::processEvents();
    return view_ && canvas_;
}

bool HueSaturationControlsTest::openColor(const QColor& color)
{
    QImage image(40, 40, QImage::Format_RGB32);
    image.fill(color);
    return open(image);
}

std::unique_ptr<pictura::AdjustmentDialog> HueSaturationControlsTest::makeDialog()
{
    auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("hue-saturation"), view_,
                                                defaultBlock(), QRect(), window_.get());
    dialog->setCanvasSampling(tools_);
    dialog->show();
    QCoreApplication::processEvents();
    return dialog;
}

void HueSaturationControlsTest::pickAt(const QPointF& imagePos, Qt::KeyboardModifiers mods)
{
    const QPointF local = canvas_->imageToWidget(imagePos);
    const QPointF global = canvas_->mapToGlobal(local);
    QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton,
                      mods);
    QApplication::sendEvent(canvas_, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton,
                        mods);
    QApplication::sendEvent(canvas_, &release);
    QCoreApplication::processEvents();
}

void HueSaturationControlsTest::dragCanvas(const QPointF& start, const QPointF& end,
                                           Qt::KeyboardModifiers mods)
{
    const QPointF from = canvas_->imageToWidget(start);
    const QPointF to = canvas_->imageToWidget(end);
    const auto send = [this, mods](QEvent::Type type, const QPointF& pos, Qt::MouseButton button,
                                   Qt::MouseButtons buttons) {
        QMouseEvent event(type, pos, canvas_->mapToGlobal(pos), button, buttons, mods);
        QApplication::sendEvent(canvas_, &event);
    };
    send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    send(QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
    QCoreApplication::processEvents();
}

bool HueSaturationControlsTest::setupAdjustment()
{
    if (!openColor(QColor(150, 120, 100)) || !view_->add_adjustment(QStringLiteral("hue-saturation"))) {
        return false;
    }
    panel_ = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    layers_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!panel_ || !layers_) {
        return false;
    }
    layers_->setView(view_);
    panel_->setView(view_);
    for (int i = 0; i < pictura::layers_api::rowCount(*view_); ++i) {
        const auto row = pictura::layers_api::rowAt(*view_, i);
        if (row.hasAdjustment && layersTest(*layers_).selectRowForTest(row.path)) {
            panel_->refresh();
            return panel_->pathForTest() == row.path;
        }
    }
    return false;
}

void HueSaturationControlsTest::colorizePreviewsAndApplies()
{
    QVERIFY(openColor(QColor(100, 120, 140)));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();
    {
        const auto dialog = makeDialog();
        auto* colorize = qobject_cast<QCheckBox*>(
            dialog->controlForTest(QStringLiteral("hueSaturationColorize")));
        auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
        auto* saturation = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("saturation")));
        auto* hue = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("hue")));
        QVERIFY(colorize && range && saturation && hue);
        QVERIFY(colorize->isEnabled() && !colorize->isChecked());
        colorize->setChecked(true);
        waitForPreview(*view_);
        QVERIFY(!range->isEnabled());
        QCOMPARE(hue->minimum(), 0);
        QCOMPARE(hue->maximum(), 360);
        saturation->setValue(100);
        waitForPreview(*view_);
        const QRgb preview = view_->composite_argb(5, 5);
        QVERIFY(qRed(preview) > qGreen(preview) && qRed(preview) > qBlue(preview));
        QVERIFY(preview != before);
        dialog->reject();
    }
    QCOMPARE(view_->composite_argb(5, 5), before);
    QCOMPARE(view_->history_count(), history);

    const auto dialog = makeDialog();
    qobject_cast<QCheckBox*>(dialog->controlForTest(QStringLiteral("hueSaturationColorize")))
        ->setChecked(true);
    qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("saturation")))->setValue(100);
    waitForPreview(*view_);
    dialog->accept();
    QVERIFY(view_->composite_argb(5, 5) != before);
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Hue/Saturation"));
}

void HueSaturationControlsTest::colorizeSeedsForegroundHue()
{
    QVERIFY(openColor(QColor(150, 120, 100)));
    const QColor previous = tools_->foreground();
    tools_->setForeground(QColor(0, 0, 255));
    {
        const auto dialog = makeDialog();
        auto* colorize = qobject_cast<QCheckBox*>(
            dialog->controlForTest(QStringLiteral("hueSaturationColorize")));
        auto* hue = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("hue")));
        QVERIFY(colorize && hue);
        colorize->setChecked(true);
        QCOMPARE(hue->value(), 240);
        dialog->reject();
    }
    tools_->setForeground(Qt::black);
    {
        const auto dialog = makeDialog();
        auto* colorize = qobject_cast<QCheckBox*>(
            dialog->controlForTest(QStringLiteral("hueSaturationColorize")));
        auto* hue = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("hue")));
        QVERIFY(colorize && hue);
        colorize->setChecked(true);
        QCOMPARE(hue->value(), 0);
        dialog->reject();
    }
    tools_->setForeground(previous);
}

void HueSaturationControlsTest::propertiesColorizeToggleAndReset()
{
    QVERIFY(setupAdjustment());
    const QRgb before = view_->composite_argb(5, 5);
    const QRgb original = qRgb(150, 120, 100);
    auto* colorize = qobject_cast<QCheckBox*>(panel_->controlForTest(QStringLiteral("colorize")));
    QVERIFY(colorize && !colorize->isChecked());
    colorize->setChecked(true);
    QCoreApplication::processEvents();
    QTRY_VERIFY(panel_->controlForTest(QStringLiteral("colorizeHue")) != nullptr);
    colorize = qobject_cast<QCheckBox*>(panel_->controlForTest(QStringLiteral("colorize")));
    QVERIFY(colorize && colorize->isChecked());
    auto* saturation =
        qobject_cast<QSlider*>(panel_->controlForTest(QStringLiteral("colorizeSaturation")));
    QVERIFY(saturation);
    saturation->setValue(60);
    QCoreApplication::processEvents();
    panel_->commitForTest();
    QVERIFY(view_->composite_argb(5, 5) != before);

    auto* reset = panel_->findChild<QToolButton*>(QStringLiteral("propertiesReset"));
    QVERIFY(reset);
    reset->click();
    QCoreApplication::processEvents();
    QTRY_VERIFY(panel_->controlForTest(QStringLiteral("colorize")) != nullptr);
    colorize = qobject_cast<QCheckBox*>(panel_->controlForTest(QStringLiteral("colorize")));
    QVERIFY(colorize && !colorize->isChecked());
    QVERIFY(panel_->controlForTest(QStringLiteral("colorizeHue")) == nullptr);
    QTRY_COMPARE(view_->composite_argb(5, 5), original);
}

void HueSaturationControlsTest::rangeBarEditsBand()
{
    QVERIFY(openColor(QColor(200, 40, 40)));
    const auto dialog = makeDialog();
    auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
    auto* bar = dialog->findChild<pictura::ColorRangeBar*>(QStringLiteral("hueSaturationRangeBar"));
    QVERIFY(range && bar);
    range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
    QCoreApplication::processEvents();
    const QVector<int> defaultReds{315, 345, 15, 45};
    QCOMPARE(bandOf(*dialog, 0), defaultReds);

    sendBarDrag(bar, 315, 300);
    QVector<int> band = bandOf(*dialog, 0);
    QVERIFY2(qAbs(band[0] - 300) <= 1, qPrintable(QString::number(band[0])));
    QCOMPARE(band[1], 345);
    QCOMPARE(band[2], 15);
    QCOMPARE(band[3], 45);

    sendBarDrag(bar, 15, 30);
    band = bandOf(*dialog, 0);
    QVERIFY(qAbs(band[2] - 30) <= 1);
    QVERIFY(rel360(band[1], band[2]) > 30);
    QCOMPARE(rel360(band[2], band[3]), 30);

    sendBarDrag(bar, 8, 18);
    band = bandOf(*dialog, 0);
    QVERIFY2(qAbs(band[0] - 310) <= 1, qPrintable(QString::number(band[0])));
    QVERIFY(qAbs(band[2] - 40) <= 1);

    sendBarDrag(bar, 100, 240, Qt::ControlModifier);
    band = bandOf(*dialog, 0);
    QVERIFY2(circularDistance(bandMid(band), 240) <= 1,
             qPrintable(QStringLiteral("mid %1").arg(bandMid(band))));
    dialog->reject();
}

void HueSaturationControlsTest::rangeBarOuterHandleCollapsesWithoutWrap()
{
    QVERIFY(openColor(QColor(200, 40, 40)));
    const auto dialog = makeDialog();
    auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
    auto* bar = dialog->findChild<pictura::ColorRangeBar*>(QStringLiteral("hueSaturationRangeBar"));
    QVERIFY(range && bar);
    range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
    QCoreApplication::processEvents();
    const QVector<int> defaultReds{315, 345, 15, 45};
    QCOMPARE(bandOf(*dialog, 0), defaultReds);

    sendBarDrag(bar, 315, 350);
    const QVector<int> leftCollapsed{345, 345, 15, 45};
    QCOMPARE(bandOf(*dialog, 0), leftCollapsed);
    QCOMPARE(bar->band(), leftCollapsed);

    sendBarDrag(bar, 45, 10);
    const QVector<int> rightCollapsed{345, 345, 15, 15};
    QCOMPARE(bandOf(*dialog, 0), rightCollapsed);
    QCOMPARE(bar->band(), rightCollapsed);
    dialog->reject();
}

void HueSaturationControlsTest::rangeBarRenamesMovedRange()
{
    QVERIFY(openColor(QColor(200, 40, 40)));
    const auto dialog = makeDialog();
    auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
    auto* bar = dialog->findChild<pictura::ColorRangeBar*>(QStringLiteral("hueSaturationRangeBar"));
    QVERIFY(range && bar);
    range->setCurrentIndex(range->findText(QStringLiteral("Yellows")));
    QCoreApplication::processEvents();
    QCOMPARE(range->itemText(2), QStringLiteral("Yellows"));
    sendBarDrag(bar, 100, 0, Qt::ControlModifier);
    QCOMPARE(range->itemText(1), QStringLiteral("Reds"));
    QCOMPARE(range->itemText(2), QStringLiteral("Reds 2"));
    dialog->reject();
}

void HueSaturationControlsTest::eyedroppersSetAddAndSubtract()
{
    QImage image(20, 20, QImage::Format_RGB32);
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            image.setPixel(x, y, x < 10 ? qRgb(200, 40, 40) : qRgb(40, 40, 200));
        }
    }
    QVERIFY(open(image));
    const QPointF blue(15.5, 5.5);
    const QPointF red(5.5, 5.5);

    {
        const auto dialog = makeDialog();
        auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
        auto* button = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationEyedropper"));
        QVERIFY(range && button);
        range->setCurrentIndex(range->findText(QStringLiteral("Yellows")));
        QCoreApplication::processEvents();
        button->click();
        pickAt(blue);
        const QVector<int> band = bandOf(*dialog, 1);
        QVERIFY2(circularDistance(bandMid(band), 240) <= 1,
                 qPrintable(QStringLiteral("mid %1").arg(bandMid(band))));
        QCOMPARE(rel360(band[1], band[2]), 30);
        dialog->reject();
    }
    {
        const auto dialog = makeDialog();
        auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
        auto* button = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationAddSample"));
        QVERIFY(range && button);
        range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
        QCoreApplication::processEvents();
        button->click();
        pickAt(blue);
        const QVector<int> band = bandOf(*dialog, 0);
        QCOMPARE(band[1], 240);
        QVERIFY(rel360(band[1], band[2]) > 30);
        dialog->reject();
    }
    {
        const auto dialog = makeDialog();
        auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
        auto* button =
            dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationSubtractSample"));
        QVERIFY(range && button);
        range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
        QCoreApplication::processEvents();
        button->click();
        pickAt(red);
        const QVector<int> band = bandOf(*dialog, 0);
        QVERIFY(band[0] != 315);
        QVERIFY(rel360(band[0], band[1]) < 30);
        dialog->reject();
    }
    {
        const auto dialog = makeDialog();
        auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
        auto* button = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationEyedropper"));
        QVERIFY(range && button);
        range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
        QCoreApplication::processEvents();
        button->click();
        pickAt(blue, Qt::ShiftModifier);
        const QVector<int> band = bandOf(*dialog, 0);
        QVERIFY(rel360(band[1], band[2]) > 30);
        dialog->reject();
    }
    {
        const auto dialog = makeDialog();
        auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
        auto* button = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationEyedropper"));
        QVERIFY(range && button);
        range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
        QCoreApplication::processEvents();
        button->click();
        pickAt(red, Qt::AltModifier);
        const QVector<int> band = bandOf(*dialog, 0);
        QVERIFY(band[0] != 315);
        dialog->reject();
    }
}

// [pps_dialogs]
void HueSaturationControlsTest::samplesThePixelUnderThePointer()
{
    QImage image(20, 20, QImage::Format_RGB32);
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            image.setPixel(x, y, x < 10 || x == 19 ? qRgb(200, 40, 40) : qRgb(40, 40, 200));
        }
    }
    QVERIFY(open(image));
    canvas_->setZoom(8.0, canvas_->imageToWidget(QPointF(10, 10)));
    // The last red pixel before the blue area, then the canvas corner.
    for (const QPointF at : {QPointF(9.8, 5.7), QPointF(19.8, 19.8)}) {
        {
            const auto dialog = makeDialog();
            auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
            auto* button =
                dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationEyedropper"));
            QVERIFY(range && button);
            range->setCurrentIndex(range->findText(QStringLiteral("Yellows")));
            QCoreApplication::processEvents();
            button->click();
            pickAt(at);
            QVERIFY(circularDistance(bandMid(bandOf(*dialog, 1)), 0) <= 1);
            dialog->reject();
        }
        {
            const auto dialog = makeDialog();
            auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
            auto* tool = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationOnImage"));
            QVERIFY(range && tool);
            tool->click();
            pickAt(at);
            QCOMPARE(range->currentText(), QStringLiteral("Reds"));
            dialog->reject();
        }
    }
}

void HueSaturationControlsTest::onImageDragsSaturation()
{
    QVERIFY(openColor(QColor(150, 100, 100)));
    const QRgb before = view_->composite_argb(5, 5);
    const auto dialog = makeDialog();
    auto* tool = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationOnImage"));
    auto* saturation = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("saturation")));
    auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
    QVERIFY(tool && saturation && range);
    tool->click();
    dragCanvas(QPointF(5.5, 5.5), QPointF(35.5, 5.5), Qt::NoModifier);
    QCOMPARE(range->currentText(), QStringLiteral("Reds"));
    QCOMPARE(saturation->value(), 30);
    waitForPreview(*view_);
    QVERIFY(view_->composite_argb(5, 5) != before);
    dialog->reject();
}

void HueSaturationControlsTest::onImageCtrlDragsHue()
{
    QVERIFY(openColor(QColor(200, 40, 40)));
    const auto dialog = makeDialog();
    auto* tool = dialog->findChild<QToolButton*>(QStringLiteral("hueSaturationOnImage"));
    auto* hue = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("hue")));
    auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
    QVERIFY(tool && hue && range);
    tool->click();
    dragCanvas(QPointF(5.5, 5.5), QPointF(25.5, 5.5), Qt::ControlModifier);
    QCOMPARE(range->currentText(), QStringLiteral("Reds"));
    QCOMPARE(hue->value(), 20);
    dialog->reject();
}

void HueSaturationControlsTest::colorizePresetsApply()
{
    QVERIFY(openColor(QColor(150, 120, 100)));
    const auto dialog = makeDialog();
    auto* preset = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("preset")));
    auto* colorize = qobject_cast<QCheckBox*>(
        dialog->controlForTest(QStringLiteral("hueSaturationColorize")));
    auto* range = qobject_cast<QComboBox*>(dialog->controlForTest(QStringLiteral("range")));
    auto* hue = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("hue")));
    auto* saturation = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("saturation")));
    auto* lightness = qobject_cast<QSpinBox*>(dialog->controlForTest(QStringLiteral("lightness")));
    QVERIFY(preset && colorize && range && hue && saturation && lightness);

    range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
    lightness->setValue(-100);
    waitForPreview(*view_);
    QCOMPARE(lightness->value(), -100);

    const auto choose = [&](const QString& name) {
        const int index = preset->findText(name);
        QVERIFY2(index >= 0, qPrintable(name));
        preset->setCurrentIndex(index);
        emit preset->activated(index);
        QCoreApplication::processEvents();
        waitForPreview(*view_);
    };
    choose(QStringLiteral("Sepia"));
    QVERIFY(colorize->isChecked());
    QCOMPARE(hue->value(), 35);
    QCOMPARE(saturation->value(), 25);
    QVERIFY(!range->isEnabled());

    choose(QStringLiteral("Cyanotype"));
    QVERIFY(colorize->isChecked());
    QCOMPARE(hue->value(), 210);
    QCOMPARE(saturation->value(), 25);

    choose(QStringLiteral("Increase Saturation"));
    QVERIFY(!colorize->isChecked());
    QVERIFY(range->isEnabled());
    QCOMPARE(saturation->value(), 30);
    range->setCurrentIndex(range->findText(QStringLiteral("Reds")));
    QCOMPARE(lightness->value(), 0);
    dialog->reject();
}

PICTURA_QT_TEST_MAIN(HueSaturationControlsTest)
#include "tst_hue_saturation_controls.moc"
