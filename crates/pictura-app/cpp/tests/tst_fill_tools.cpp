// The fill tools: Gradient (#24) and Paint Bucket (#25).

#include <QtTest/QtTest>

#include "gradient_editor_dialog.h"
#include "panels/numeric_field.h"
#include "fill_dialog.h"
#include "stroke_dialog.h"
#include "selftest_paint_fixture.h"

#include <QtCore/QTimer>
#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>

#include "api/document_bridge.h"
#include "api/paint_bridge.h"

#include "qt_test_support.h"

#include <QtWidgets/QStatusBar>

namespace {
using paint_fixture::BrushState;
using paint_fixture::Fixture;

// The foreground and background colours a check changes, restored on scope exit.
struct Colors {
    pictura::ToolController* tools;
    QColor foreground;
    QColor background;

    Colors(pictura::ToolController* t, const QColor& fg, const QColor& bg)
        : tools(t)
        , foreground(t->foreground())
        , background(t->background())
    {
        tools->setForeground(fg);
        tools->setBackground(bg);
    }
    ~Colors()
    {
        tools->setForeground(foreground);
        tools->setBackground(background);
    }
};

// The Gradient bar's default: the first built-in preset, not an edited ramp.
void resetGradient(pictura::ToolController* tools)
{
    auto group = tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient);
    pictura::GradientOptions options = group->get();
    options.preset = 0;
    options.gradient.clear();
    options.style = 0;
    options.mode = QStringLiteral("normal");
    options.opacity = 100;
    options.reverse = false;
    options.dither = false;
    options.transparency = true;
    group->set(options);
}
} // namespace

class FillToolsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void gradientTool();
    void gradientEditorFromTheSample();
    void gradientEditorAppliesOpacityAndMidpoint();
    void gradientEditorCancelKeepsTheRamp();
    void gradientPresetReplacesTheEditedRamp();
    void paintBucketTool();
    void paintBucketStopsAtASimilarOutline();
    void fillCommand();
    void fillCommandPreservesTransparency();
    void fillCommandPreservesTransparencyAtDepth16();
    void fillCommandOnADepth16Document();
    void fillCommandOnAGrayDocument();
    void strokeCommand();
    void strokeCommandBandStopsAtTheSelection();
    void strokeCommandOnADepth16Document();
    void paintBucketOnADepth16Document();
    void gradientOnADepth16Document();
    void paintBucketStaysInsideItsSelection();
    void fillGrowsAnEmptyLayer();
    void paintBucketFillsAWholeEmptyLayer();
    void fillsRefuseWhatMemoryCannotHold();
    void refusedForMemoryShowsStatus();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void FillToolsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void FillToolsTest::gradientTool()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_gradient_seed"));
    if (!f.ok()) {
        QFAIL("gradient fixture");
    }
    const Colors colors(f.tools, Qt::black, Qt::white);
    const QRgb black = QColor(Qt::black).rgba();
    const QRgb white = QColor(Qt::white).rgba();

    // The G group's keys, through the window's shortcut path, which needs the
    // window shown.
    frame.show();
    QVERIFY(QTest::qWaitForWindowExposed(&frame));
    frame.activateWindow();
    QCoreApplication::processEvents();
    const auto sendKey = [&frame](Qt::KeyboardModifiers mods, const QString& text) {
        QKeyEvent event(QEvent::KeyPress, Qt::Key_G, mods, text);
        QApplication::sendEvent(&frame, &event);
    };
    frame.setActiveTool(pictura::ToolId::Gradient);
    frame.setActiveTool(pictura::ToolId::Move);
    sendKey(Qt::NoModifier, QStringLiteral("g"));
    bool keys = frame.activeTool() == pictura::ToolId::Gradient;
    sendKey(Qt::ShiftModifier, QStringLiteral("G"));
    keys = keys && frame.activeTool() == pictura::ToolId::PaintBucket;
    sendKey(Qt::ShiftModifier, QStringLiteral("G"));
    keys = keys && frame.activeTool() == pictura::ToolId::Gradient;

    auto* sample = frame.findChild<QToolButton*>(QStringLiteral("optionsGradientSample"));
    QList<QToolButton*> styles;
    for (int i = 0; i < 5; ++i) {
        styles << frame.findChild<QToolButton*>(QStringLiteral("optionsGradientStyle%1").arg(i));
    }
    auto* mode = frame.findChild<QComboBox*>(QStringLiteral("optionsGradientMode"));
    auto* opacity =
        frame.findChild<pictura::NumericField*>(QStringLiteral("optionsGradientOpacity"));
    auto* reverse = frame.findChild<QCheckBox*>(QStringLiteral("optionsGradientReverse"));
    auto* dither = frame.findChild<QCheckBox*>(QStringLiteral("optionsGradientDither"));
    auto* transparency =
        frame.findChild<QCheckBox*>(QStringLiteral("optionsGradientTransparency"));
    if (!sample || !sample->menu() || styles.contains(nullptr) || !mode || !opacity || !reverse
        || !dither || !transparency) {
        QFAIL("gradient bar");
    }
    const QList<QAction*> presets = sample->menu()->actions();
    const bool bar = presets.size() == pictura::gradient_preset_count() && presets.size() > 1
        && presets.first()->isChecked() && !sample->icon().isNull() && styles.at(0)->isChecked()
        && mode->count() == 3 && mode->currentIndex() == 0 && opacity->value() == 100
        && !reverse->isChecked() && !dither->isChecked() && transparency->isChecked()
        && !pictura::isBrushTool(pictura::ToolId::Gradient);

    // The axis follows the drag; the gradient is drawn on release.
    const int base = f.view->history_index();
    f.canvas->mousePressed(QPointF(0, 20), Qt::LeftButton, 0);
    f.canvas->mouseMoved(QPointF(39, 20));
    const bool axisShown =
        f.canvas->hasRulerLineForTest() && f.view->history_index() == base;
    f.canvas->mouseReleased(QPointF(39, 20));
    const bool axis = axisShown && !f.canvas->hasRulerLineForTest();
    const int mid = qRed(f.view->sample_argb(20, 20));
    const bool linear = f.committedOnce(base, "Gradient") && f.view->sample_argb(0, 20) == black
        && f.view->sample_argb(39, 5) == white && mid > 100 && mid < 160;
    const bool undone = f.view->undo() && f.view->sample_argb(0, 20) == QColor(0, 128, 0).rgba()
        && f.view->redo() && f.view->sample_argb(0, 20) == black;

    f.drag({QPointF(10, 10)});
    const bool click = f.view->history_index() == base + 1;

    reverse->setChecked(true);
    f.drag({QPointF(0, 20), QPointF(39, 20)});
    const bool reversed = f.tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient)->get().reverse
        && f.view->history_index() == base + 2 && f.view->sample_argb(0, 20) == white
        && f.view->sample_argb(39, 20) == black;
    reverse->setChecked(false);

    // Radial, inside a selection of the left half.
    styles.at(1)->click();
    f.view->select_rect(0, 0, 20, 40, QStringLiteral("new"), 0.0);
    const int inside = f.view->history_index();
    f.drag({QPointF(10, 20), QPointF(15, 20)});
    const bool selected = f.tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient)->get().style == 1
        && f.committedOnce(inside, "Gradient") && f.view->sample_argb(10, 20) == black
        && f.view->sample_argb(10, 38) == white && f.view->sample_argb(39, 20) == black;
    f.view->deselect();
    styles.at(0)->click();

    presets.at(1)->trigger();
    const bool preset = f.tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient)->get().preset == 1
        && sample->toolTip() == pictura::gradient_preset_name(1);
    presets.at(0)->trigger();

    QVERIFY2(keys, "keys");
    QVERIFY2(bar, "bar");
    QVERIFY2(axis, "axis");
    QVERIFY2(linear, "linear");
    QVERIFY2(undone, "undone");
    QVERIFY2(click, "click");
    QVERIFY2(reversed, "reversed");
    QVERIFY2(selected, "selected");
    QVERIFY2(preset, "preset");
}

void FillToolsTest::gradientEditorFromTheSample()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_gradient_editor_open"));
    if (!f.ok()) {
        QFAIL("gradient fixture");
    }
    const Colors colors(f.tools, Qt::black, Qt::white);
    resetGradient(f.tools);
    frame.setActiveTool(pictura::ToolId::Gradient);
    auto* sample = frame.findChild<QToolButton*>(QStringLiteral("optionsGradientSample"));
    QVERIFY(sample);
    bool opened = false;
    QTimer::singleShot(0, [&opened] {
        auto* editor = qobject_cast<pictura::GradientEditorDialog*>(
            QApplication::activeModalWidget());
        if (!editor) {
            return;
        }
        opened = editor->bar() && editor->bar()->stops().size() >= 2;
        editor->reject();
    });
    sample->click();
    QVERIFY(opened);
}

