#include <QtTest/QtTest>

#include <optional>

#include "api/document_bridge.h"
#include "icons.h"
#include "image_view.h"
#include "options_bar.h"
#include "panels/brush_preset_picker.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"
#include "tools.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QSizeGrip>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

namespace {

int layoutOrder(QWidget* page, QWidget* widget)
{
    auto* layout = qobject_cast<QHBoxLayout*>(page->layout());
    return layout && widget ? layout->indexOf(widget) : -1;
}

} // namespace

class HealingOptionsTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void controls();
    void brushCursor();
    void rightClickBrushPopup();
    void sampleThenPaint();
    void liveSampledRepair();
    void longRepairKeepsEarlyPatches();
    void unsupportedDepth();
    void patternSource();
    void patternFailure();
    void cloneSourcePrecedence();
    void cloneSourcePresentation();
    void sourceLifetime();
    void sourceSlotsKeepTheirDocuments();
    void sourceCompatibility();
    void replacedSourceRefuses();
    void deeperSourceRefuses();
    void unsupportedNativeOptions();
    void spotSampleAll();
    void sampleScopes();
    void alignedStrokes();
    void sourceLimit();
private:
    std::optional<pictura::test::ScopedStateHome> stateHome_;
};

void HealingOptionsTest::init()
{
    stateHome_.emplace();
    QVERIFY(stateHome_->isValid());
}

void HealingOptionsTest::cleanup()
{
    stateHome_.reset();
}

