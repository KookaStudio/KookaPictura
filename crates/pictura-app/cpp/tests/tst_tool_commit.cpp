// Tool commits on large documents (#719): a stroke presents into the composite
// as it goes and commits only what is still pending, a cancel puts the
// composite back, a shape layer or a fill composites only the region it
// changed (the whole document when a layer style could spread it), and the
// control server's `tool_options` and `pointer` `down`/`move`/`up` drive a
// tool the way the profiler does.

#include <QtTest/QtTest>

#include "control_server.h"
#include "selftest_paint_fixture.h"
#include "panels/brush_preset_picker.h"
#include <QtWidgets/QComboBox>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtGui/QPainter>
#include <QtGui/QTabletEvent>
#include <QtGui/QPointingDevice>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

constexpr quint32 kRed = 0xFFFF0000u;
constexpr quint32 kWhite = 0xFFFFFFFFu;

// A seed with a different colour at every pixel, so a region composited from
// the wrong place, or left stale, shows.
QImage texturedSeed(int w, int h)
{
    QImage seed(w, h, QImage::Format_RGB32);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            seed.setPixel(x, y, qRgb((x * 7) % 256, (y * 5) % 256, (x + y) % 256));
        }
    }
    return seed;
}

// A seed with two disjoint red patches for Quick Selection.
QImage quickSelectionSeed()
{
    QImage seed(64, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter painter(&seed);
    painter.fillRect(8, 10, 8, 16, Qt::red);
    painter.fillRect(40, 10, 8, 16, Qt::red);
    return seed;
}

// Every pixel of the stored composite: a stale band one pixel wide at a
// region's edge must not slip between samples.
QList<quint32> compositeGrid(const pictura::PictureView& view, int w, int h)
{
    QList<quint32> out;
    out.reserve(w * h);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            out.append(view.composite_argb(x, y));
        }
    }
    return out;
}

// Whether the composite a bounded commit left equals a full CPU recomposite.
// `set_gpu_compute` recomposites the whole document.
bool matchesFullRecomposite(pictura::PictureView& view, int w, int h)
{
    const QList<quint32> bounded = compositeGrid(view, w, h);
    view.set_gpu_compute(false);
    return bounded == compositeGrid(view, w, h);
}

pictura::ShapeSpec ellipse(double x0, double y0, double x1, double y1)
{
    pictura::ShapeSpec spec{};
    spec.kind = 2;
    spec.boxed = true;
    spec.x0 = x0;
    spec.y0 = y0;
    spec.x1 = x1;
    spec.y1 = y1;
    spec.align_edges = true;
    return spec;
}

bool gradient(pictura::PictureView& view, double x0, double x1)
{
    return pictura::draw_gradient(view, 0, QString(), kRed, 0xFF0000FFu, 0, QStringLiteral("normal"), 100,
                                  false, false, true, x0, 20.0, x1, 20.0);
}

} // namespace

class ToolCommitTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void aStrokeCommitsOnlyWhatIsPending();
    void aCancelledStrokePutsTheCompositeBack();
    void aSelectionClipsABrushStroke();
    void aSelectionClipsANewLayerStroke();
    void aSelectionClipsAMaskStroke();
    void aShapeLayerCompositesItsBounds();
    void aFillCompositesItsRect();
    void aLayerStyleRecompositesTheDocument();
    void aMagicEraserCompositesItsRegion();
    void aStyledMagicEraserRecompositesWhole();
    void aCancelledMagicEraserJobChangesNothing();
    void magicBackground();
    void magicNoopAndCancel();
    void tabletOptions();
    void tabletWheelDab();
    void ordinaryEraserIgnoresTabletPose();
    void toolOptionsPatchAndReadBack();
    void pointerDownMoveUpPaints();
    void quickSelectionOneStatePerStroke();
    void quickSelectionCancelRestores();
    void quickSelectionSecondStrokeAdds();
    void quickSelectionMoveInsideRegionIsNoop();
    void quickSelectionKeepsMarqueeModeIndependent();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ToolCommitTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void ToolCommitTest::aStrokeCommitsOnlyWhatIsPending()
{
    Fixture f(*window_, texturedSeed(300, 200), QStringLiteral("pictura_commit_stroke"));
    QVERIFY2(f.ok(), "stroke fixture");
    f.view->set_gpu_compute(false);
    const quint64 frame = pictura::frame_revision(*f.view);

    // A 200 px dab is split across threads; the presents patch the composite
    // and the last dabs stay pending until the commit.
    QVERIFY(f.view->begin_paint(kRed, kWhite, 200, 50, 100, 0, 80, 70, 25,
                                QStringLiteral("normal"), false, false));
    for (int i = 0; i < 8; ++i) {
        f.view->paint_dab(40.0 + i * 30.0, 90.0 + (i % 3) * 10.0, 1.0);
        if (i % 3 == 0) {
            f.view->flush_present();
        }
    }
    QVERIFY(f.view->end_paint());
    QCOMPARE(quint64(pictura::frame_revision(*f.view)), frame);
    QVERIFY2(f.view->composite_argb(150, 100) != f.view->composite_argb(150, 2),
             "the stroke reached the composite");
    QVERIFY(matchesFullRecomposite(*f.view, 300, 200));
}