void FillToolsTest::gradientEditorAppliesOpacityAndMidpoint()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_ARGB32);
    seed.fill(QColor(0, 128, 0, 128));
    Fixture f(frame, seed, QStringLiteral("pictura_gradient_editor_apply"));
    if (!f.ok()) {
        QFAIL("gradient fixture");
    }
    const Colors colors(f.tools, Qt::black, Qt::white);
    resetGradient(f.tools);
    frame.setActiveTool(pictura::ToolId::Gradient);
    auto* sample = frame.findChild<QToolButton*>(QStringLiteral("optionsGradientSample"));
    QVERIFY(sample);
    QTimer::singleShot(0, [] {
        auto* editor = qobject_cast<pictura::GradientEditorDialog*>(
            QApplication::activeModalWidget());
        if (!editor) {
            return;
        }
        auto* bar = editor->bar();
        bar->select(0);
        bar->setStopMidpoint(0, 25);
        bar->selectOpacity(0);
        bar->setOpacityStopValue(0, 0);
        bar->setOpacityStopMidpoint(0, 25);
        editor->accept();
    });
    sample->click();

    const auto options =
        f.tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient)->get();
    QVERIFY(!options.gradient.isEmpty());
    const pictura::GradientSpec stored = pictura::parseGradientSpec(options.gradient);
    QVERIFY2(stored.stops.size() >= 2, qPrintable(options.gradient));
    QCOMPARE(stored.stops.at(0).midpoint, 25);
    QCOMPARE(stored.opacityStops.value(0).opacity, 0);
    QCOMPARE(stored.opacityStops.value(0).midpoint, 25);
    f.drag({QPointF(0, 20), QPointF(39, 20)});
    QCOMPARE(qAlpha(pictura::sample_argb_scoped(*f.view, 0, 20, 1, 0)), 0);
    QVERIFY2(qAlpha(pictura::sample_argb_scoped(*f.view, 10, 20, 1, 0)) > 100,
             "the opacity midpoint did not move the blend");
}

void FillToolsTest::gradientEditorCancelKeepsTheRamp()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_gradient_editor_cancel"));
    if (!f.ok()) {
        QFAIL("gradient fixture");
    }
    const Colors colors(f.tools, Qt::black, Qt::white);
    resetGradient(f.tools);
    frame.setActiveTool(pictura::ToolId::Gradient);
    auto* sample = frame.findChild<QToolButton*>(QStringLiteral("optionsGradientSample"));
    QVERIFY(sample);
    QTimer::singleShot(0, [] {
        auto* editor = qobject_cast<pictura::GradientEditorDialog*>(
            QApplication::activeModalWidget());
        if (!editor) {
            return;
        }
        editor->bar()->setStopColor(0, Qt::red);
        editor->reject();
    });
    sample->click();
    const auto options =
        f.tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient)->get();
    QVERIFY(options.gradient.isEmpty());
    QCOMPARE(options.preset, 0);
    f.drag({QPointF(0, 20), QPointF(39, 20)});
    QVERIFY(qRed(f.view->sample_argb(10, 20)) < 100);
}

void FillToolsTest::gradientPresetReplacesTheEditedRamp()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_gradient_editor_preset"));
    if (!f.ok()) {
        QFAIL("gradient fixture");
    }
    const Colors colors(f.tools, Qt::black, Qt::white);
    resetGradient(f.tools);
    frame.setActiveTool(pictura::ToolId::Gradient);
    auto* sample = frame.findChild<QToolButton*>(QStringLiteral("optionsGradientSample"));
    QVERIFY(sample && sample->menu());
    QTimer::singleShot(0, [] {
        auto* editor = qobject_cast<pictura::GradientEditorDialog*>(
            QApplication::activeModalWidget());
        if (!editor) {
            return;
        }
        editor->bar()->setStopMidpoint(0, 25);
        editor->accept();
    });
    sample->click();
    auto group = f.tools->optionsFor<pictura::GradientGroup>(pictura::ToolId::Gradient);
    QVERIFY(!group->get().gradient.isEmpty());

    sample->menu()->actions().at(3)->trigger();
    QVERIFY(group->get().gradient.isEmpty());
    QCOMPARE(group->get().preset, 3);
    f.drag({QPointF(0, 20), QPointF(39, 20)});
    QCOMPARE(qRed(f.view->sample_argb(0, 20)), 255);
    QCOMPARE(qGreen(f.view->sample_argb(39, 20)), 255);
    resetGradient(f.tools);
}

