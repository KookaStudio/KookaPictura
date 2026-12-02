#include <QtTest/QtTest>

#include "api/layers_api.h"
#include "api/paint_bridge.h"
#include "frame.h"
#include "image_view.h"
#include "panels/layers_panel.h"
#include "panels/numeric_field.h"
#include "qt_test_support.h"
#include "options_bar.h"
#include "selftest_paint_fixture.h"
#include "tools.h"

#include <QtGui/QAction>
#include <QtGui/QPainter>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>
#include <memory>

class MixerBrushTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void sampledSolid();
    void sampledVarying();
    void loadControls();
    void loadEdges();
    void loadCarry();
    void sampleAllLayers();
    void numericShortcuts();
    void zeroReset();
    void shortcutCollision();
    void shortcutScope();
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
    QCOMPARE(edge.alpha(), 22); // 25 half-opaque pixels in the 12 x 12 sample.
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

PICTURA_QT_TEST_MAIN(MixerBrushTest)
#include "tst_mixer_brush.moc"