void HealingOptionsTest::controls()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_options_controls"));
    QVERIFY(f.ok());
    auto* bar = frame->findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    QVERIFY(bar);
    auto* stack = bar->findChild<QStackedWidget*>();
    QVERIFY(stack);
    auto* healing = f.tools->optionsFor<pictura::HealingGroup>(pictura::ToolId::HealingBrush);
    auto* spotHealing = f.tools->optionsFor<pictura::HealingGroup>(pictura::ToolId::SpotHealingBrush);
    QVERIFY(healing && spotHealing && healing == spotHealing);

    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    QWidget* spot = stack->currentWidget();
    auto* spotTool = qobject_cast<QToolButton*>(spot->layout()->itemAt(0)->widget());
    auto* spotTip = spot->findChild<QToolButton*>(QStringLiteral("optionsBrushTip"));
    auto* spotMode = spot->findChild<QComboBox*>(QStringLiteral("optionsSpotHealingMode"));
    auto* spotType = spot->findChild<QComboBox*>(QStringLiteral("optionsSpotHealingType"));
    auto* spotLegacy = spot->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingUseLegacy"));
    auto* all = spot->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    QVERIFY(spotTool && spotTool->menu());
    QVERIFY(spotTip && spotMode && spotType && spotLegacy && all);
    QVERIFY(spot->findChild<QLabel*>(QStringLiteral("optionsSpotHealingModeLabel")));
    QVERIFY(spot->findChild<QLabel*>(QStringLiteral("optionsSpotHealingTypeLabel")));
    QVERIFY(layoutOrder(spot, spotTool) < layoutOrder(spot, spotTip));
    QVERIFY(layoutOrder(spot, spotTip) < layoutOrder(spot, spotMode));
    QVERIFY(layoutOrder(spot, spotMode) < layoutOrder(spot, spotType));
    QVERIFY(layoutOrder(spot, spotType) < layoutOrder(spot, spotLegacy));
    QVERIFY(layoutOrder(spot, spotLegacy) < layoutOrder(spot, all));
    for (const char* name : {"Normal", "Replace", "Multiply", "Screen", "Darken", "Lighten", "Color", "Luminosity"}) {
        QVERIFY2(spotMode->findText(QString::fromLatin1(name)) >= 0, name);
    }
    QVERIFY(spotType->findText(QStringLiteral("Proximity Match")) >= 0);
    QVERIFY(spotType->findText(QStringLiteral("Create Texture")) >= 0);
    QVERIFY(spotType->findText(QStringLiteral("Content-Aware")) >= 0);
    QVERIFY(spotLegacy->isChecked());
    QVERIFY(!all->isChecked());
    spotMode->setCurrentIndex(1);
    spotType->setCurrentIndex(1);
    spotLegacy->setChecked(false);
    all->setChecked(true);
    QCOMPARE(spotHealing->get().spotMode, 1);
    QCOMPARE(spotHealing->get().spotType, 1);
    QVERIFY(!spotHealing->get().spotUseLegacy);
    QVERIFY(spotHealing->get().spotSampleAll);

    frame->setActiveTool(pictura::ToolId::HealingBrush);
    QWidget* heal = stack->currentWidget();
    auto* healTool = qobject_cast<QToolButton*>(heal->layout()->itemAt(0)->widget());
    auto* tip = heal->findChild<QToolButton*>(QStringLiteral("optionsBrushTip"));
    auto* sourceIcon = heal->findChild<QToolButton*>(QStringLiteral("optionsHealingSourceIcon"));
    auto* mode = heal->findChild<QComboBox*>(QStringLiteral("optionsHealingMode"));
    auto* source = heal->findChild<QWidget*>(QStringLiteral("optionsHealingSource"));
    auto* sampled = heal->findChild<QToolButton*>(QStringLiteral("optionsHealingSourceSampled"));
    auto* patternSource = heal->findChild<QToolButton*>(QStringLiteral("optionsHealingSourcePattern"));
    auto* pattern = heal->findChild<QWidget*>(QStringLiteral("optionsHealingPattern"));
    auto* aligned = heal->findChild<QCheckBox*>(QStringLiteral("optionsHealingAligned"));
    auto* legacy = heal->findChild<QCheckBox*>(QStringLiteral("optionsHealingUseLegacy"));
    auto* sampleLabel = heal->findChild<QLabel*>(QStringLiteral("optionsHealingSampleLabel"));
    auto* sample = heal->findChild<QComboBox*>(QStringLiteral("optionsHealingSample"));
    auto* ignore = heal->findChild<QToolButton*>(QStringLiteral("optionsHealingIgnoreAdjustments"));
    auto* angle = heal->findChild<QSpinBox*>(QStringLiteral("optionsHealingAngle"));
    auto* pressure = heal->findChild<QToolButton*>(QStringLiteral("optionsHealingPressureSize"));
    auto* diffusion = heal->findChild<QSpinBox*>(QStringLiteral("optionsHealingDiffusion"));
    QVERIFY(healTool && healTool->menu());
    QVERIFY(tip && sourceIcon && mode && source && sampled && patternSource && pattern && aligned
            && legacy && sampleLabel && sample && ignore && angle && pressure && diffusion);
    QVERIFY(heal->findChild<QLabel*>(QStringLiteral("optionsHealingModeLabel")));
    QVERIFY(heal->findChild<QLabel*>(QStringLiteral("optionsHealingSourceLabel")));
    QVERIFY(layoutOrder(heal, healTool) < layoutOrder(heal, tip));
    QVERIFY(layoutOrder(heal, tip) < layoutOrder(heal, sourceIcon));
    QVERIFY(layoutOrder(heal, sourceIcon) < layoutOrder(heal, mode));
    QVERIFY(layoutOrder(heal, mode) < layoutOrder(heal, source));
    QVERIFY(layoutOrder(heal, source) < layoutOrder(heal, pattern));
    QVERIFY(layoutOrder(heal, pattern) < layoutOrder(heal, aligned));
    QVERIFY(layoutOrder(heal, aligned) < layoutOrder(heal, legacy));
    QVERIFY(layoutOrder(heal, legacy) < layoutOrder(heal, sample));
    QVERIFY(layoutOrder(heal, sample) < layoutOrder(heal, ignore));
    QVERIFY(layoutOrder(heal, ignore) < layoutOrder(heal, angle));
    QVERIFY(layoutOrder(heal, angle) < layoutOrder(heal, pressure));
    QVERIFY(layoutOrder(heal, pressure) < layoutOrder(heal, diffusion));
    QVERIFY(!sourceIcon->icon().isNull());
    QVERIFY(!sourceIcon->toolTip().isEmpty());
    QVERIFY(!ignore->icon().isNull());
    QVERIFY(!pressure->icon().isNull());
    QVERIFY(!diffusion->isEnabled());
    QCOMPARE(diffusion->minimum(), 1);
    QCOMPARE(diffusion->maximum(), 7);
    QVERIFY(sampled->isChecked() && !patternSource->isChecked());
    QVERIFY(!pattern->isEnabled());
    QVERIFY(aligned->isChecked());
    QVERIFY(legacy->isChecked());
    QVERIFY(!ignore->isEnabled());
    for (const char* name : {"Current Layer", "Current And Below", "All Layers"}) {
        QVERIFY2(sample->findText(QString::fromLatin1(name)) >= 0, name);
    }
    for (const char* name : {"Normal", "Replace", "Multiply", "Screen", "Darken", "Lighten", "Color", "Luminosity"}) {
        QVERIFY2(mode->findText(QString::fromLatin1(name)) >= 0, name);
    }
    patternSource->click();
    QCOMPARE(healing->get().source, 1);
    QVERIFY(pattern->isEnabled());
    QVERIFY(patternSource->isChecked() && !sampled->isChecked());
    sampled->click();
    QCOMPARE(healing->get().source, 0);
    QVERIFY(!pattern->isEnabled());
    sample->setCurrentIndex(2);
    QVERIFY(ignore->isEnabled());
    ignore->setChecked(true);
    sample->setCurrentIndex(1);
    QVERIFY(!ignore->isEnabled());
    sample->setCurrentIndex(2);
    QVERIFY(ignore->isEnabled());
    mode->setCurrentIndex(2);
    aligned->setChecked(false);
    legacy->setChecked(false);
    QVERIFY(diffusion->isEnabled());
    diffusion->setValue(7);
    QCOMPARE(healing->get().diffusion, 7);
    legacy->setChecked(true);
    QVERIFY(!diffusion->isEnabled());
    legacy->setChecked(false);
    QCOMPARE(diffusion->value(), 7);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HealingBrush);
    QVERIFY(paint);
    angle->setValue(35);
    QCOMPARE(paint->tipAngle(), 35);
    paint->setTipAngle(-20);
    QCOMPARE(angle->value(), -20);
    pressure->setChecked(true);
    QVERIFY(paint->pressureSize());
    paint->setPressureSize(false);
    QVERIFY(!pressure->isChecked());
    QCOMPARE(healing->get().mode, 2);
    QVERIFY(!healing->get().aligned);
    QVERIFY(!healing->get().useLegacy);
    QVERIFY(healing->get().ignoreAdjustments);
    QCOMPARE(healing->get().sample, 2);
    patternSource->click();
    QCOMPARE(healing->get().source, 1);

    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    QCOMPARE(spotMode->currentIndex(), 1);
    QCOMPARE(spotType->currentIndex(), 1);
    QVERIFY(!spotLegacy->isChecked());
    QVERIFY(all->isChecked());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    QCOMPARE(mode->currentIndex(), 2);
    QVERIFY(patternSource->isChecked());
    QVERIFY(!aligned->isChecked());
    QVERIFY(!legacy->isChecked());
    QCOMPARE(sample->currentIndex(), 2);
    QVERIFY(ignore->isEnabled());
    QVERIFY(ignore->isChecked());
}