void FillToolsTest::paintBucketTool()
{
    pictura::PicturaMainWindow& frame = *window_;
    // Two separate red squares on white.
    const QColor red(220, 20, 20);
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    {
        QPainter painter(&seed);
        painter.fillRect(5, 5, 10, 10, red);
        painter.fillRect(25, 25, 10, 10, red);
    }
    Fixture f(frame, seed, QStringLiteral("pictura_paint_bucket_seed"));
    if (!f.ok()) {
        QFAIL("paint bucket fixture");
    }
    const QColor blue(0, 0, 255);
    const QColor green(0, 200, 0);
    const Colors colors(f.tools, blue, Qt::white);

    frame.setActiveTool(pictura::ToolId::PaintBucket);
    auto* fill = frame.findChild<QComboBox*>(QStringLiteral("optionsBucketFill"));
    auto* pattern = frame.findChild<QComboBox*>(QStringLiteral("optionsBucketPattern"));
    auto* mode = frame.findChild<QComboBox*>(QStringLiteral("optionsBucketMode"));
    auto* opacity = frame.findChild<pictura::NumericField*>(QStringLiteral("optionsBucketOpacity"));
    auto* tolerance =
        frame.findChild<pictura::NumericField*>(QStringLiteral("optionsBucketTolerance"));
    auto* antialias = frame.findChild<QCheckBox*>(QStringLiteral("optionsBucketAntialias"));
    auto* contiguous = frame.findChild<QCheckBox*>(QStringLiteral("optionsBucketContiguous"));
    auto* allLayers = frame.findChild<QCheckBox*>(QStringLiteral("optionsBucketAllLayers"));
    if (!fill || !pattern || !mode || !opacity || !tolerance || !antialias || !contiguous
        || !allLayers) {
        QFAIL("paint bucket bar");
    }
    const bool bar = fill->currentIndex() == 0 && !pattern->isEnabled() && pattern->count() > 0
        && mode->count() == 4 && opacity->value() == 100 && tolerance->value() == 16
        && antialias->isChecked() && contiguous->isChecked() && !allLayers->isChecked()
        && !pictura::isBrushTool(pictura::ToolId::PaintBucket);

    const int base = f.view->history_index();
    f.drag({QPointF(1, 1)});
    const bool filled = f.committedOnce(base, "Paint Bucket")
        && f.view->sample_argb(1, 1) == blue.rgba() && f.view->sample_argb(20, 20) == blue.rgba()
        && f.view->sample_argb(9, 9) == red.rgba() && f.view->sample_argb(29, 29) == red.rgba();

    // All Layers: the composite's red square, filled on an empty layer above.
    const int layer = f.view->add_layer(0);
    f.view->set_active_layer(QString::number(layer));
    f.tools->setForeground(green);
    allLayers->setChecked(true);
    const int above = f.view->history_index();
    f.drag({QPointF(9, 9)});
    const bool composite = f.committedOnce(above, "Paint Bucket")
        && f.view->sample_argb(9, 9) == green.rgba() && f.view->sample_argb(29, 29) == red.rgba()
        && f.view->sample_argb(1, 1) == blue.rgba();
    allLayers->setChecked(false);

    f.view->set_layer_lock(layer, QStringLiteral("pixels"), true);
    const int locked = f.view->history_index();
    f.drag({QPointF(1, 1)});
    const bool refused = f.view->history_index() == locked;

    // Contiguous off: every red pixel of the Background, under the green one.
    f.view->set_active_layer(QStringLiteral("0"));
    f.tools->setForeground(blue);
    contiguous->setChecked(false);
    f.drag({QPointF(29, 29)});
    const bool global = !f.tools->optionsFor<pictura::BucketGroup>(pictura::ToolId::PaintBucket)->get().contiguous
        && f.view->sample_argb(29, 29) == blue.rgba() && f.view->sample_argb(9, 9) == green.rgba();

    // Pattern: the checkerboard tile from the document origin, over all the blue.
    fill->setCurrentIndex(1);
    const int plain = f.view->history_index();
    f.drag({QPointF(1, 1)});
    const auto bucketOptions = f.tools->optionsFor<pictura::BucketGroup>(pictura::ToolId::PaintBucket)->get();
    const bool patterned = pattern->isEnabled() && bucketOptions.fill == 1 && bucketOptions.pattern == 0
        && f.committedOnce(plain, "Paint Bucket")
        && f.view->sample_argb(1, 1) == QColor(215, 215, 215).rgba()
        && f.view->sample_argb(33, 1) == QColor(90, 90, 90).rgba();
    fill->setCurrentIndex(0);
    contiguous->setChecked(true);

    QVERIFY2(bar, "bar");
    QVERIFY2(filled, "filled");
    QVERIFY2(composite, "composite");
    QVERIFY2(refused, "refused");
    QVERIFY2(global, "global");
    QVERIFY2(patterned, "patterned");
}