void ToolCommitTest::aCancelledStrokePutsTheCompositeBack()
{
    Fixture f(*window_, texturedSeed(240, 160), QStringLiteral("pictura_commit_cancel"));
    QVERIFY2(f.ok(), "cancel fixture");
    f.view->set_gpu_compute(false);
    const QList<quint32> before = compositeGrid(*f.view, 240, 160);

    QVERIFY(f.view->begin_paint(kRed, kWhite, 150, 100, 100, 0, 100, 100, 25,
                                QStringLiteral("normal"), false, false));
    for (int i = 0; i < 5; ++i) {
        f.view->paint_dab(40.0 + i * 40.0, 80.0, 1.0);
        f.view->flush_present();
    }
    QCOMPARE(f.view->composite_argb(120, 80), kRed);
    f.view->cancel_paint();
    QVERIFY(!f.view->is_painting());
    QCOMPARE(compositeGrid(*f.view, 240, 160), before);
}

// #1362: the active selection is the document editing mask, so a stroke must
// stop at its edge on a layer, on a layer that grows under the brush, and on a
// layer mask.
void ToolCommitTest::aSelectionClipsABrushStroke()
{
    Fixture f(*window_, texturedSeed(64, 64), QStringLiteral("pictura_clip_layer"));
    QVERIFY2(f.ok(), "clip fixture");
    f.view->set_gpu_compute(false);
    const quint32 outsideLeft = f.view->composite_argb(10, 32);
    const quint32 outsideRight = f.view->composite_argb(52, 32);
    QVERIFY(f.view->select_rect(20, 20, 24, 24, QStringLiteral("new"), 0.0));

    const pictura::PaintTip tip{16, 100, 100, 0, 25, 0, 1, 0, 0, 0};
    QVERIFY(pictura::begin_brush(*f.view, kRed, kWhite, tip, 100, 100,
                                 QStringLiteral("normal"), false, false, false, false));
    bool painted = false;
    for (int x = 4; x <= 60; x += 4) {
        painted |= f.view->paint_dab(x, 32.0, 1.0);
    }
    QVERIFY(painted);
    QVERIFY(f.view->end_paint());

    QCOMPARE(f.view->composite_argb(10, 32), outsideLeft);
    QCOMPARE(f.view->composite_argb(52, 32), outsideRight);
    QCOMPARE(f.view->composite_argb(32, 32), kRed);
}

void ToolCommitTest::aSelectionClipsANewLayerStroke()
{
    Fixture f(*window_, texturedSeed(64, 64), QStringLiteral("pictura_clip_grow"));
    QVERIFY2(f.ok(), "grow fixture");
    f.view->set_gpu_compute(false);
    const int added = f.view->add_layer(0);
    QVERIFY(added >= 0);
    f.view->set_active_layer(QString::number(added));
    const quint32 outsideLeft = f.view->composite_argb(10, 32);
    const quint32 outsideRight = f.view->composite_argb(52, 32);
    QVERIFY(f.view->select_rect(20, 20, 24, 24, QStringLiteral("new"), 0.0));

    const pictura::PaintTip tip{16, 100, 100, 0, 25, 0, 1, 0, 0, 0};
    QVERIFY(pictura::begin_brush(*f.view, kRed, kWhite, tip, 100, 100,
                                 QStringLiteral("normal"), false, false, false, false));
    bool painted = false;
    for (int x = 4; x <= 60; x += 4) {
        painted |= f.view->paint_dab(x, 32.0, 1.0);
    }
    QVERIFY(painted);
    QVERIFY(f.view->end_paint());

    QCOMPARE(f.view->composite_argb(10, 32), outsideLeft);
    QCOMPARE(f.view->composite_argb(52, 32), outsideRight);
    QCOMPARE(f.view->composite_argb(32, 32), kRed);
}