void HealingOptionsTest::brushCursor()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_brush_cursor"));
    QVERIFY(f.ok());
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint);
    const QPointF hover(30.0, 30.0);
    for (pictura::ToolId tool : {pictura::ToolId::SpotHealingBrush, pictura::ToolId::HealingBrush}) {
        frame->setActiveTool(tool);
        paint->setSize(18);
        f.canvas->mouseMoved(hover);
        QCoreApplication::processEvents();
        QVERIFY2(f.canvas->hasBrushOutline(), "healing tool draws a brush-size ring");
        QCOMPARE(f.canvas->brushOutlineDiameterForTest(), 18.0);
        QCOMPARE(f.canvas->brushOutlineImagePos(), hover);
        QCOMPARE(f.canvas->cursor().shape(), Qt::BlankCursor);
        paint->setSize(34);
        f.canvas->mouseMoved(hover);
        QCOMPARE(f.canvas->brushOutlineDiameterForTest(), 34.0);
        QCOMPARE(f.canvas->cursor().shape(), Qt::BlankCursor);
    }
}

void HealingOptionsTest::rightClickBrushPopup()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_brush_popup"));
    QVERIFY(f.ok());
    frame->show();
    QCoreApplication::processEvents();
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint);
    for (pictura::ToolId tool : {pictura::ToolId::SpotHealingBrush, pictura::ToolId::HealingBrush}) {
        frame->setActiveTool(tool);
        paint->setSize(52);
        paint->setHardness(100);
        paint->setSpacing(25);
        paint->setTipAngle(0);
        paint->setRoundness(100);
        paint->setPressureSize(false);
        QSignalSpy requested(f.tools, &pictura::ToolController::brushPickerRequested);
        QVERIFY(f.tools->routeCanvasContextMenu(f.canvas, QPointF(30, 30), QPoint(80, 80)));
        QCOMPARE(requested.count(), 1);
        auto* picker = frame->findChild<pictura::BrushPresetPicker*>();
        QVERIFY(picker != nullptr);
        QVERIFY(picker->isVisible());
        auto* size = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerSize"));
        auto* hardness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"));
        auto* spacing = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserSpacing"));
        auto* spacingSlider = picker->findChild<QSlider*>(QStringLiteral("brushPickerSpacingSlider"));
        auto* angle = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserAngle"));
        auto* roundness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserRoundness"));
        auto* pressure = picker->findChild<QComboBox*>(QStringLiteral("brushPickerSizePressure"));
        auto* warning = picker->findChild<QLabel*>(QStringLiteral("brushPickerPressureWarning"));
        auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
        QVERIFY(size && hardness && spacing && spacingSlider && angle && roundness && pressure
                && warning && grid);
        QVERIFY(size->isVisible() && hardness->isVisible() && spacing->isVisible()
                && spacingSlider->isVisible() && angle->isVisible() && roundness->isVisible()
                && pressure->isVisible());
        QVERIFY(!grid->isVisible());
        QCOMPARE(size->value(), 52);
        QCOMPARE(hardness->value(), 100);
        QCOMPARE(spacing->value(), 25);
        QCOMPARE(angle->value(), 0);
        QCOMPARE(roundness->value(), 100);
        QCOMPARE(pressure->currentIndex(), 0);
        QVERIFY(pressure->findText(QStringLiteral("Pen Pressure")) >= 0);
        size->setValue(37);
        QCOMPARE(paint->size(), 37);
        hardness->setValue(64);
        QCOMPARE(paint->hardness(), 64);
        spacing->setValue(40);
        QCOMPARE(paint->spacing(), 40);
        spacingSlider->setValue(55);
        QCOMPARE(paint->spacing(), 55);
        angle->setValue(-25);
        QCOMPARE(paint->tipAngle(), -25);
        roundness->setValue(70);
        QCOMPARE(paint->roundness(), 70);
        pressure->setCurrentIndex(pressure->findText(QStringLiteral("Pen Pressure")));
        if (tool == pictura::ToolId::HealingBrush) {
            const auto* healing = f.tools->optionsFor<pictura::HealingGroup>(tool);
            QVERIFY(healing);
            QCOMPARE(healing->get().sizeInput, int(pictura::HealingOptions::PenPressure));
            const int dial = pressure->findText(QStringLiteral("Dial"));
            const int wheel = pressure->findText(QStringLiteral("Stylus Wheel"));
            QVERIFY(dial >= 0 && wheel >= 0);
            QVERIFY(!(pressure->model()->flags(pressure->model()->index(dial, 0)) & Qt::ItemIsEnabled));
            pressure->setCurrentIndex(wheel);
            QCOMPARE(healing->get().sizeInput, int(pictura::HealingOptions::StylusWheel));
            QVERIFY(warning->isVisible() == !f.tools->hasTabletWheel());
            pressure->setCurrentIndex(pressure->findText(QStringLiteral("Pen Pressure")));
        } else {
            QVERIFY(paint->pressureSize());
        }
        QVERIFY(warning->isVisible() == !f.tools->hasTabletPressure());
        if (!f.tools->hasTabletPressure()) {
            QVERIFY(!warning->toolTip().isEmpty());
        }
        paint->setSize(21);
        QCOMPARE(size->value(), 21);
        paint->setSpacing(33);
        QCOMPARE(spacing->value(), 33);
        QCOMPARE(spacingSlider->value(), 33);

        QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
        QCoreApplication::sendEvent(picker, &escape);
        QVERIFY(!picker->isVisible());

        QVERIFY(f.tools->routeCanvasContextMenu(f.canvas, QPointF(30, 30), QPoint(80, 80)));
        QVERIFY(picker->isVisible());
        const QPoint outside =
            picker->mapToGlobal(QPoint(picker->width() + 40, picker->height() + 40));
        QMouseEvent press(QEvent::MouseButtonPress, f.canvas->mapFromGlobal(outside), outside,
                          Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QSignalSpy pressSpy(f.canvas, &pictura::ImageView::mousePressed);
        QCoreApplication::sendEvent(f.canvas, &press);
        QCOMPARE(pressSpy.count(), 1);
        QVERIFY(!picker->isVisible());
        QMouseEvent release(QEvent::MouseButtonRelease, f.canvas->mapFromGlobal(outside), outside,
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(f.canvas, &release);
    }
}

void HealingOptionsTest::liveSampledRepair()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(128, 128, QImage::Format_RGB32);
    image.fill(Qt::gray);
    for (int y = 8; y < 48; ++y) {
        for (int x = 8; x < 48; ++x) {
            image.setPixel(x, y, (x / 4 + y / 4) % 2 ? qRgb(48, 48, 48) : qRgb(224, 224, 224));
        }
    }
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_live_sample"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HealingBrush);
    QVERIFY(paint);
    paint->setSize(16);
    paint->setHardness(100);
    paint->setSpacing(25);
    const int history = f.view->history_index();
    const QRgb original = f.view->sample_argb(90, 90);
    f.drag({QPointF(24, 24)}, Qt::AltModifier);
    f.canvas->mousePressed(QPointF(90, 90), Qt::LeftButton, Qt::NoModifier);
    const QImage first = f.canvas->healingPreviewForTest(QPoint(90, 90));
    QVERIFY(!first.isNull());
    bool texture = false;
    for (int y = 0; y < first.height(); ++y)
        for (int x = 0; x < first.width(); ++x)
            texture |= qAlpha(first.pixel(x, y)) && first.pixel(x, y) != original;
    QVERIFY(texture);
    f.canvas->mouseMoved(QPointF(102, 90));
    const QImage next = f.canvas->healingPreviewForTest(QPoint(90, 90));
    QVERIFY(!next.isNull() && next != first);
    QCOMPARE(f.view->history_index(), history);
    QCOMPARE(f.view->sample_argb(90, 90), original);
    QVERIFY(f.tools->handleEscape());
    f.canvas->mouseReleased(QPointF(102, 90));
    QVERIFY(f.canvas->healingPreviewForTest(QPoint(90, 90)).isNull());
    QCOMPARE(f.view->history_index(), history);
    f.canvas->mousePressed(QPointF(90, 90), Qt::LeftButton, Qt::NoModifier);
    QVERIFY(!f.canvas->healingPreviewForTest(QPoint(90, 90)).isNull());
    frame->setActiveTool(pictura::ToolId::Move);
    QVERIFY(f.canvas->healingPreviewForTest(QPoint(90, 90)).isNull());
    QCOMPARE(f.view->history_index(), history);
    QCOMPARE(f.view->sample_argb(90, 90), original);
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    f.drag({QPointF(24, 24)}, Qt::AltModifier);
    f.drag({QPointF(90, 90), QPointF(102, 90)});
    QVERIFY(f.canvas->healingPreviewForTest(QPoint(90, 90)).isNull());
    QVERIFY(f.committedOnce(history, "Healing Brush"));
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->sample_argb(90, 90), original);
}