void FillToolsTest::paintBucketStopsAtASimilarOutline()
{
    pictura::PicturaMainWindow& frame = *window_;
    // The outline is at most 23 levels from the background on any channel.
    const QColor background(218, 79, 223);
    const QColor outline(212, 56, 217);
    QImage seed(100, 100, QImage::Format_RGB32);
    seed.fill(background);
    {
        QPainter painter(&seed);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(outline, 12));
        painter.drawEllipse(QPointF(50, 50), 30, 30);
    }
    Fixture f(frame, seed, QStringLiteral("pictura_bucket_similar_outline"));
    QVERIFY2(f.ok(), "bucket fixture");
    const QColor blue(32, 101, 187);
    const Colors colors(f.tools, blue, Qt::white);
    auto group = f.tools->optionsFor<pictura::BucketGroup>(pictura::ToolId::PaintBucket);
    group->set(pictura::BucketOptions{});
    frame.setActiveTool(pictura::ToolId::PaintBucket);

    const int base = f.view->history_index();
    f.drag({QPointF(50, 50)});
    QVERIFY(f.committedOnce(base, "Paint Bucket"));
    QCOMPARE(f.view->sample_argb(50, 50), blue.rgba());
    QCOMPARE(f.view->sample_argb(50, 30), blue.rgba());
    QCOMPARE(f.view->sample_argb(50, 20), outline.rgba());
    QCOMPARE(f.view->sample_argb(80, 50), outline.rgba());
    QCOMPARE(f.view->sample_argb(2, 2), background.rgba());
    QCOMPARE(f.view->sample_argb(97, 50), background.rgba());
}

void FillToolsTest::fillCommand()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(16, 16, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_fill_command"));
    QVERIFY2(f.ok(), "fill fixture");

    // The dialog reports its widgets' values and defaults to Foreground 100 %.
    pictura::FillDialog dialog(QColor(10, 20, 30), QColor(200, 210, 220));
    QVERIFY(!dialog.isPatternFill());
    QCOMPARE(dialog.fillColor(), QColor(10, 20, 30));
    QCOMPARE(dialog.blendMode(), QStringLiteral("normal"));
    QCOMPARE(dialog.opacity(), 100);
    QVERIFY(!dialog.preserveTransparency());

    // The Edit > Fill command fills the active layer through the engine and
    // records one "Fill" state.
    const QColor foreground(10, 20, 30);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100,
                               false));
    QVERIFY2(f.committedOnce(base, "Fill"), "one fill state");
    QCOMPARE(f.view->sample_argb(8, 8), foreground.rgba());

    // A pattern fill uses the tile from the document origin.
    const int patterned = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, 0, 0, QStringLiteral("normal"), 100, false));
    QVERIFY2(f.committedOnce(patterned, "Fill"), "one pattern state");
    QCOMPARE(f.view->sample_argb(0, 0), QColor(215, 215, 215).rgba());
}

void FillToolsTest::fillCommandPreservesTransparency()
{
    pictura::PicturaMainWindow& frame = *window_;
    // A white square on a transparent field.
    QImage seed(16, 16, QImage::Format_ARGB32);
    seed.fill(Qt::transparent);
    {
        QPainter painter(&seed);
        painter.fillRect(4, 4, 8, 8, QColor(255, 255, 255, 255));
    }
    Fixture f(frame, seed, QStringLiteral("pictura_fill_preserve"));
    QVERIFY2(f.ok(), "fill fixture");

    const QColor foreground(10, 20, 30);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100, true));
    QVERIFY2(f.committedOnce(base, "Fill"), "one fill state");
    // The already-opaque pixels took the colour; the transparent ones did not.
    QCOMPARE(f.view->sample_argb(8, 8), foreground.rgba());
    QCOMPARE(qAlpha(f.view->sample_argb(1, 1)), 0);
}

void FillToolsTest::fillCommandPreservesTransparencyAtDepth16()
{
    pictura::PicturaMainWindow& frame = *window_;
    // An opaque square, a half transparent one and an empty field.
    QImage seed(16, 16, QImage::Format_ARGB32);
    seed.fill(Qt::transparent);
    {
        QPainter painter(&seed);
        painter.fillRect(2, 2, 4, 4, QColor(255, 255, 255, 255));
        painter.fillRect(8, 8, 4, 4, QColor(255, 255, 255, 128));
    }
    Fixture f(frame, seed, QStringLiteral("pictura_fill_preserve_depth16"));
    QVERIFY2(f.ok(), "fill fixture");
    QVERIFY(pictura::convert_image_depth(*f.view, 16));
    QCOMPARE(pictura::image_depth_bits(*f.view), 16);

    const QColor foreground(10, 20, 30);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100, true));
    QVERIFY2(f.committedOnce(base, "Fill"), "one fill state");
    // The opaque pixel took the colour; the half transparent one took the
    // colour and kept its alpha; the empty one was left alone.
    QCOMPARE(f.view->sample_argb(3, 3), foreground.rgba());
    QCOMPARE(qAlpha(f.view->sample_argb(9, 9)), 128);
    QCOMPARE(qAlpha(f.view->sample_argb(1, 1)), 0);
}