void ToolCommitTest::aSelectionClipsAMaskStroke()
{
    Fixture f(*window_, texturedSeed(64, 64), QStringLiteral("pictura_clip_mask"));
    QVERIFY2(f.ok(), "mask clip fixture");
    f.view->set_gpu_compute(false);
    f.view->set_active_layer(QStringLiteral("0"));
    QVERIFY(pictura::layer_mask_add_path(*f.view, QStringLiteral("0"),
                                         QStringLiteral("reveal-all")));
    QVERIFY(pictura::mask_edit_target_set(*f.view, QStringLiteral("0")));
    QVERIFY(f.view->select_rect(20, 20, 24, 24, QStringLiteral("new"), 0.0));

    const pictura::PaintTip tip{16, 100, 100, 0, 25, 0, 1, 0, 0, 0};
    QVERIFY(pictura::begin_brush(*f.view, 0xff000000u, kWhite, tip, 100, 100,
                                 QStringLiteral("normal"), false, false, false, false));
    bool painted = false;
    for (int x = 4; x <= 60; x += 4) {
        painted |= f.view->paint_dab(x, 32.0, 1.0);
    }
    QVERIFY(painted);
    QVERIFY(f.view->end_paint());

    QVERIFY(f.view->mask_selection(QStringLiteral("0"), QStringLiteral("new")));
    QCOMPARE(f.view->selection_coverage(32, 32), 0);
    QCOMPARE(f.view->selection_coverage(10, 32), 255);
    QCOMPARE(f.view->selection_coverage(52, 32), 255);
}

void ToolCommitTest::aShapeLayerCompositesItsBounds()
{
    Fixture f(*window_, texturedSeed(300, 200), QStringLiteral("pictura_commit_shape"));
    QVERIFY2(f.ok(), "shape fixture");
    f.view->set_gpu_compute(false);
    const quint64 frame = pictura::frame_revision(*f.view);
    const quint32 outside = f.view->composite_argb(10, 10);

    pictura::ShapeSpec spec = ellipse(60, 40, 240, 160);
    spec.stroke = true;
    spec.stroke_color = 0xFF00FF00u;
    spec.stroke_width = 6;
    spec.stroke_align = 2;
    QVERIFY(!pictura::shape_add_layer(*f.view, spec, kRed).isEmpty());
    QCOMPARE(quint64(pictura::frame_revision(*f.view)), frame);
    QCOMPARE(f.view->composite_argb(150, 100), kRed);
    QCOMPARE(f.view->composite_argb(10, 10), outside);
    QVERIFY(matchesFullRecomposite(*f.view, 300, 200));
}

void ToolCommitTest::aFillCompositesItsRect()
{
    Fixture f(*window_, texturedSeed(200, 120), QStringLiteral("pictura_commit_fill"));
    QVERIFY2(f.ok(), "fill fixture");
    f.view->set_gpu_compute(false);
    const quint64 frame = pictura::frame_revision(*f.view);
    QVERIFY(f.view->select_rect(30, 20, 90, 60, QStringLiteral("new"), 0.0));
    QVERIFY(gradient(*f.view, 30.0, 120.0));
    QCOMPARE(quint64(pictura::frame_revision(*f.view)), frame);
    QVERIFY(matchesFullRecomposite(*f.view, 200, 120));
}

void ToolCommitTest::aLayerStyleRecompositesTheDocument()
{
    Fixture f(*window_, texturedSeed(200, 120), QStringLiteral("pictura_commit_styled"));
    QVERIFY2(f.ok(), "styled fixture");
    f.view->set_gpu_compute(false);
    const int added = f.view->add_layer(0);
    const QString top = QString::number(added);
    QVERIFY(pictura::layer_style_set(*f.view, top, QStringLiteral("colorOverlay.on"), 1.0));
    pictura::layer_style_commit(*f.view, QStringLiteral("Layer Style"));
    f.view->set_active_layer(top);

    const quint64 frame = pictura::frame_revision(*f.view);
    QVERIFY(gradient(*f.view, 20.0, 80.0));
    QVERIFY2(quint64(pictura::frame_revision(*f.view)) != frame,
             "a styled document must recomposite whole");
    QVERIFY(matchesFullRecomposite(*f.view, 200, 120));
}