void HealingOptionsTest::longRepairKeepsEarlyPatches()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(600, 128, QImage::Format_RGB32);
    image.fill(Qt::gray);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_long_stroke"));
    QVERIFY(f.ok());
    QImage patch(8, 8, QImage::Format_RGB32);
    patch.fill(Qt::red);
    for (int x = 0; x < 550; ++x) {
        f.canvas->appendHealingPreview(QRect(x, 12, 8, 8), patch);
    }
    QVERIFY(!f.canvas->healingPreviewForTest(QPoint(0, 12)).isNull());
    QVERIFY(!f.canvas->healingPreviewForTest(QPoint(556, 12)).isNull());
    QVERIFY(f.canvas->healingPreviewForTest(QPoint(0, 20)).isNull());
    f.canvas->clearHealingPreview();
    QVERIFY(f.canvas->healingPreviewForTest(QPoint(0, 12)).isNull());
}

void HealingOptionsTest::sampleThenPaint()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_sample_then_paint"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = f.view->history_index();
    f.drag({QPointF(40, 30)});
    QCOMPARE(f.view->history_index(), before);
    f.drag({QPointF(10, 10)}, Qt::AltModifier);
    f.drag({QPointF(40, 30)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
}

void HealingOptionsTest::unsupportedDepth()
{
    for (int depth : {16, 32}) {
        for (auto tool : {pictura::ToolId::SpotHealingBrush, pictura::ToolId::HealingBrush}) {
            auto frame = pictura::test::makeMainWindow();
            QVERIFY(frame);
            QImage seed(40, 40, QImage::Format_RGB32);
            seed.fill(Qt::white);
            paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_depth"));
            QVERIFY(f.ok());
            QVERIFY(pictura::create_document(*f.view, 40, 40, QStringLiteral("rgb"), depth,
                                             0xffffffu, false, 72.0, false));
            QCOMPARE(f.view->document_depth_bits(), depth);
            const int before = f.view->history_index();
            const QRgb pixel = f.view->sample_argb(20, 20);
            frame->setActiveTool(pictura::ToolId::Move);
            frame->setActiveTool(tool);
            if (depth == 32) {
                QVERIFY(!pictura::toolAllowedForDocument(tool, f.view));
                QCOMPARE(f.tools->activeTool(), pictura::ToolId::Move);
            } else {
                QCOMPARE(f.tools->activeTool(), tool);
                QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
                f.drag({QPointF(20, 20)});
                QVERIFY(!refused.isEmpty());
            }
            QCOMPARE(f.view->history_index(), before);
            QCOMPARE(f.view->sample_argb(20, 20), pixel);
        }
    }
}

void HealingOptionsTest::patternSource()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_pattern"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* source = frame->findChild<QToolButton*>(QStringLiteral("optionsHealingSourcePattern"));
    auto* pattern = frame->findChild<QToolButton*>(QStringLiteral("optionsHealingPatternSwatch"));
    QVERIFY(source && pattern);
    frame->show();
    source->click();
    pattern->click();
    auto* popup = frame->findChild<QDialog*>(QStringLiteral("healingPatternPopup"));
    QVERIFY(popup && popup->isVisible());
    auto* tiles = popup->findChild<QListWidget*>(QStringLiteral("healingBuiltinPatterns"));
    auto* grip = popup->findChild<QSizeGrip*>(QStringLiteral("healingPatternResizeGrip"));
    QVERIFY(tiles && tiles->count() > 0 && grip && grip->isVisible());
    const QSize initial = popup->size();
    popup->resize(initial + QSize(40, 30));
    QCOMPARE(popup->size(), initial + QSize(40, 30));
    const auto* tile = tiles->item(0);
    QVERIFY(tile->text().isEmpty());
    QVERIFY(!tile->icon().isNull());
    QVERIFY(!tile->data(Qt::AccessibleTextRole).toString().isEmpty());
    QCOMPARE(tile->data(Qt::AccessibleTextRole).toString(), tile->toolTip());
    const int expected = tile->data(Qt::UserRole).toInt();
    QCoreApplication::processEvents();
    QTest::mouseClick(tiles->viewport(), Qt::LeftButton, Qt::NoModifier,
                      tiles->visualItemRect(tile).center());
    QVERIFY(!popup->isVisible());
    const auto* healing = f.tools->optionsFor<pictura::HealingGroup>(pictura::ToolId::HealingBrush);
    QVERIFY(healing);
    QCOMPARE(healing->get().pattern, expected);
    QVERIFY(healing->get().patternPreset.isEmpty());
    const int before = f.view->history_index();
    QList<QRgb> original;
    for (int y = 24; y < 36; ++y)
        for (int x = 24; x < 36; ++x)
            original.append(f.view->sample_argb(x, y));
    f.drag({QPointF(30, 30)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
    QList<QRgb> healed;
    for (int y = 24; y < 36; ++y)
        for (int x = 24; x < 36; ++x)
            healed.append(f.view->sample_argb(x, y));
    QVERIFY(healed != original);
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->history_index(), before);
    QList<QRgb> restored;
    for (int y = 24; y < 36; ++y)
        for (int x = 24; x < 36; ++x)
            restored.append(f.view->sample_argb(x, y));
    QCOMPARE(restored, original);
}

void HealingOptionsTest::patternFailure()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_no_pattern"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* source = frame->findChild<QToolButton*>(QStringLiteral("optionsHealingSourcePattern"));
    QVERIFY(source);
    source->click();
    auto* healing = f.tools->optionsFor<pictura::HealingGroup>(pictura::ToolId::HealingBrush);
    QVERIFY(healing);
    auto options = healing->get();
    options.pattern = -1;
    options.patternPreset.clear();
    healing->set(options);
    const int before = f.view->history_index();
    const QRgb pixel = f.view->sample_argb(30, 30);
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(30, 30), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::cloneSourcePrecedence()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_clone_source"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    frame->show();
    QCoreApplication::processEvents();
    auto* sourceSlots = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
    QVERIFY(sourceSlots);
    const int before = f.view->history_index();
    const QColor foreground = f.tools->foreground();
    // Zoomed in, a whole widget coordinate near a pixel's middle stays inside it.
    f.canvas->setZoom(3.0, f.canvas->imageToWidget(QPointF(32, 32)));
    const auto sample = f.canvas->imageToWidget(QPointF(10.5, 10.5)).toPoint();
    QTest::keyPress(f.canvas, Qt::Key_Alt);
    QCOMPARE(f.canvas->cursor().shape(), pictura::cursor(Qt::CrossCursor).shape());
    QTest::mouseClick(f.canvas, Qt::LeftButton, Qt::AltModifier, sample);
    QTest::keyRelease(f.canvas, Qt::Key_Alt);
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.tools->foreground(), foreground);
    QVERIFY(sourceSlots->active().healingView() == f.view);
    QCOMPARE(sourceSlots->active().source, QPoint(10, 10));

    auto* pattern = frame->findChild<QToolButton*>(QStringLiteral("optionsHealingSourcePattern"));
    auto* sampled = frame->findChild<QToolButton*>(QStringLiteral("optionsHealingSourceSampled"));
    QVERIFY(pattern && sampled);
    pattern->click();
    QTest::mouseClick(f.canvas, Qt::LeftButton, Qt::AltModifier,
                      f.canvas->imageToWidget(QPointF(20, 20)).toPoint());
    QCOMPARE(sourceSlots->active().source, QPoint(10, 10));
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.tools->foreground(), foreground);
    sampled->click();
    f.drag({QPointF(40, 30)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
}

void HealingOptionsTest::cloneSourcePresentation()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::white);
    paint_fixture::Fixture f(*frame, seed, QStringLiteral("healing_clone_presentation"));
    QVERIFY(f.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    frame->resize(1200, 760);
    frame->show();

    const QString name = QStringLiteral("cloneSourcePanel");
    auto* button = frame->findChild<QToolButton*>(QStringLiteral("optionsHealingSourceIcon"));
    auto* column = frame->columnForPanel(name);
    auto* panel = frame->findChild<QWidget*>(name);
    QVERIFY(button && column && panel);
    auto* group = column->groupForPanel(name);
    QVERIFY(group);
    column->setRailMode(false);
    group->setCollapsedToIcons(false);
    column->showPanel(name, false);
    button->click();
    QVERIFY(column->isPanelVisible(name));
    QCOMPARE(group->currentPanelName(), name);
    button->click();
    QVERIFY(column->isPanelVisible(name));
    QCOMPARE(frame->findChildren<QWidget*>(name).size(), 1);

    column->setRailMode(true);
    button->click();
    QVERIFY(column->iconFlyoutVisibleForTest());
    QCOMPARE(column->iconFlyoutGroupForTest(), group);
    QVERIFY(group->isAncestorOf(panel));
    button->click();
    QVERIFY(!column->iconFlyoutVisibleForTest());
}