void FillToolsTest::fillCommandOnADepth16Document()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(16, 16, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_fill_depth16"));
    QVERIFY2(f.ok(), "fill fixture");
    QVERIFY(pictura::convert_image_depth(*f.view, 16));
    QCOMPARE(pictura::image_depth_bits(*f.view), 16);

    const QColor foreground(10, 20, 30);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100, false));
    QVERIFY2(f.committedOnce(base, "Fill"), "one fill state");
    QCOMPARE(f.view->sample_argb(8, 8), foreground.rgba());
}

void FillToolsTest::fillCommandOnAGrayDocument()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(16, 16, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_fill_gray"));
    QVERIFY2(f.ok(), "fill fixture");
    QVERIFY(pictura::convert_image_mode(*f.view, QStringLiteral("grayscale")));
    QCOMPARE(pictura::image_mode(*f.view), QStringLiteral("grayscale"));

    const QColor foreground(220, 0, 0);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100, false));
    QVERIFY2(f.committedOnce(base, "Fill"), "one fill state");
    // 0.299 * 220 = 65.78, the Rec. 601 luma of #DC0000.
    QCOMPARE(qRed(f.view->sample_argb(8, 8)), 66);
}

void FillToolsTest::strokeCommand()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(24, 24, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_stroke_command"));
    QVERIFY2(f.ok(), "stroke fixture");

    // The dialog reports its widgets' values and defaults to Center 1 px black.
    pictura::StrokeDialog dialog{QColor(Qt::black)};
    QCOMPARE(dialog.strokeWidth(), 1);
    QCOMPARE(dialog.strokeColor(), QColor(Qt::black));
    QCOMPARE(dialog.location(), 1);
    QCOMPARE(dialog.blendMode(), QStringLiteral("normal"));
    QCOMPARE(dialog.opacity(), 100);

    // Select a 10×10 square in the middle, then stroke it 2 px Outside in red.
    QVERIFY(f.view->select_rect(7, 7, 10, 10, QStringLiteral("new"), 0.0));
    QVERIFY(f.view->has_selection());
    const QColor red(220, 0, 0);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_stroke(*f.view, red.rgba(), 2, 2, QStringLiteral("normal"), 100));
    QVERIFY2(f.committedOnce(base, "Stroke"), "one stroke state");
    // The band rings the selection just outside it; the selection and the far
    // corner stay white.
    QCOMPARE(f.view->sample_argb(6, 12), red.rgba());
    QCOMPARE(f.view->sample_argb(12, 12), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(0, 0), QColor(Qt::white).rgba());
}

void FillToolsTest::strokeCommandBandStopsAtTheSelection()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(24, 24, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_stroke_band"));
    QVERIFY2(f.ok(), "stroke fixture");

    // A 10×10 selection with room to its right, stroked 2 px Outside in red.
    QVERIFY(f.view->select_rect(7, 7, 10, 10, QStringLiteral("new"), 0.0));
    const QColor red(220, 0, 0);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_stroke(*f.view, red.rgba(), 2, 2, QStringLiteral("normal"), 100));
    QVERIFY2(f.committedOnce(base, "Stroke"), "one stroke state");
    // The band rings the selection; the pixels beyond it keep the layer's
    // own colour, all the way to the canvas's edge.
    QCOMPARE(f.view->sample_argb(5, 12), red.rgba());
    QCOMPARE(f.view->sample_argb(17, 12), red.rgba());
    QCOMPARE(f.view->sample_argb(19, 12), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(23, 12), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(23, 23), QColor(Qt::white).rgba());
}

void FillToolsTest::strokeCommandOnADepth16Document()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(24, 24, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_stroke_depth16"));
    QVERIFY2(f.ok(), "stroke fixture");
    QVERIFY(pictura::convert_image_depth(*f.view, 16));
    QCOMPARE(pictura::image_depth_bits(*f.view), 16);

    QVERIFY(f.view->select_rect(7, 7, 10, 10, QStringLiteral("new"), 0.0));
    const QColor red(220, 0, 0);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_stroke(*f.view, red.rgba(), 2, 2, QStringLiteral("normal"), 100));
    QVERIFY2(f.committedOnce(base, "Stroke"), "one stroke state");
    QCOMPARE(f.view->sample_argb(6, 12), red.rgba());
}

