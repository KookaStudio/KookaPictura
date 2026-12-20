#include <QtTest/QtTest>

#include "api/layers_api.h"
#include "api/paint_bridge.h"
#include "color_picker_dialog.h"
#include "frame.h"
#include "image_view.h"
#include "icons.h"
#include "panels/brush_preset_picker.h"
#include "panels/layers_panel.h"
#include "panels/numeric_field.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "qt_test_support.h"
#include "options_bar.h"
#include "selftest_paint_fixture.h"
#include "tools.h"
#include "tool_handler.h"
#include "toolbox.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QIcon>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>
#include <memory>
#include <utility>

class MixerBrushTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void sampledSolid();
    void sampledVarying();
    void loadControls();
    void loadSwatchColorPicker();
    void scrubbyLabelsShowCursor();
    void loadEdges();
    void loadUsesTipCoverage();
    void largeLoadRemainsCompact();
    void loadCarry();
    void sampleAllLayers();
    void numericShortcuts();
    void zeroReset();
    void shortcutCollision();
    void shortcutScope();
    void brushPopupOpens();
    void brushPopupEditsLive();
    void brushPopupSizePressureWarning();
    void brushPopupDismisses();
    void optionsBarOrderAndBindings();
    void brushSettingsTogglesRailAndTabs();
    void pressureSizeOverridesPreset();
    void airbrushBuildsUpWhileHeld();
private:
    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::ToolController* tools_ = nullptr;
    pictura::ImageView* canvas_ = nullptr;
};