void HealingOptionsTest::sourceLifetime()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage source(64, 64, QImage::Format_RGB32);
    source.fill(Qt::white);
    for (int y = 4; y < 20; ++y)
        for (int x = 4; x < 20; ++x)
            if ((x + y) % 2 == 0) source.setPixel(x, y, qRgb(30, 30, 30));
    paint_fixture::Fixture a(*frame, source, QStringLiteral("healing_source_document"));
    QVERIFY(a.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    a.drag({QPointF(12, 12)}, Qt::AltModifier);
    QImage destination(64, 64, QImage::Format_RGB32);
    destination.fill(Qt::white);
    paint_fixture::Fixture b(*frame, destination, QStringLiteral("healing_target_document"));
    QVERIFY(b.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = b.view->history_index();
    b.drag({QPointF(40, 40)});
    QVERIFY(b.committedOnce(before, "Healing Brush"));
    bool hasTexture = false;
    for (int y = 36; y < 44; ++y)
        for (int x = 36; x < 44; ++x)
            hasTexture |= b.view->sample_argb(x, y) != qRgb(255, 255, 255);
    QVERIFY(hasTexture);
    QVERIFY(frame->closeDocument(a.doc, false));
    const int after = b.view->history_index();
    QSignalSpy refused(b.tools, &pictura::ToolController::pixelEditRefused);
    b.drag({QPointF(45, 45)});
    QCOMPARE(b.view->history_index(), after);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::sourceSlotsKeepTheirDocuments()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);

    QImage plain(64, 64, QImage::Format_RGB32);
    plain.fill(qRgb(128, 128, 128));
    QImage firstDonor = plain;
    firstDonor.setPixel(10, 12, qRgb(240, 240, 240));
    paint_fixture::Fixture first(*frame, firstDonor, QStringLiteral("healing_slot_first"));
    QVERIFY(first.ok());
    auto* sourceSlots = first.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::HealingBrush);
    QVERIFY(sourceSlots);
    sourceSlots->setSlot(0);
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    first.drag({QPointF(12, 12)}, Qt::AltModifier);

    QImage secondDonor = plain;
    secondDonor.setPixel(14, 12, qRgb(240, 240, 240));
    paint_fixture::Fixture second(*frame, secondDonor, QStringLiteral("healing_slot_second"));
    QVERIFY(second.ok());
    sourceSlots->setSlot(1);
    frame->setActiveTool(pictura::ToolId::CloneStamp);
    second.drag({QPointF(12, 12)}, Qt::AltModifier);

    paint_fixture::Fixture target(*frame, plain, QStringLiteral("healing_slot_target"));
    QVERIFY(target.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* paint = target.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HealingBrush);
    QVERIFY(paint);
    paint->setSize(10);
    paint->setHardness(100);

    int before = target.view->history_index();
    target.drag({QPointF(24, 40)});
    QVERIFY(target.committedOnce(before, "Healing Brush"));
    QVERIFY(qRed(target.view->sample_argb(26, 40)) > 200);
    QVERIFY(qRed(target.view->sample_argb(22, 40)) < 160);

    sourceSlots->setSlot(0);
    before = target.view->history_index();
    target.drag({QPointF(40, 40)});
    QVERIFY(target.committedOnce(before, "Healing Brush"));
    QVERIFY(qRed(target.view->sample_argb(38, 40)) > 200);
    QVERIFY(qRed(target.view->sample_argb(42, 40)) < 160);

    QVERIFY(frame->closeDocument(second.doc, false));
    QCOMPARE(sourceSlots->active().healingView(), first.view);
    // Re-anchor to the original sample at the new destination without Alt-clicking.
    auto* aligned = frame->findChild<QCheckBox*>(QStringLiteral("optionsHealingAligned"));
    QVERIFY(aligned);
    aligned->setChecked(false);
    before = target.view->history_index();
    target.drag({QPointF(40, 24)});
    QVERIFY(target.committedOnce(before, "Healing Brush"));
    QVERIFY(qRed(target.view->sample_argb(38, 24)) > 200);

    sourceSlots->setSlot(1);
    QVERIFY(!sourceSlots->active().healingView());
    QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
    before = target.view->history_index();
    target.drag({QPointF(24, 24)});
    QCOMPARE(target.view->history_index(), before);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::sourceCompatibility()
{
    for (const QString& mode : {QStringLiteral("grayscale"), QStringLiteral("cmyk")}) {
        auto frame = pictura::test::makeMainWindow();
        QVERIFY(frame);
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::white);
        paint_fixture::Fixture a(*frame, image, QStringLiteral("healing_different_source"));
        QVERIFY(a.ok());
        QVERIFY(pictura::create_document(*a.view, 64, 64, mode, 8,
                                         0xffffffu, false, 72.0, false));
        frame->setActiveTool(pictura::ToolId::HealingBrush);
        a.drag({QPointF(12, 12)}, Qt::AltModifier);
        paint_fixture::Fixture b(*frame, image, QStringLiteral("healing_different_target"));
        QVERIFY(b.ok());
        frame->setActiveTool(pictura::ToolId::HealingBrush);
        const int before = b.view->history_index();
        const QRgb pixel = b.view->sample_argb(40, 40);
        QSignalSpy refused(b.tools, &pictura::ToolController::pixelEditRefused);
        b.drag({QPointF(40, 40)});
        QCOMPARE(b.view->history_index(), before);
        QCOMPARE(b.view->sample_argb(40, 40), pixel);
        QVERIFY(!refused.isEmpty());
    }
}