void FillToolsTest::paintBucketOnADepth16Document()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_bucket_depth16"));
    QVERIFY2(f.ok(), "paint bucket fixture");
    QVERIFY(pictura::convert_image_depth(*f.view, 16));
    QCOMPARE(pictura::image_depth_bits(*f.view), 16);

    frame.setActiveTool(pictura::ToolId::PaintBucket);
    const Colors colors(f.tools, QColor(Qt::blue), Qt::white);
    const int base = f.view->history_index();
    f.drag({QPointF(1, 1)});
    QVERIFY2(f.committedOnce(base, "Paint Bucket"), "one paint bucket state");
    QCOMPARE(f.view->sample_argb(1, 1), QColor(Qt::blue).rgba());
}

void FillToolsTest::gradientOnADepth16Document()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(24, 24, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_gradient_depth16"));
    QVERIFY2(f.ok(), "gradient fixture");
    QVERIFY(pictura::convert_image_depth(*f.view, 16));
    QCOMPARE(pictura::image_depth_bits(*f.view), 16);

    frame.setActiveTool(pictura::ToolId::Gradient);
    const Colors colors(f.tools, Qt::black, Qt::white);
    const int base = f.view->history_index();
    f.drag({QPointF(0, 0), QPointF(20, 0)});
    QVERIFY2(f.committedOnce(base, "Gradient"), "one gradient state");
    QCOMPARE(f.view->sample_argb(0, 0), QColor(Qt::black).rgba());
}

// The selection is a wall for the contiguous flood: two selected rooms on one
// white field, joined by white outside the selection, fill one at a time.
void FillToolsTest::paintBucketStaysInsideItsSelection()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 20, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_bucket_wall"));
    QVERIFY2(f.ok(), "bucket fixture");
    const QColor blue(0, 0, 255);
    const Colors colors(f.tools, blue, Qt::white);
    frame.setActiveTool(pictura::ToolId::PaintBucket);

    f.view->select_rect(2, 2, 10, 10, QStringLiteral("new"), 0.0);
    f.view->select_rect(25, 2, 10, 10, QStringLiteral("add"), 0.0);
    const int base = f.view->history_index();
    f.drag({QPointF(5, 5)});
    QVERIFY2(f.committedOnce(base, "Paint Bucket"), "one bucket state");
    QCOMPARE(f.view->sample_argb(5, 5), blue.rgba());
    QCOMPARE(f.view->sample_argb(2, 2), blue.rgba());
    QCOMPARE(f.view->sample_argb(11, 11), blue.rgba());
    QCOMPARE(f.view->sample_argb(30, 5), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(18, 5), QColor(Qt::white).rgba());

    // Contiguous off reaches the other room, and still not the gap.
    auto* contiguous = frame.findChild<QCheckBox*>(QStringLiteral("optionsBucketContiguous"));
    QVERIFY(contiguous);
    contiguous->setChecked(false);
    f.tools->setForeground(Qt::black);
    f.drag({QPointF(30, 5)});
    contiguous->setChecked(true);
    QCOMPARE(f.view->sample_argb(30, 5), QColor(Qt::black).rgba());
    QCOMPARE(f.view->sample_argb(18, 5), QColor(Qt::white).rgba());
    f.view->deselect();
}

// A whole-canvas bucket on an empty layer (#1214): the flood covers every
// tile whole, so the layer is filled as uniform tiles; every pixel, the tile
// edges included, takes the colour.
void FillToolsTest::paintBucketFillsAWholeEmptyLayer()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(600, 520, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_bucket_whole_layer"));
    QVERIFY2(f.ok(), "bucket fixture");
    const QColor teal(0, 128, 128);
    const Colors colors(f.tools, teal, Qt::white);
    const int layer = f.view->add_layer(0);
    QVERIFY(layer >= 0);
    f.view->set_active_layer(QString::number(layer));
    frame.setActiveTool(pictura::ToolId::PaintBucket);

    const int base = f.view->history_index();
    f.drag({QPointF(300, 260)});
    QVERIFY2(f.committedOnce(base, "Paint Bucket"), "one bucket state");
    for (const QPoint p : {QPoint(0, 0), QPoint(599, 519), QPoint(255, 255), QPoint(256, 256),
                           QPoint(511, 300), QPoint(599, 0)}) {
        QCOMPARE(f.view->sample_argb(p.x(), p.y()), teal.rgba());
    }
}