void ToolCommitTest::aMagicEraserCompositesItsRegion()
{
    Fixture f(*window_, texturedSeed(200, 120), QStringLiteral("pictura_commit_magic"));
    QVERIFY2(f.ok(), "magic eraser fixture");
    f.view->set_gpu_compute(false);
    const int base = f.view->history_index();
    const quint64 frame = pictura::frame_revision(*f.view);
    QVERIFY(pictura::magic_erase_at(*f.view, 100, 60, 0, false, true, false, 100, kWhite));
    QCOMPARE(quint64(pictura::frame_revision(*f.view)), frame);
    QVERIFY2(f.committedOnce(base, "Magic Eraser"), "one magic eraser state");
    QVERIFY(matchesFullRecomposite(*f.view, 200, 120));
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->history_index(), base);
    QVERIFY(matchesFullRecomposite(*f.view, 200, 120));
}

void ToolCommitTest::aStyledMagicEraserRecompositesWhole()
{
    Fixture f(*window_, texturedSeed(200, 120), QStringLiteral("pictura_commit_magic_styled"));
    QVERIFY2(f.ok(), "styled magic eraser fixture");
    f.view->set_gpu_compute(false);
    const QString styled = f.view->active_layer_path();
    QVERIFY(!styled.isEmpty());
    QVERIFY(f.view->layer_from_background(styled));
    QVERIFY(pictura::layer_style_set(*f.view, styled, QStringLiteral("colorOverlay.on"), 1.0));
    pictura::layer_style_commit(*f.view, QStringLiteral("Layer Style"));
    const quint64 frame = pictura::frame_revision(*f.view);
    QVERIFY(pictura::magic_erase_at(*f.view, 100, 60, 0, false, true, false, 100, kWhite));
    QVERIFY2(quint64(pictura::frame_revision(*f.view)) != frame,
             "a styled document must recomposite whole");
    QVERIFY(matchesFullRecomposite(*f.view, 200, 120));
}

void ToolCommitTest::aCancelledMagicEraserJobChangesNothing()
{
    Fixture f(*window_, texturedSeed(2100, 2000), QStringLiteral("pictura_commit_magic_job"));
    QVERIFY2(f.ok(), "magic eraser job fixture");
    f.view->set_gpu_compute(false);
    if (f.view->layer_kind(0) != QStringLiteral("background"))
        QVERIFY(f.view->background_from_layer(QStringLiteral("0")));
    const int base = f.view->history_index();
    const quint32 before = f.view->composite_argb(1000, 1000);
    pictura::document_job_arm(*f.view, true);
    QVERIFY(pictura::magic_erase_at(*f.view, 1000, 1000, 255, false, false, false, 100, kWhite));
    pictura::document_job_cancel(*f.view);
    QVERIFY(!pictura::document_job_finish(*f.view));
    pictura::document_job_arm(*f.view, false);
    QCOMPARE(f.view->history_index(), base);
    QCOMPARE(f.view->layer_kind(0), QStringLiteral("background"));
    QCOMPARE(f.view->composite_argb(1000, 1000), before);
}

void ToolCommitTest::magicBackground()
{
    for (bool job : {false, true}) {
        Fixture f(*window_, texturedSeed(64, 40), QStringLiteral("pictura_magic_background"));
        QVERIFY(f.ok());
        if (f.view->layer_kind(0) != QStringLiteral("background"))
            QVERIFY(f.view->background_from_layer(QStringLiteral("0")));
        QCOMPARE(f.view->layer_kind(0), QStringLiteral("background"));
        const int base = f.view->history_index();
        pictura::document_job_arm(*f.view, job);
        QVERIFY(pictura::magic_erase_at(*f.view, 20, 20, 0, false, true, false, 100, kWhite));
        if (job)
            QVERIFY(pictura::document_job_finish(*f.view));
        pictura::document_job_arm(*f.view, false);
        QVERIFY(f.committedOnce(base, "Magic Eraser"));
        QVERIFY(f.view->layer_kind(0) != QStringLiteral("background"));
        QCOMPARE(qAlpha(f.view->sample_argb(20, 20)), 0);
        QVERIFY(f.view->undo());
        QCOMPARE(f.view->layer_kind(0), QStringLiteral("background"));
        QCOMPARE(qAlpha(f.view->sample_argb(20, 20)), 255);
        QVERIFY(f.view->redo());
        QVERIFY(f.view->layer_kind(0) != QStringLiteral("background"));
        QCOMPARE(qAlpha(f.view->sample_argb(20, 20)), 0);
    }
}