void HealingOptionsTest::unsupportedNativeOptions()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_native_refusal"));
    QVERIFY(f.ok());
    QVERIFY(pictura::create_document(*f.view, 64, 64, QStringLiteral("cmyk"), 8,
                                     0xffffffu, false, 72.0, false));
    const QString layer = f.view->add_layer_in(QString());
    QVERIFY(!layer.isEmpty());
    f.view->set_active_layer(layer);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    auto* all = frame->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    auto* mode = frame->findChild<QComboBox*>(QStringLiteral("optionsSpotHealingMode"));
    QVERIFY(all && mode);
    const int before = f.view->history_index();
    const QRgb pixel = f.view->sample_argb(30, 30);
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    all->setChecked(true);
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(30, 30), pixel);
    QVERIFY(!refused.isEmpty());
    refused.clear();
    all->setChecked(false);
    mode->setCurrentIndex(2);
    f.drag({QPointF(30, 30)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(30, 30), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::spotSampleAll()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 29; y < 35; ++y)
        for (int x = 29; x < 35; ++x) image.setPixel(x, y, qRgb(0, 0, 0));
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_spot_all"));
    QVERIFY(f.ok());
    const QString target = f.view->add_layer_in(QString());
    QVERIFY(!target.isEmpty());
    f.view->set_active_layer(target);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    auto* all = frame->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    QVERIFY(all);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::SpotHealingBrush);
    QVERIFY(paint);
    paint->setSize(10);
    paint->setHardness(100);
    all->setChecked(false);
    const int before = f.view->history_index();
    f.drag({QPointF(32, 32)});
    QCOMPARE(f.view->sample_argb(32, 32), qRgb(0, 0, 0));
    if (f.view->history_index() != before) QVERIFY(f.view->undo());
    all->setChecked(true);
    const int next = f.view->history_index();
    f.drag({QPointF(32, 32)});
    QVERIFY(f.committedOnce(next, "Spot Healing Brush"));
    QVERIFY(qRed(f.view->sample_argb(32, 32)) > 220);
}