// A fill whose estimated peak exceeds three quarters of the memory available
// is refused with a reason, records nothing, and the next fill that fits runs.
void FillToolsTest::fillGrowsAnEmptyLayer()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_fill_grow"));
    QVERIFY2(f.ok(), "fill fixture");

    // A new pixel layer stores no pixels. A fill inside a selection away from
    // the origin grows it to that box (#1208).
    const int layer = f.view->add_layer(0);
    QVERIFY(layer >= 0);
    f.view->set_active_layer(QString::number(layer));
    QVERIFY(f.view->select_rect(20, 20, 10, 10, QStringLiteral("new"), 0.0));
    const QColor foreground(10, 20, 30);
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100,
                               false));
    QVERIFY2(f.committedOnce(base, "Fill"), "one fill state");
    QCOMPARE(f.view->sample_argb(25, 25), foreground.rgba());
    QCOMPARE(f.view->sample_argb(5, 5), QColor(Qt::white).rgba());

    // A later fill outside the first box grows the same layer again.
    QVERIFY(f.view->select_rect(2, 2, 4, 4, QStringLiteral("new"), 0.0));
    const int next = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100,
                               false));
    QVERIFY2(f.committedOnce(next, "Fill"), "the grown layer takes the second fill");
    QCOMPARE(f.view->sample_argb(3, 3), foreground.rgba());
}

void FillToolsTest::fillsRefuseWhatMemoryCannotHold()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_fill_budget"));
    QVERIFY2(f.ok(), "budget fixture");
    const QColor blue(0, 0, 255);
    const Colors colors(f.tools, blue, Qt::white);
    const QRgb green = QColor(0, 128, 0).rgba();
    struct Restore {
        ~Restore() { pictura::set_available_memory_for_test(-1); }
    } restore;
    pictura::set_available_memory_for_test(64);

    const int base = f.view->history_index();
    frame.setActiveTool(pictura::ToolId::PaintBucket);
    frame.statusBar()->clearMessage();
    f.drag({QPointF(5, 5)});
    QVERIFY(pictura::edit_refused_for_memory());
    QCOMPARE(frame.statusBar()->currentMessage(), pictura::fillMemoryRefusalMessage());

    frame.setActiveTool(pictura::ToolId::Gradient);
    f.drag({QPointF(0, 20), QPointF(39, 20)});
    QVERIFY(pictura::edit_refused_for_memory());

    QVERIFY(!pictura::edit_fill(*f.view, blue.rgba(), -1, QStringLiteral("normal"), 100, false));
    QVERIFY(pictura::edit_refused_for_memory());

    f.view->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    const int selected = f.view->history_index();
    QVERIFY(!pictura::edit_stroke(*f.view, blue.rgba(), 2, 1, QStringLiteral("normal"), 100));
    QVERIFY(pictura::edit_refused_for_memory());
    QCOMPARE(f.view->history_index(), selected);
    QCOMPARE(f.view->sample_argb(5, 5), green);
    QCOMPARE(f.view->sample_argb(20, 20), green);
    f.view->deselect();
    QVERIFY(f.view->history_index() >= base);

    // With the host's memory again, the same fill runs and clears the reason.
    pictura::set_available_memory_for_test(-1);
    const int again = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, blue.rgba(), -1, QStringLiteral("normal"), 100, false));
    QVERIFY(!pictura::edit_refused_for_memory());
    QVERIFY2(f.committedOnce(again, "Fill"), "one fill state");
    QCOMPARE(f.view->sample_argb(5, 5), blue.rgba());
}

// Under a 512 MiB cgroup with 400 MiB already in use, the governor's ceiling
// (512 MiB less 256 MiB of headroom) has no room left: a Paint Bucket click in
// a marquee is refused with the fill message, adds no state and leaves the
// layer's pixels as they were (#1211).
void FillToolsTest::refusedForMemoryShowsStatus()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(0, 128, 0));
    Fixture f(frame, seed, QStringLiteral("pictura_fill_cgroup"));
    QVERIFY2(f.ok(), "cgroup fixture");
    const Colors colors(f.tools, QColor(0, 0, 255), Qt::white);
    const QRgb green = QColor(0, 128, 0).rgba();
    struct Restore {
        ~Restore() { pictura::set_memory_cgroup_for_test(-1, 0); }
    } restore;
    constexpr qint64 kMiB = 1024 * 1024;
    pictura::set_memory_cgroup_for_test(512 * kMiB, 400 * kMiB);

    f.view->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    const int selected = f.view->history_index();
    frame.setActiveTool(pictura::ToolId::PaintBucket);
    frame.statusBar()->clearMessage();
    f.drag({QPointF(15, 15)});
    QVERIFY(pictura::edit_refused_for_memory());
    QCOMPARE(frame.statusBar()->currentMessage(), pictura::fillMemoryRefusalMessage());
    QCOMPARE(f.view->history_index(), selected);
    QCOMPARE(f.view->sample_argb(15, 15), green);
    f.view->deselect();
}

PICTURA_QT_TEST_MAIN(FillToolsTest)
#include "tst_fill_tools.moc"