void ToolCommitTest::magicNoopAndCancel()
{
    for (bool job : {false, true}) {
        Fixture f(*window_, texturedSeed(64, 40), QStringLiteral("pictura_magic_noop"));
        QVERIFY(f.ok());
        if (f.view->layer_kind(0) != QStringLiteral("background"))
            QVERIFY(f.view->background_from_layer(QStringLiteral("0")));
        const int base = f.view->history_index();
        const quint32 before = f.view->composite_argb(20, 20);
        pictura::document_job_arm(*f.view, job);
        const bool begun = pictura::magic_erase_at(*f.view, 20, 20, 0, false, true, false, 0, kWhite);
        if (job && begun)
            QVERIFY(!pictura::document_job_finish(*f.view));
        pictura::document_job_arm(*f.view, false);
        QCOMPARE(f.view->history_index(), base);
        QCOMPARE(f.view->layer_kind(0), QStringLiteral("background"));
        QCOMPARE(f.view->composite_argb(20, 20), before);
    }
}

void ToolCommitTest::tabletWheelDab()
{
    QImage seed(200, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("pictura_eraser_wheel"));
    QVERIFY(f.ok());
    f.canvas->setTabletTracking(true);
    f.tools->setActiveTool(pictura::ToolId::BackgroundEraser);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::BackgroundEraser);
    auto* group = f.tools->optionsFor<pictura::BackgroundEraseGroup>(pictura::ToolId::BackgroundEraser);
    QVERIFY(paint && group);
    paint->setSize(20);
    paint->setHardness(100);
    auto options = group->get();
    options.sampling = 2;
    options.limits = 0;
    options.sizeControl = 2;
    options.toleranceControl = 0;
    group->set(options);
    f.tools->setBackground(Qt::white);
    const auto caps = QInputDevice::Capability::Position | QInputDevice::Capability::Pressure;
    QPointingDevice wheel(QStringLiteral("wheel"), 4, QInputDevice::DeviceType::Airbrush,
                          QPointingDevice::PointerType::Pen, caps | QInputDevice::Capability::TangentialPressure, 1, 1);
    QPointingDevice plain(QStringLiteral("plain"), 5, QInputDevice::DeviceType::Stylus,
                          QPointingDevice::PointerType::Pen, caps, 1, 1);
    const QPointF pos(10, 10);
    auto dab = [&](QPointingDevice& device, double value, double x, double pressure = 1.0) {
        QTabletEvent event(QEvent::TabletMove, &device, pos, pos, pressure, 0, 0, value, 0, 0,
                           Qt::NoModifier, Qt::NoButton, Qt::NoButton);
        QApplication::sendEvent(f.canvas, &event);
        f.canvas->mousePressed(QPointF(x, 20), Qt::LeftButton, Qt::NoModifier);
        f.canvas->mouseReleased(QPointF(x, 20));
    };
    dab(wheel, 0, 20);
    dab(wheel, 1, 50);
    dab(plain, 0, 80);
    QCOMPARE(qAlpha(f.view->sample_argb(25, 20)), 255);
    QCOMPARE(qAlpha(f.view->sample_argb(55, 20)), 0);
    QCOMPARE(qAlpha(f.view->sample_argb(85, 20)), 0);
    QPointingDevice wheelWithoutPressure(QStringLiteral("wheel only"), 6, QInputDevice::DeviceType::Airbrush,
        QPointingDevice::PointerType::Pen, QInputDevice::Capability::Position | QInputDevice::Capability::TangentialPressure, 1, 1);
    options.sizeControl = 1;
    group->set(options);
    dab(wheelWithoutPressure, 0, 110, 0.1);
    QCOMPARE(qAlpha(f.view->sample_argb(115, 20)), 0);
    options.sizeControl = 2;
    group->set(options);
    dab(wheelWithoutPressure, 0.25, 145, 0.1);
    dab(wheelWithoutPressure, 0.5, 175, 0.1);
    QCOMPARE(qAlpha(f.view->sample_argb(148, 20)), 255);
    QCOMPARE(qAlpha(f.view->sample_argb(178, 20)), 0);
}