void HealingOptionsTest::sampleScopes()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    for (int y = 5; y < 20; ++y)
        for (int x = 5; x < 20; ++x)
            if ((x + y) % 2 == 0) image.setPixel(x, y, qRgb(40, 40, 40));
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_sample_scopes"));
    QVERIFY(f.ok());
    const QString target = f.view->add_layer_in(QString());
    QVERIFY(!target.isEmpty());
    const QString upper = f.view->add_layer_in(QString());
    QVERIFY(!upper.isEmpty());
    f.view->set_active_layer(upper);
    QVERIFY(f.view->begin_paint(0xffff0000u, 0xffffffffu, 6, 100, 100, 0, 100, 100, 25,
                                QStringLiteral("normal"), false, false));
    QVERIFY(f.view->paint_dab(12.0, 12.0, 1.0));
    QVERIFY(f.view->end_paint());
    f.view->set_active_layer(target);
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    auto* sample = frame->findChild<QComboBox*>(QStringLiteral("optionsHealingSample"));
    auto* sourceSlots = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::HealingBrush);
    QVERIFY(sample && sourceSlots);
    f.drag({QPointF(12, 12)}, Qt::AltModifier);
    QCOMPARE(sourceSlots->active().healingView(), f.view);
    const int before = f.view->history_index();
    sample->setCurrentIndex(0);
    f.drag({QPointF(40, 40)});
    const QRgb activeOnly = f.view->sample_argb(40, 40);
    if (f.view->history_index() != before) QVERIFY(f.view->undo());
    f.view->set_active_layer(target);
    sample->setCurrentIndex(1);
    f.drag({QPointF(40, 40)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
    bool hasTexture = false;
    for (int y = 37; y < 44; ++y)
        for (int x = 37; x < 44; ++x)
            hasTexture |= f.view->sample_argb(x, y) != qRgb(255, 255, 255);
    QVERIFY(hasTexture);
    QList<QRgb> below;
    for (int y = 37; y < 44; ++y)
        for (int x = 37; x < 44; ++x) below.append(f.view->sample_argb(x, y));
    QCOMPARE(activeOnly, qRgb(255, 255, 255));
    QVERIFY(f.view->undo());
    QCOMPARE(sourceSlots->active().healingView(), f.view);
    f.view->set_active_layer(target);
    sample->setCurrentIndex(2);
    f.drag({QPointF(40, 40)});
    QVERIFY(f.committedOnce(before, "Healing Brush"));
    QList<QRgb> all;
    for (int y = 37; y < 44; ++y)
        for (int x = 37; x < 44; ++x) all.append(f.view->sample_argb(x, y));
    QVERIFY(all != below);
}

void HealingOptionsTest::alignedStrokes()
{
    auto repair = [](bool keepAligned) {
        auto frame = pictura::test::makeMainWindow();
        if (!frame) return QList<QRgb>();
        QImage image(64, 64, QImage::Format_RGB32);
        image.fill(Qt::white);
        for (int y = 4; y < 26; ++y)
            for (int x = 4; x < 26; ++x)
                if ((x + 2 * y) % 4 == 0) image.setPixel(x, y, qRgb(20, 20, 20));
        paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_aligned"));
        if (!f.ok()) return QList<QRgb>();
        frame->setActiveTool(pictura::ToolId::HealingBrush);
        auto* aligned = frame->findChild<QCheckBox*>(QStringLiteral("optionsHealingAligned"));
        if (!aligned) return QList<QRgb>();
        aligned->setChecked(keepAligned);
        f.drag({QPointF(8, 8)}, Qt::AltModifier);
        const int before = f.view->history_index();
        f.drag({QPointF(30, 30)});
        if (!f.committedOnce(before, "Healing Brush")) return QList<QRgb>();
        f.drag({QPointF(40, 40)});
        if (!f.committedOnce(before + 1, "Healing Brush")) return QList<QRgb>();
        QList<QRgb> pixels;
        for (int y = 36; y < 44; ++y)
            for (int x = 36; x < 44; ++x) pixels.append(f.view->sample_argb(x, y));
        return pixels;
    };
    const auto aligned = repair(true);
    const auto unaligned = repair(false);
    QVERIFY(!aligned.isEmpty());
    QVERIFY(!unaligned.isEmpty());
    QVERIFY(aligned != unaligned);
}

void HealingOptionsTest::sourceLimit()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(40, 40, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture f(*frame, image, QStringLiteral("healing_large_source"));
    QVERIFY(f.ok());
    QVERIFY(pictura::create_document(*f.view, 2049, 2048, QStringLiteral("rgb"), 8,
                                     0xffffffu, false, 72.0, false));
    const QString layer = f.view->add_layer_in(QString());
    QVERIFY(!layer.isEmpty());
    f.view->set_active_layer(layer);
    frame->setActiveTool(pictura::ToolId::SpotHealingBrush);
    auto* all = frame->findChild<QCheckBox*>(QStringLiteral("optionsSpotHealingSampleAll"));
    QVERIFY(all);
    all->setChecked(true);
    const int before = f.view->history_index();
    const QRgb pixel = f.view->sample_argb(20, 20);
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    f.drag({QPointF(20, 20)});
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->sample_argb(20, 20), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::replacedSourceRefuses()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture source(*frame, image, QStringLiteral("healing_replaced_source"));
    QVERIFY(source.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    source.drag({QPointF(12, 12)}, Qt::AltModifier);
    QVERIFY(pictura::create_document(*source.view, 64, 64, QStringLiteral("rgb"), 8,
                                     0xffffffu, false, 72.0, false));
    paint_fixture::Fixture target(*frame, image, QStringLiteral("healing_replaced_target"));
    QVERIFY(target.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = target.view->history_index();
    const QRgb pixel = target.view->sample_argb(40, 40);
    QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
    target.drag({QPointF(40, 40)});
    QCOMPARE(target.view->history_index(), before);
    QCOMPARE(target.view->sample_argb(40, 40), pixel);
    QVERIFY(!refused.isEmpty());
}

void HealingOptionsTest::deeperSourceRefuses()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QImage image(64, 64, QImage::Format_RGB32);
    image.fill(Qt::white);
    paint_fixture::Fixture source(*frame, image, QStringLiteral("healing_deeper_source"));
    QVERIFY(source.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    source.drag({QPointF(12, 12)}, Qt::AltModifier);
    QVERIFY(pictura::convert_image_depth(*source.view, 16));
    paint_fixture::Fixture target(*frame, image, QStringLiteral("healing_deeper_target"));
    QVERIFY(target.ok());
    frame->setActiveTool(pictura::ToolId::HealingBrush);
    const int before = target.view->history_index();
    const QRgb pixel = target.view->sample_argb(40, 40);
    QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
    target.drag({QPointF(40, 40)});
    QCOMPARE(target.view->history_index(), before);
    QCOMPARE(target.view->sample_argb(40, 40), pixel);
    QVERIFY(!refused.isEmpty());
}

PICTURA_QT_TEST_MAIN(HealingOptionsTest)
#include "tst_healing_options.moc"