void MixerBrushTest::init()
{
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    QVERIFY(window_->newDocument(QStringLiteral("Mixer shortcuts"), 40, 40,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    view_ = window_->activeView();
    tools_ = window_->findChild<pictura::ToolController*>();
    canvas_ = window_->imageView();
    QVERIFY(view_ && tools_ && canvas_);
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    window_->show();
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    canvas_->setFocus();
    QVERIFY(canvas_->hasFocus());
}

void MixerBrushTest::cleanup()
{
    if (window_) {
        window_->hide();
        while (window_->activeDocumentIndex() >= 0)
            window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    window_.reset();
    stateHome_.reset();
}

namespace {
QImage twoColourSeed()
{
    QImage seed(40, 40, QImage::Format_ARGB32);
    seed.fill(Qt::white);
    QPainter painter(&seed);
    painter.fillRect(0, 0, 20, 20, Qt::red);
    painter.fillRect(20, 0, 20, 20, Qt::blue);
    return seed;
}

QAction* solidAction(pictura::PicturaMainWindow& window)
{
    auto* bar = window.findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    if (!bar) return nullptr;
    QWidget* page = bar->pageForTest(pictura::ToolId::MixerBrush);
    return page ? page->findChild<QAction*>(QStringLiteral("optionsMixerSolidLoad")) : nullptr;
}

void clickAt(pictura::ImageView* canvas, const QPointF& point, Qt::KeyboardModifiers mods = {})
{
    canvas->mousePressed(point, Qt::LeftButton, int(mods));
    canvas->mouseReleased(point);
}

pictura::OptionsBar* optionsBar(pictura::PicturaMainWindow& window)
{
    return window.findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
}

QWidget* mixerPage(pictura::PicturaMainWindow& window)
{
    auto* bar = optionsBar(window);
    return bar ? bar->pageForTest(pictura::ToolId::MixerBrush) : nullptr;
}

pictura::BrushPresetPicker* openMixerPopup(pictura::PicturaMainWindow& window,
                                           pictura::ToolController* tools,
                                           pictura::ImageView* canvas)
{
    tools->routeCanvasContextMenu(canvas, QPointF(4, 4), QPoint(40, 40));
    return window.findChild<pictura::BrushPresetPicker*>();
}

bool typeNumeric(pictura::NumericField* field, const QString& text)
{
    auto* edit = field ? field->findChild<QLineEdit*>(QStringLiteral("numericEdit")) : nullptr;
    if (!edit) {
        return false;
    }
    edit->setFocus();
    edit->selectAll();
    QTest::keyClicks(edit, text);
    QTest::keyClick(edit, Qt::Key_Return);
    return true;
}
}

void MixerBrushTest::sampledSolid()
{
    paint_fixture::Fixture f(*window_, twoColourSeed(), QStringLiteral("mixer_solid"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(12);
    auto* solid = solidAction(*window_);
    QVERIFY(solid && solid->isCheckable());
    solid->setChecked(true);
    clickAt(f.canvas, QPointF(20, 10), Qt::AltModifier);
    clickAt(f.canvas, QPointF(20, 30));
    QCOMPARE(f.view->sample_argb(18, 30), f.view->sample_argb(22, 30));
    QVERIFY(f.view->sample_argb(18, 30) != 0xffffffffu);
}

void MixerBrushTest::sampledVarying()
{
    paint_fixture::Fixture f(*window_, twoColourSeed(), QStringLiteral("mixer_varying"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(12);
    auto* solid = solidAction(*window_);
    QVERIFY(solid && !solid->isChecked());
    clickAt(f.canvas, QPointF(20, 10), Qt::AltModifier);
    clickAt(f.canvas, QPointF(20, 30));
    QVERIFY(f.view->sample_argb(18, 30) != f.view->sample_argb(22, 30));
}

void MixerBrushTest::loadControls()
{
    auto* solid = solidAction(*window_);
    QVERIFY(solid && solid->isCheckable() && !solid->isChecked());
    solid->trigger();
    QVERIFY(solid->isChecked());
    solid->trigger();
    QVERIFY(!solid->isChecked());
    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    clickAt(canvas_, QPointF(10, 10), Qt::AltModifier);
    QVERIFY(!mixer->get().sampledLoad.isNull());
    tools_->setForeground(Qt::green);
    QCOMPARE(mixer->get().reservoir, QColor(Qt::green));
    QVERIFY(mixer->get().sampledLoad.isNull());
    auto* bar = window_->findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    auto* page = bar->pageForTest(pictura::ToolId::MixerBrush);
    auto* load = page->findChild<QAction*>(QStringLiteral("optionsMixerLoadBrush"));
    auto* clean = page->findChild<QAction*>(QStringLiteral("optionsMixerCleanBrush"));
    QVERIFY(load && clean);
    clickAt(canvas_, QPointF(10, 10), Qt::AltModifier);
    load->trigger();
    QVERIFY(mixer->get().sampledLoad.isNull());
    QCOMPARE(mixer->get().reservoir, QColor(Qt::green));
    clickAt(canvas_, QPointF(10, 10), Qt::AltModifier);
    clean->trigger();
    QVERIFY(mixer->get().sampledLoad.isNull());
    QCOMPARE(mixer->get().reservoir.alpha(), 0);
}

void MixerBrushTest::loadUsesTipCoverage()
{
    QImage seed(40, 40, QImage::Format_ARGB32);
    seed.fill(Qt::transparent);
    QPainter painter(&seed);
    painter.fillRect(6, 6, 8, 2, Qt::red);
    painter.fillRect(26, 6, 8, 2, Qt::red);
    painter.fillRect(26, 9, 8, 2, Qt::blue);
    painter.end();
    paint_fixture::Fixture f(*window_, seed, QStringLiteral("mixer_tip_coverage"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    paint->setSize(12);
    paint->setRoundness(20);
    f.tools->setForeground(Qt::green);
    auto* mixer = f.tools->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    auto* solid = solidAction(*window_);
    QVERIFY(mixer && solid);
    solid->setChecked(true);

    clickAt(f.canvas, QPointF(10, 10), Qt::AltModifier);
    QCOMPARE(mixer->get().reservoir, QColor(Qt::green));
    clickAt(f.canvas, QPointF(30, 10), Qt::AltModifier);
    const QColor sampled = mixer->get().reservoir;
    QCOMPARE(sampled.red(), 0);
    QCOMPARE(sampled.blue(), 255);
    QVERIFY(sampled.alpha() > 0);
}

void MixerBrushTest::largeLoadRemainsCompact()
{
    auto* paint = tools_->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    paint->setSize(160);

    clickAt(canvas_, QPointF(20, 20), Qt::AltModifier);
    const auto load = mixer->get().sampledLoad;
    QCOMPARE(load.size(), QSize(64, 64));
    QCOMPARE(load.pixelColor(32, 32), QColor(Qt::white));
}

void MixerBrushTest::loadCarry()
{
    paint_fixture::Fixture f(*window_, twoColourSeed(), QStringLiteral("mixer_carry"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(12);
    const int history = f.view->history_count();
    clickAt(f.canvas, QPointF(20, 10), Qt::AltModifier);
    QCOMPARE(f.view->history_count(), history);
    clickAt(f.canvas, QPointF(12, 30));
    clickAt(f.canvas, QPointF(28, 30));
    QVERIFY(f.view->sample_argb(10, 30) != f.view->sample_argb(14, 30));
    QVERIFY(f.view->sample_argb(26, 30) != f.view->sample_argb(30, 30));
}

void MixerBrushTest::loadEdges()
{
    QImage seed(40, 40, QImage::Format_ARGB32);
    seed.fill(Qt::transparent);
    QPainter painter(&seed);
    painter.fillRect(0, 0, 5, 5, QColor(255, 0, 0, 128));
    painter.end();
    paint_fixture::Fixture f(*window_, seed, QStringLiteral("mixer_edges"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(12);
    auto* mixer = f.tools->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    auto* solid = solidAction(*window_);
    QVERIFY(mixer && solid);
    solid->setChecked(true);
    auto options = mixer->get();
    options.sampleAllLayers = false;
    mixer->set(options);
    clickAt(f.canvas, QPointF(0, 0), Qt::AltModifier);
    const QColor edge = mixer->get().reservoir;
    QVERIFY(edge.red() > 200 && edge.green() < 30 && edge.blue() < 30);
    QVERIFY(edge.alpha() > 22 && edge.alpha() <= 32); // A quarter tip over half-opaque color.
    options = mixer->get();
    options.sampleAllLayers = true;
    mixer->set(options);
    clickAt(f.canvas, QPointF(0, 0), Qt::AltModifier);
    QCOMPARE(mixer->get().reservoir, edge);
    clickAt(f.canvas, QPointF(30, 30), Qt::AltModifier);
    QCOMPARE(mixer->get().reservoir, edge);
    options = mixer->get();
    options.wet = 0;
    options.flow = 100;
    mixer->set(options);
    clickAt(f.canvas, QPointF(20, 30));
    const int paintedAlpha = qAlpha(f.view->sample_argb(20, 30));
    QVERIFY(paintedAlpha > 0 && paintedAlpha <= edge.alpha());
}

void MixerBrushTest::sampleAllLayers()
{
    QImage seed(160, 90, QImage::Format_RGB32);
    seed.fill(Qt::blue);
    QPainter(&seed).fillRect(80, 0, 80, 90, Qt::red);
    paint_fixture::Fixture f(*window_, seed, QStringLiteral("mixer_sample_all"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(12);
    const auto layer = f.view->add_layer_in(QString());
    QVERIFY(!layer.isEmpty());
    f.view->set_active_layer(layer);
    QCOMPARE(f.view->active_layer_path(), layer);
    auto* mixer = f.tools->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    QVERIFY(mixer);
    auto options = mixer->get();
    options.wet = 100;
    options.mix = 100;
    options.reservoir = Qt::green;
    options.sampleAllLayers = true;
    mixer->set(options);
    const int history = f.view->history_index();
    const QList<QPointF> path{{120, 60}, {20, 20}, {120, 60}};
    f.drag(path);
    QVERIFY(f.committedOnce(history, "Mixer Brush Tool"));
    QCOMPARE(f.view->sample_argb(120, 60), qRgb(255, 0, 0));
    QCOMPARE(f.view->sample_argb(20, 20), qRgb(0, 0, 255));
    QVERIFY(f.view->undo());
    options.sampleAllLayers = false;
    options.reservoir = Qt::green;
    mixer->set(options);
    f.drag(path);
    QVERIFY(f.committedOnce(history, "Mixer Brush Tool"));
    QVERIFY(qGreen(f.view->sample_argb(120, 60)) > 0);
    QVERIFY(qGreen(f.view->sample_argb(20, 20)) > 0);
}

void MixerBrushTest::numericShortcuts()
{
    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    QVERIFY(mixer);
    QTest::keyClick(canvas_, Qt::Key_4);
    QTRY_COMPARE(mixer->get().wet, 40);
    QTest::keyClick(canvas_, Qt::Key_5, Qt::ShiftModifier);
    QTRY_COMPARE(mixer->get().flow, 50);
    QTest::keyClick(canvas_, Qt::Key_7, Qt::AltModifier | Qt::ShiftModifier);
    QTRY_COMPARE(mixer->get().mix, 70);
    auto* bar = window_->findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    QVERIFY(bar);
    auto* page = bar->pageForTest(pictura::ToolId::MixerBrush);
    QVERIFY(page);
    auto* wet = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerWet"));
    auto* flow = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerFlow"));
    auto* mix = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerMix"));
    QVERIFY(wet && flow && mix);
    QCOMPARE(wet->value(), 40.0);
    QCOMPARE(flow->value(), 50.0);
    QCOMPARE(mix->value(), 70.0);
}

void MixerBrushTest::zeroReset()
{
    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    QVERIFY(mixer);
    auto options = mixer->get();
    options.wet = 60;
    options.mix = 70;
    mixer->set(options);
    QTest::keyClick(canvas_, Qt::Key_0);
    QTest::keyClick(canvas_, Qt::Key_0);
    QTRY_COMPARE(mixer->get().wet, 0);
    QCOMPARE(mixer->get().mix, 0);
}

void MixerBrushTest::shortcutCollision()
{
    const QString layer = view_->add_layer_in(QString());
    QVERIFY(!layer.isEmpty());
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->refresh();
    panel->selectPaths({layer}, layer);
    canvas_->setFocus();
    const auto before = pictura::layers_api::rowForPath(*view_, layer);
    const int history = view_->history_count();
    QTest::keyClick(canvas_, Qt::Key_4);
    QTest::keyClick(canvas_, Qt::Key_5, Qt::ShiftModifier);
    QTest::keyClick(canvas_, Qt::Key_7, Qt::AltModifier | Qt::ShiftModifier);
    QTest::keyClick(canvas_, Qt::Key_0);
    QTest::keyClick(canvas_, Qt::Key_0);
    // No signal fires when a shortcut does not queue a delayed layer edit.
    QTest::qWait(600);
    const auto after = pictura::layers_api::rowForPath(*view_, layer);
    QCOMPARE(after.opacity, before.opacity);
    QCOMPARE(after.fill, before.fill);
    QCOMPARE(view_->history_count(), history);
    auto* tree = panel->findChild<QTreeView*>();
    QVERIFY(tree);
    tree->setFocus();
    QTest::keyClick(tree, Qt::Key_0, Qt::ShiftModifier);
    QTest::keyClick(tree, Qt::Key_0, Qt::ShiftModifier);
    QTRY_COMPARE(pictura::layers_api::rowForPath(*view_, layer).fill, 0);
}

void MixerBrushTest::shortcutScope()
{
    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    QVERIFY(mixer);
    const int before = mixer->get().wet;
    QLineEdit edit(window_.get());
    edit.show();
    edit.setFocus();
    QTest::keyClicks(&edit, "45");
    QCOMPARE(edit.text(), QStringLiteral("45"));
    QCOMPARE(mixer->get().wet, before);
    canvas_->setFocus();
    QTest::keyClick(canvas_, Qt::Key_2);
    QCOMPARE(mixer->get().wet, 20);
    window_->setActiveTool(pictura::ToolId::Move);
    QTest::keyClick(canvas_, Qt::Key_8);
    QCOMPARE(mixer->get().wet, 20);
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    QTest::keyClick(canvas_, Qt::Key_3);
    QCOMPARE(mixer->get().wet, 30);
}

void MixerBrushTest::brushPopupOpens()
{
    QSignalSpy requested(tools_, &pictura::ToolController::brushPickerRequested);
    auto* picker = openMixerPopup(*window_, tools_, canvas_);
    QCOMPARE(requested.count(), 1);
    QVERIFY(picker && picker->isVisible());
    auto* preview = picker->findChild<QLabel*>(QStringLiteral("brushPickerPreview"));
    auto* size = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerSize"));
    auto* sizeSlider = picker->findChild<QSlider*>(QStringLiteral("brushPickerSizeSlider"));
    auto* hardness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"));
    auto* spacing = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserSpacing"));
    auto* angle = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserAngle"));
    auto* roundness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserRoundness"));
    auto* sizeControl = picker->findChild<QComboBox*>(QStringLiteral("optionsBackgroundEraseSizeControl"));
    auto* warning = picker->findChild<QLabel*>(QStringLiteral("brushPickerSizePressureWarning"));
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    QVERIFY(preview && size && sizeSlider && hardness && spacing && angle && roundness);
    QVERIFY(sizeControl && warning && grid);
    QVERIFY(preview->isVisible());
    QVERIFY(!preview->pixmap().isNull());
    QVERIFY(size->isVisible());
    QVERIFY(sizeSlider->isVisible());
    QVERIFY(hardness->isVisible());
    QVERIFY(spacing->isVisible());
    QVERIFY(angle->isVisible());
    QVERIFY(roundness->isVisible());
    QVERIFY(sizeControl->isVisible());
    QVERIFY(!warning->isVisible());
    QVERIFY(!grid->isVisible());
    picker->hide();
}

void MixerBrushTest::brushPopupEditsLive()
{
    auto* picker = openMixerPopup(*window_, tools_, canvas_);
    QVERIFY(picker && picker->isVisible());
    auto* paint = tools_->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    QVERIFY(paint);
    auto* size = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerSize"));
    auto* hardness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"));
    auto* spacing = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserSpacing"));
    auto* angle = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserAngle"));
    auto* roundness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserRoundness"));
    QVERIFY(size && hardness && spacing && angle && roundness);
    size->setValue(28);
    hardness->setValue(65);
    spacing->setValue(37);
    angle->setValue(-25);
    roundness->setValue(40);
    QCOMPARE(paint->size(), 28);
    QCOMPARE(paint->hardness(), 65);
    QCOMPARE(paint->spacing(), 37);
    QCOMPARE(paint->tipAngle(), -25);
    QCOMPARE(paint->roundness(), 40);
    paint->setSpacing(18);
    paint->setTipAngle(63);
    paint->setRoundness(85);
    QCOMPARE(spacing->value(), 18);
    QCOMPARE(angle->value(), 63);
    QCOMPARE(roundness->value(), 85);
    picker->hide();
}

void MixerBrushTest::brushPopupSizePressureWarning()
{
    auto* picker = openMixerPopup(*window_, tools_, canvas_);
    QVERIFY(picker && picker->isVisible());
    auto* paint = tools_->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    auto* control = picker->findChild<QComboBox*>(QStringLiteral("optionsBackgroundEraseSizeControl"));
    auto* warning = picker->findChild<QLabel*>(QStringLiteral("brushPickerSizePressureWarning"));
    QVERIFY(paint && control && warning);
    control->setCurrentIndex(1);
    QCOMPARE(paint->dynamics().sizeControl, 2);
    QVERIFY(paint->dynamics().shapeEnabled);
    QVERIFY(warning->isVisible());
    tools_->setTabletPressureAvailable(true);
    control->setCurrentIndex(0);
    control->setCurrentIndex(1);
    QVERIFY(!warning->isVisible());
    control->setCurrentIndex(2);
    QCOMPARE(paint->dynamics().sizeControl, 4);
    QVERIFY(!warning->isVisible());
    control->setCurrentIndex(0);
    QCOMPARE(paint->dynamics().sizeControl, 0);
    picker->hide();
}

void MixerBrushTest::brushPopupDismisses()
{
    auto* picker = openMixerPopup(*window_, tools_, canvas_);
    QVERIFY(picker && picker->isVisible());
    QTest::keyClick(picker, Qt::Key_Escape);
    QVERIFY(!picker->isVisible());
    picker = openMixerPopup(*window_, tools_, canvas_);
    QVERIFY(picker && picker->isVisible());
    const QPoint outside =
        picker->mapToGlobal(QPoint(picker->width() + 40, picker->height() + 40));
    QMouseEvent press(QEvent::MouseButtonPress, canvas_->mapFromGlobal(outside), outside,
                      Qt::RightButton, Qt::RightButton, Qt::NoModifier);
    QCoreApplication::sendEvent(canvas_, &press);
    QVERIFY(!picker->isVisible());
}

void MixerBrushTest::optionsBarOrderAndBindings()
{
    auto* bar = optionsBar(*window_);
    auto* page = mixerPage(*window_);
    QVERIFY(bar && page);
    auto* layout = qobject_cast<QHBoxLayout*>(page->layout());
    QVERIFY(layout);
    QStringList order;
    for (int i = 0; i < layout->count(); ++i) {
        if (auto* widget = layout->itemAt(i)->widget()) {
            if (!widget->objectName().isEmpty()) {
                order << widget->objectName();
            }
        }
    }
    const QStringList expected{
        QStringLiteral("optionsToolPreset-") + pictura::toolIdName(pictura::ToolId::MixerBrush),
        QStringLiteral("optionsToolSeparator"),
        QStringLiteral("optionsBrushTip"),
        QStringLiteral("optionsMixerBrushSettings"),
        QStringLiteral("optionsMixerLoadControls"),
        QStringLiteral("optionsMixerAutoLoad"),
        QStringLiteral("optionsMixerAutoClean"),
        QStringLiteral("optionsMixerPreset"),
        QStringLiteral("optionsMixerWet"),
        QStringLiteral("optionsMixerLoadAmount"),
        QStringLiteral("optionsMixerMix"),
        QStringLiteral("optionsMixerFlow"),
        QStringLiteral("optionsMixerAirbrush"),
        QStringLiteral("optionsMixerAngle"),
        QStringLiteral("optionsMixerRoundness"),
        QStringLiteral("optionsMixerSampleAll"),
        QStringLiteral("optionsMixerPressureSize"),
    };
    QCOMPARE(order, expected);

    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    auto* paint = tools_->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    QVERIFY(mixer && paint);
    auto* wet = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerWet"));
    auto* load = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerLoadAmount"));
    auto* mix = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerMix"));
    auto* flow = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerFlow"));
    auto* angle = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerAngle"));
    auto* roundness = page->findChild<pictura::NumericField*>(QStringLiteral("optionsMixerRoundness"));
    QVERIFY(wet && load && mix && flow && angle && roundness);
    QVERIFY(typeNumeric(wet, QStringLiteral("90")));
    QVERIFY(typeNumeric(load, QStringLiteral("100")));
    QVERIFY(typeNumeric(mix, QStringLiteral("100")));
    QVERIFY(typeNumeric(flow, QStringLiteral("70")));
    QCOMPARE(mixer->get().wet, 90);
    QCOMPARE(mixer->get().load, 100);
    QCOMPARE(mixer->get().mix, 100);
    QCOMPARE(mixer->get().flow, 70);
    QCOMPARE(wet->value(), 90.0);
    QVERIFY(typeNumeric(angle, QStringLiteral("-30")));
    QVERIFY(typeNumeric(roundness, QStringLiteral("40")));
    QCOMPARE(paint->tipAngle(), -30);
    QCOMPARE(paint->roundness(), 40);
    QCOMPARE(angle->value(), -30.0);
    QCOMPARE(roundness->value(), 40.0);

    auto* preset = page->findChild<QComboBox*>(QStringLiteral("optionsMixerPreset"));
    auto* autoLoad = page->findChild<QToolButton*>(QStringLiteral("optionsMixerAutoLoad"));
    auto* autoClean = page->findChild<QToolButton*>(QStringLiteral("optionsMixerAutoClean"));
    auto* sampleAll = page->findChild<QCheckBox*>(QStringLiteral("optionsMixerSampleAll"));
    auto* pressure = page->findChild<QToolButton*>(QStringLiteral("optionsMixerPressureSize"));
    auto* airbrush = page->findChild<QToolButton*>(QStringLiteral("optionsMixerAirbrush"));
    QVERIFY(preset && autoLoad && autoClean && sampleAll && pressure && airbrush);
    QCOMPARE(preset->itemText(0), QStringLiteral("Custom"));
    autoLoad->setChecked(true);
    autoClean->setChecked(true);
    QVERIFY(mixer->get().loadAfterStroke);
    QVERIFY(mixer->get().cleanAfterStroke);
    sampleAll->setChecked(true);
    QVERIFY(mixer->get().sampleAllLayers);
    pressure->setChecked(true);
    QVERIFY(paint->pressureSize());
    QVERIFY(sampleAll->isChecked());
    QVERIFY(mixer->get().sampleAllLayers);
    airbrush->setChecked(true);
    QVERIFY(paint->airbrush());
    paint->setAirbrush(false);
    paint->setPressureSize(false);
    QVERIFY(!airbrush->isChecked());
    QVERIFY(!pressure->isChecked());

    auto* brushSettings = page->findChild<QToolButton*>(QStringLiteral("optionsMixerBrushSettings"));
    auto* loadSwatch = page->findChild<QToolButton*>(QStringLiteral("optionsMixerLoad"));
    auto* chevron = page->findChild<QToolButton*>(QStringLiteral("optionsMixerLoadMenuButton"));
    auto* menu = page->findChild<QMenu*>(QStringLiteral("optionsMixerLoadMenu"));
    QVERIFY(brushSettings && loadSwatch && chevron && menu);
    QVERIFY(!brushSettings->icon().isNull());
    QVERIFY(!autoLoad->icon().isNull());
    QVERIFY(!autoClean->icon().isNull());
    QVERIFY(!pressure->icon().isNull());
    QVERIFY(!airbrush->icon().isNull());
    QVERIFY(!chevron->icon().isNull());
    QCOMPARE(loadSwatch->parentWidget(), chevron->parentWidget());
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("optionsMixerLoadBrush")));
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("optionsMixerCleanBrush")));
    QVERIFY(menu->findChild<QAction*>(QStringLiteral("optionsMixerSolidLoad")));
    chevron->click();
    QVERIFY(menu->isVisible());
    menu->hide();
}

void MixerBrushTest::brushSettingsTogglesRailAndTabs()
{
    const QString name = QStringLiteral("brushPanel");
    auto* column = window_->columnForPanel(name);
    auto* page = mixerPage(*window_);
    QVERIFY(column && page);
    auto* group = column->groupForPanel(name);
    auto* button = page->findChild<QToolButton*>(QStringLiteral("optionsMixerBrushSettings"));
    QVERIFY(group && button);
    column->setRailMode(true);
    button->click();
    QVERIFY(column->iconFlyoutVisibleForTest());
    QCOMPARE(column->iconFlyoutGroupForTest(), group);
    QCOMPARE(group->currentPanelName(), name);
    button->click();
    QVERIFY(!column->iconFlyoutVisibleForTest());
    QVERIFY(column->isPanelVisible(name));

    column->setRailMode(false);
    column->showPanel(name, false);
    button->click();
    QVERIFY(!column->iconFlyoutVisibleForTest());
    QCOMPARE(column->groupForPanel(name), group);
    QCOMPARE(group->currentPanelName(), name);
    QVERIFY(column->isPanelVisible(name));
    button->click();
    QVERIFY(!column->isPanelVisible(name));
}

void MixerBrushTest::loadSwatchColorPicker()
{
    paint_fixture::Fixture f(*window_, twoColourSeed(), QStringLiteral("mixer_color_picker"));
    QVERIFY(f.ok());
    window_->setActiveTool(pictura::ToolId::MixerBrush);
    auto* mixer = f.tools->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    auto* page = mixerPage(*window_);
    QVERIFY(mixer && page);
    auto* load = page->findChild<QToolButton*>(QStringLiteral("optionsMixerLoad"));
    QVERIFY(load);
    f.tools->setForeground(Qt::green);
    clickAt(f.canvas, QPointF(20, 10), Qt::AltModifier);
    const pictura::MixerOptions prior = mixer->get();
    QVERIFY(!prior.sampledLoad.isNull());
    const int history = f.view->history_count();
    auto* toolbox = window_->findChild<pictura::Toolbox*>();
    auto* bar = optionsBar(*window_);
    QVERIFY(toolbox && bar);
    const auto& eyedropper = pictura::toolInfo(pictura::ToolId::Eyedropper);
    auto* eyedropperButton = toolbox->slotButton(eyedropper.group);
    auto* mixerButton = toolbox->slotButton(pictura::toolInfo(pictura::ToolId::MixerBrush).group);
    auto* eyedropperPage = bar->pageForTest(pictura::ToolId::Eyedropper);
    QVERIFY(eyedropperButton && mixerButton && eyedropperPage);
    QVERIFY(mixerButton->isChecked());
    enum class CloseMethod { Cancel, Close, Accept };
    for (const auto method : {CloseMethod::Cancel, CloseMethod::Close, CloseMethod::Accept}) {
        const bool accept = method == CloseMethod::Accept;
        bool opened = false;
        QColor sampled;
        QTimer::singleShot(0, window_.get(), [&] {
            auto* dialog = window_->findChild<pictura::ColorPickerDialog*>();
            if (!dialog) {
                for (auto* other : window_->findChildren<QDialog*>()) {
                    if (other->isVisible()) {
                        other->reject();
                    }
                }
                return;
            }
            opened = dialog->windowTitle() == QStringLiteral("Color Picker (Mixer Brush Color)")
                && eyedropperButton->isChecked() && !mixerButton->isChecked()
                && bar->currentPageForTest() == eyedropperPage
                && f.tools->canvasSamplerActive()
                && f.canvas->cursor() == pictura::cursor(QStringLiteral("tool.eyedropper"),
                                                       eyedropper.hotspotX, eyedropper.hotspotY);
            clickAt(f.canvas, QPointF(7, 7));
            sampled = dialog->selectedColor();
            if (method == CloseMethod::Close) {
                dialog->close();
            } else {
                dialog->done(accept ? QDialog::Accepted : QDialog::Rejected);
            }
        });
        load->click();
        QVERIFY(opened);
        QCOMPARE(sampled, QColor(Qt::red));
        QVERIFY(!f.tools->canvasSamplerActive());
        QVERIFY(f.tools->activeTool() == pictura::ToolId::MixerBrush);
        QVERIFY(mixerButton->isChecked());
        QVERIFY(!eyedropperButton->isChecked());
        QCOMPARE(bar->currentPageForTest(), page);
        QCOMPARE(f.tools->foreground(), QColor(Qt::green));
        QCOMPARE(f.view->history_count(), history);
        QCOMPARE(mixer->get().reservoir, accept ? QColor(Qt::red) : prior.reservoir);
        QCOMPARE(mixer->get().sampledLoad, accept ? QImage() : prior.sampledLoad);
    }
}

void MixerBrushTest::scrubbyLabelsShowCursor()
{
    pictura::NumericFieldConfig config;
    config.minimum = 0;
    config.maximum = 1000;
    config.step = 1;
    config.suffix = QStringLiteral("%");
    config.namePrefix = QStringLiteral("scrub");
    pictura::NumericField field(QStringLiteral("Size"), config, window_.get());
    field.resize(240, 24);
    field.show();
    auto* label = field.findChild<QLabel*>(QStringLiteral("scrubLabel"));
    auto* suffix = field.findChild<QLabel*>(QStringLiteral("scrubSuffix"));
    QVERIFY(label && suffix);
    const QCursor hand = pictura::cursor(QStringLiteral("cursor.scrubHorizontal"), 17, 9);
    QVERIFY(!hand.pixmap().isNull());
    QVERIFY(label->cursor() == hand);
    QVERIFY(suffix->cursor() == hand);
    QSignalSpy committed(&field, &pictura::NumericField::valueCommitted);
    for (const auto& [mods, expected] : {std::pair{Qt::NoModifier, 130.0},
                                        std::pair{Qt::ShiftModifier, 400.0},
                                        std::pair{Qt::ControlModifier, 103.0}}) {
        field.setValue(100);
        const QPoint start(2, 2);
        const QPoint end = start + QPoint(30, 0);
        QMouseEvent press(QEvent::MouseButtonPress, start, label->mapToGlobal(start),
                          Qt::LeftButton, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(label, &press);
        QMouseEvent move(QEvent::MouseMove, end, label->mapToGlobal(end),
                         Qt::NoButton, Qt::LeftButton, mods);
        QCoreApplication::sendEvent(label, &move);
        QVERIFY(label->cursor() == hand);
        QCOMPARE(field.value(), expected);
        QVERIFY(committed.isEmpty());
        QMouseEvent release(QEvent::MouseButtonRelease, end, label->mapToGlobal(end),
                            Qt::LeftButton, Qt::NoButton, mods);
        QCoreApplication::sendEvent(label, &release);
        QCOMPARE(committed.size(), 1);
        committed.clear();
    }
}

void MixerBrushTest::pressureSizeOverridesPreset()
{
    auto* page = mixerPage(*window_);
    QVERIFY(page);
    auto* pressure = page->findChild<QToolButton*>(QStringLiteral("optionsMixerPressureSize"));
    auto* paint = tools_->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    QVERIFY(pressure && paint);
    paint->setSize(12);
    paint->setHardness(100);
    auto dynamics = paint->dynamics();
    dynamics.shapeEnabled = false;
    dynamics.sizeControl = 0;
    dynamics.minDiameter = 0;
    paint->setDynamics(dynamics);
    tools_->setForeground(Qt::black);
    tools_->setPressure(0.25);
    clickAt(canvas_, QPointF(10, 20));
    pressure->click();
    clickAt(canvas_, QPointF(30, 20));
    QVERIFY(qRed(view_->sample_argb(14, 20)) < 240);
    QCOMPARE(qRed(view_->sample_argb(34, 20)), 255);
    QVERIFY(qRed(view_->sample_argb(30, 20)) < 240);
    QVERIFY(!paint->dynamics().shapeEnabled);
    QCOMPARE(paint->dynamics().sizeControl, 0);
}

void MixerBrushTest::airbrushBuildsUpWhileHeld()
{
    auto* page = mixerPage(*window_);
    QVERIFY(page);
    auto* airbrush = page->findChild<QToolButton*>(QStringLiteral("optionsMixerAirbrush"));
    auto* mixer = tools_->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
    auto* paint = tools_->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush);
    QVERIFY(airbrush && mixer && paint);
    paint->setSize(8);
    paint->setHardness(100);
    tools_->setForeground(Qt::black);
    auto options = mixer->get();
    options.flow = 10;
    options.load = 100;
    mixer->set(options);
    clickAt(canvas_, QPointF(10, 20));
    const int first = qRed(view_->sample_argb(10, 20));
    const int history = view_->history_count();
    airbrush->click();
    canvas_->mousePressed(QPointF(30, 20), Qt::LeftButton, Qt::NoModifier);
    // The paint is compared after release; give the timer time for multiple held dabs.
    QTest::qWait(6 * pictura::kAirbrushHoldDabMs);
    canvas_->mouseReleased(QPointF(30, 20));
    const int held = qRed(view_->sample_argb(30, 20));
    QVERIFY(held < first);
    QCOMPARE(view_->history_count(), history + 1);
    // A stopped timer emits no signal. Allow two intervals to catch a late dab.
    QTest::qWait(2 * pictura::kAirbrushHoldDabMs);
    QCOMPARE(qRed(view_->sample_argb(30, 20)), held);
    QCOMPARE(view_->history_count(), history + 1);
}

PICTURA_QT_TEST_MAIN(MixerBrushTest)
#include "tst_mixer_brush.moc"