void ToolCommitTest::ordinaryEraserIgnoresTabletPose()
{
    QImage seed(64, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("pictura_ordinary_eraser_pose"));
    QVERIFY(f.ok());
    if (f.view->layer_kind(0) == QStringLiteral("background"))
        QVERIFY(f.view->layer_from_background(QStringLiteral("0")));
    f.tools->setActiveTool(pictura::ToolId::Eraser);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Eraser);
    QVERIFY(paint);
    paint->setSize(16);
    paint->setHardness(100);
    f.tools->setPressure(0.0);
    f.canvas->mousePressed(QPointF(16, 20), Qt::LeftButton, Qt::NoModifier);
    f.canvas->mouseReleased(QPointF(16, 20));
    f.tools->setPressure(1.0);
    f.canvas->mousePressed(QPointF(48, 20), Qt::LeftButton, Qt::NoModifier);
    f.canvas->mouseReleased(QPointF(48, 20));
    QCOMPARE(f.view->sample_argb(20, 20), f.view->sample_argb(52, 20));
    QCOMPARE(qAlpha(f.view->sample_argb(20, 20)), 0);
}

void ToolCommitTest::tabletOptions()
{
    QImage seed(32, 32, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("pictura_eraser_options"));
    QVERIFY(f.ok());
    f.tools->setActiveTool(pictura::ToolId::BackgroundEraser);
    pictura::BrushPresetPicker picker(f.tools, window_.get());
    picker.popUpAt(QPoint(10, 10));
    auto* size = picker.findChild<QComboBox*>(QStringLiteral("optionsBackgroundEraseSizeControl"));
    auto* tolerance = picker.findChild<QComboBox*>(QStringLiteral("optionsBackgroundEraseToleranceControl"));
    QVERIFY(size && tolerance);
    QCOMPARE(size->count(), 3);
    QCOMPARE(tolerance->count(), 3);
    size->setCurrentIndex(1);
    tolerance->setCurrentIndex(2);
    f.tools->setActiveTool(pictura::ToolId::Brush);
    picker.popUpAt(QPoint(10, 10));
    QVERIFY(!size->isVisible());
    f.tools->setActiveTool(pictura::ToolId::BackgroundEraser);
    picker.popUpAt(QPoint(10, 10));
    QCOMPARE(size->currentIndex(), 1);
    QCOMPARE(tolerance->currentIndex(), 2);
    const auto options = f.tools->optionsFor<pictura::BackgroundEraseGroup>(pictura::ToolId::BackgroundEraser)->get();
    QCOMPARE(options.sizeControl, 1);
    QCOMPARE(options.toleranceControl, 2);
}

void ToolCommitTest::toolOptionsPatchAndReadBack()
{
    pictura::ControlServer server(window_.get(), QString());
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    const int size = tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->size();

    const QJsonObject patched = server.dispatch(
        QStringLiteral("tool_options"),
        {{QStringLiteral("options"),
          QJsonObject{{QStringLiteral("brush"), QJsonObject{{QStringLiteral("size"), 321}}}}}});
    QVERIFY(patched.value(QStringLiteral("ok")).toBool());
    const QJsonObject options =
        patched.value(QStringLiteral("result")).toObject().value(QStringLiteral("options")).toObject();
    QCOMPARE(options.value(QStringLiteral("brush")).toObject().value(QStringLiteral("size")).toInt(),
             321);
    QCOMPARE(tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->size(), 321);

    const QJsonObject read = server.dispatch(QStringLiteral("tool_options"), {});
    QVERIFY(read.value(QStringLiteral("ok")).toBool());
    QVERIFY(read.value(QStringLiteral("result")).toObject().contains(QStringLiteral("options")));

    const QJsonObject bad = server.dispatch(QStringLiteral("tool_options"),
                                            {{QStringLiteral("options"), 5}});
    QVERIFY(!bad.value(QStringLiteral("ok")).toBool());
    QCOMPARE(bad.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toString(),
             QStringLiteral("invalid_param"));

    tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(size);
}

void ToolCommitTest::pointerDownMoveUpPaints()
{
    QImage seed(120, 60, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(*window_, seed, QStringLiteral("pictura_commit_pointer"));
    QVERIFY2(f.ok(), "pointer fixture");
    paint_fixture::BrushState brush(f.tools);
    f.tools->setForeground(Qt::red);
    pictura::ControlServer server(window_.get(), QString());
    QVERIFY(server.dispatch(QStringLiteral("set_tool"), {{QStringLiteral("tool"), QStringLiteral("brush")}})
                .value(QStringLiteral("ok"))
                .toBool());
    QVERIFY(server
                .dispatch(QStringLiteral("tool_options"),
                          {{QStringLiteral("options"),
                            QJsonObject{{QStringLiteral("brush"),
                                         QJsonObject{{QStringLiteral("size"), 9},
                                                     {QStringLiteral("hardness"), 100},
                                                     {QStringLiteral("opacity"), 100},
                                                     {QStringLiteral("flow"), 100}}}}}})
                .value(QStringLiteral("ok"))
                .toBool());
    const int base = f.view->history_count();
    auto pointer = [&](const QString& op, double x) {
        return server
            .dispatch(QStringLiteral("pointer"), {{QStringLiteral("op"), op},
                                                  {QStringLiteral("space"), QStringLiteral("image")},
                                                  {QStringLiteral("x"), x},
                                                  {QStringLiteral("y"), 30.0}})
            .value(QStringLiteral("ok"))
            .toBool();
    };
    QVERIFY(pointer(QStringLiteral("down"), 20.0));
    QVERIFY(f.view->is_painting());
    for (double x = 30.0; x <= 100.0; x += 10.0) {
        QVERIFY(pointer(QStringLiteral("move"), x));
    }
    QVERIFY(pointer(QStringLiteral("up"), 100.0));
    QVERIFY(!f.view->is_painting());
    QCOMPARE(f.view->history_count(), base + 1);
    QCOMPARE(f.view->sample_argb(60, 30), kRed);
    QCOMPARE(f.view->sample_argb(60, 5), kWhite);

    // A plain move after the release carries no button: nothing paints.
    QVERIFY(pointer(QStringLiteral("move"), 10.0));
    QCOMPARE(f.view->history_count(), base + 1);

    // A second `down` while one is held is refused; a `click` releases the
    // held button, so a later plain move paints nothing.
    QVERIFY(pointer(QStringLiteral("down"), 20.0));
    QVERIFY(!pointer(QStringLiteral("down"), 30.0));
    QVERIFY(pointer(QStringLiteral("click"), 30.0));
    QVERIFY(!f.view->is_painting());
    const int afterClick = f.view->history_count();
    QVERIFY(pointer(QStringLiteral("move"), 110.0));
    QVERIFY(!f.view->is_painting());
    QCOMPARE(f.view->history_count(), afterClick);
}

void ToolCommitTest::quickSelectionOneStatePerStroke()
{
    Fixture f(*window_, quickSelectionSeed(), QStringLiteral("pictura_quick_selection"));
    QVERIFY2(f.ok(), "quick selection fixture");
    auto* selection =
        f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::QuickSelection);
    QVERIFY(selection);
    selection->setCombineMode(pictura::SelectionMode::New);
    f.tools->setActiveTool(pictura::ToolId::QuickSelection);
    const int base = f.view->history_count();

    f.drag({QPointF(10, 10), QPointF(44, 10)});

    QVERIFY2(f.view->selection_coverage(10, 10) > 0, "first region selected");
    QVERIFY2(f.view->selection_coverage(44, 10) > 0, "second region selected");
    QCOMPARE(f.view->selection_coverage(30, 30), 0);
    QCOMPARE(f.view->history_count(), base + 1);
    QCOMPARE(f.view->history_label(f.view->history_index()), QStringLiteral("Selection"));
    QCOMPARE(selection->combineMode(), pictura::SelectionMode::Add);
}

void ToolCommitTest::quickSelectionCancelRestores()
{
    Fixture f(*window_, quickSelectionSeed(), QStringLiteral("pictura_quick_selection_cancel"));
    QVERIFY2(f.ok(), "quick selection cancel fixture");
    auto* selection =
        f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::QuickSelection);
    QVERIFY(selection);
    selection->setCombineMode(pictura::SelectionMode::New);
    f.tools->setActiveTool(pictura::ToolId::QuickSelection);
    QVERIFY(f.view->select_rect(0, 0, 6, 6, QStringLiteral("new"), 0.0));
    const int base = f.view->history_count();
    const int before = f.view->selection_coverage(2, 2);

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, 0);
    f.canvas->mouseMoved(QPointF(12, 10));
    QVERIFY(f.tools->handleEscape());
    f.canvas->mouseReleased(QPointF(12, 10));

    QCOMPARE(f.view->history_count(), base);
    QCOMPARE(f.view->selection_coverage(2, 2), before);
    QCOMPARE(f.view->selection_coverage(10, 10), 0);
}

void ToolCommitTest::quickSelectionSecondStrokeAdds()
{
    Fixture f(*window_, quickSelectionSeed(),
              QStringLiteral("pictura_quick_selection_second"));
    QVERIFY2(f.ok(), "quick selection second fixture");
    auto* selection =
        f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::QuickSelection);
    QVERIFY(selection);
    selection->setCombineMode(pictura::SelectionMode::New);
    f.tools->setActiveTool(pictura::ToolId::QuickSelection);
    const int base = f.view->history_count();

    f.drag({QPointF(10, 10)});
    QVERIFY2(f.view->selection_coverage(10, 10) > 0, "first stroke selected");
    QCOMPARE(selection->combineMode(), pictura::SelectionMode::Add);

    f.drag({QPointF(44, 10)});
    QVERIFY2(f.view->selection_coverage(10, 10) > 0, "first region kept");
    QVERIFY2(f.view->selection_coverage(44, 10) > 0, "second stroke added");
    QCOMPARE(f.view->history_count(), base + 2);
}

void ToolCommitTest::quickSelectionMoveInsideRegionIsNoop()
{
    int changes = 0;
    Fixture f(*window_, quickSelectionSeed(), QStringLiteral("pictura_quick_selection_move"));
    QVERIFY2(f.ok(), "quick selection move fixture");
    auto* selection =
        f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::QuickSelection);
    QVERIFY(selection);
    selection->setCombineMode(pictura::SelectionMode::New);
    f.tools->setActiveTool(pictura::ToolId::QuickSelection);
    QObject::connect(f.view, &pictura::PictureView::changed, f.view,
                     [&changes]() { ++changes; });

    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, 0);
    QVERIFY2(changes >= 1, "the press previews");
    const int afterPress = changes;
    const int base = f.view->history_count();
    const int before = f.view->selection_coverage(10, 10);
    QVERIFY(before > 0);

    for (int i = 0; i < 24; ++i) {
        f.canvas->mouseMoved(QPointF(10 + i % 5, 10 + i / 5));
    }
    QCOMPARE(changes, afterPress);
    QCOMPARE(f.view->selection_coverage(10, 10), before);
    QCOMPARE(f.view->history_count(), base);

    f.canvas->mouseReleased(QPointF(14, 14));
    QCOMPARE(f.view->history_count(), base + 1);
}

void ToolCommitTest::quickSelectionKeepsMarqueeModeIndependent()
{
    Fixture f(*window_, quickSelectionSeed(),
              QStringLiteral("pictura_quick_selection_marquee"));
    QVERIFY2(f.ok(), "quick selection marquee fixture");
    auto* quick =
        f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::QuickSelection);
    auto* marquee =
        f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::Marquee);
    QVERIFY(quick && marquee);
    quick->setCombineMode(pictura::SelectionMode::New);
    marquee->setCombineMode(pictura::SelectionMode::New);

    f.tools->setActiveTool(pictura::ToolId::QuickSelection);
    f.drag({QPointF(10, 10)});
    QVERIFY2(f.view->selection_coverage(10, 10) > 0, "quick selection selected");
    QCOMPARE(quick->combineMode(), pictura::SelectionMode::Add);
    QCOMPARE(marquee->combineMode(), pictura::SelectionMode::New);

    f.tools->setActiveTool(pictura::ToolId::Marquee);
    f.drag({QPointF(20, 10), QPointF(30, 20)});
    QCOMPARE(f.view->selection_coverage(10, 10), 0);
    QVERIFY2(f.view->selection_coverage(25, 15) > 0, "the marquee replaced the selection");
    QCOMPARE(marquee->combineMode(), pictura::SelectionMode::New);
}

PICTURA_QT_TEST_MAIN(ToolCommitTest)
#include "tst_tool_commit.moc"
