// The live path mirror (#691), a Kooka Pictura extension: the Pen and shape
// tools mirror what they draw about a vertical or horizontal axis.

#include <QtTest/QtTest>

#include "selftest_paint_fixture.h"
#include "tool_options_json.h"

#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include <QtWidgets/QComboBox>

#include <cmath>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using pictura::PenGroup;
using pictura::PenOptions;
using pictura::ShapeGroup;
using pictura::ShapeOptions;
using pictura::ToolId;

constexpr QRgb kRed = 0xffff0000;
constexpr QRgb kWhite = 0xffffffff;

// Saves the Pen and shape options and the foreground, and restores them.
struct MirrorState {
    pictura::ToolController* tools;
    PenOptions pen;
    ShapeOptions shape;
    QColor foreground;

    explicit MirrorState(pictura::ToolController* t)
        : tools(t)
        , pen(t->optionsFor<PenGroup>(ToolId::Pen)->get())
        , shape(t->optionsFor<ShapeGroup>(ToolId::Rectangle)->get())
        , foreground(t->foreground())
    {
        tools->setForeground(Qt::red);
        tools->optionsFor<PenGroup>(ToolId::Pen)->set({});
        tools->optionsFor<ShapeGroup>(ToolId::Rectangle)->set({});
    }
    ~MirrorState()
    {
        tools->setForeground(foreground);
        tools->optionsFor<PenGroup>(ToolId::Pen)->set(pen);
        tools->optionsFor<ShapeGroup>(ToolId::Rectangle)->set(shape);
    }
};

// A 200 x 100 white document at 100 % zoom, so the 8-pixel hit radius is 8 px.
QImage seed()
{
    QImage image(200, 100, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

void atFullSize(const Fixture& f) { f.canvas->setZoom(1.0, QPointF()); }

// The Pen in `mode` (1 Path by default) with Mirror `axis` at `position`.
void penMirror(const Fixture& f, int axis, double position = 0.5, int mode = 1)
{
    auto* group = f.tools->optionsFor<PenGroup>(ToolId::Pen);
    PenOptions o = group->get();
    o.mode = mode;
    o.mirrorAxis = axis;
    o.mirrorPosition = position;
    group->set(o);
}

void shapeMirror(const Fixture& f, int axis, int mode = 0, double position = 0.5)
{
    auto* group = f.tools->optionsFor<ShapeGroup>(ToolId::Rectangle);
    ShapeOptions o = group->get();
    o.mode = mode;
    o.mirrorAxis = axis;
    o.mirrorPosition = position;
    group->set(o);
}

void click(const Fixture& f, const QPointF& p) { f.drag({p}); }

void pressEnter(const Fixture& f) { QTest::keyClick(f.canvas, Qt::Key_Return); }

QList<QPointF> anchors(const Fixture& f, int sp)
{
    QList<QPointF> out;
    for (int pt = 0; pt < pictura::path_point_count(*f.view, sp); ++pt) {
        const auto p = pictura::path_point(*f.view, sp, pt);
        out.append(QPointF(p[0], p[1]));
    }
    return out;
}

// The subpaths of a flat `NaN, closed` marked outline, as anchor lists.
QList<QList<QPointF>> outlineAnchors(const ::rust::Vec<double>& coords)
{
    QList<QList<QPointF>> out;
    for (size_t i = 0; i + 5 < coords.size(); i += 6) {
        if (std::isnan(coords[i])) {
            out.append(QList<QPointF>());
        } else if (!out.isEmpty()) {
            out.last().append(QPointF(coords[i], coords[i + 1]));
        }
    }
    return out;
}

bool sameSet(QList<QPointF> a, QList<QPointF> b)
{
    const auto less = [](const QPointF& p, const QPointF& q) {
        return p.x() < q.x() || (p.x() == q.x() && p.y() < q.y());
    };
    std::sort(a.begin(), a.end(), less);
    std::sort(b.begin(), b.end(), less);
    return a == b;
}

QList<QPointF> reflectedX(const QList<QPointF>& points, double at)
{
    QList<QPointF> out;
    for (const QPointF& p : points) {
        out.append(QPointF(2.0 * at - p.x(), p.y()));
    }
    return out;
}

} // namespace

class PathMirrorTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void defaultsAreOffAndCentred();
    void mirrorOptionsRoundTrip();
    void axisIsDrawnAtTheCentre();
    void draggingTheAxisMovesIt();
    void penPreviewsTheMirror();
    void anchorSnapsOntoTheAxis();
    void halfOutlineClosesOnTheAxis();
    void closingAddsTheMirrorInOneStep();
    void freeformStrokeIsMirrored();
    void toolSwitchRecordsMirrorPath();
    void resumedSubpathIsNotMirrored();
    void mirrorOffDrawsNormally();
    void rectangleLandsWithItsMirror();
    void shapePreviewShowsTheMirror();
    void overlappingShapeIsUnited();
    void pixelsModeFillsBothHalves();
    void mirrorOffLandsOneShape();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PathMirrorTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    // Exact geometry: no snapping to the document edges or guides.
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void PathMirrorTest::defaultsAreOffAndCentred()
{
    QCOMPARE(PenOptions{}.mirrorAxis, 0);
    QCOMPARE(PenOptions{}.mirrorPosition, 0.5);
    QCOMPARE(ShapeOptions{}.mirrorAxis, 0);
    QCOMPARE(ShapeOptions{}.mirrorPosition, 0.5);

    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_defaults"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    const auto pen = window_->findChildren<QComboBox*>(QStringLiteral("optionsPenMirror"));
    const auto shape = window_->findChildren<QComboBox*>(QStringLiteral("optionsShapeMirror"));
    QVERIFY2(!pen.isEmpty() && !shape.isEmpty(), "Mirror combos on the Pen and Shape bars");
    for (QComboBox* combo : pen + shape) {
        QCOMPARE(combo->count(), 3);
        QCOMPARE(combo->currentIndex(), 0);
    }
}

void PathMirrorTest::mirrorOptionsRoundTrip()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_persist"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    auto* pen = f.tools->optionsFor<PenGroup>(ToolId::Pen);

    // The bar's combo writes the axis.
    auto* combo = window_->findChild<QComboBox*>(QStringLiteral("optionsPenMirror"));
    QVERIFY(combo != nullptr);
    combo->setCurrentIndex(2);
    QCOMPARE(pen->get().mirrorAxis, 2);

    PenOptions o = pen->get();
    o.mirrorPosition = 0.25;
    pen->set(o);
    const QJsonObject saved = pictura::toolOptionsToJson(*f.tools);
    pen->set({});
    pictura::applyToolOptionsJson(*f.tools, saved);
    QCOMPARE(pen->get().mirrorAxis, 2);
    QCOMPARE(pen->get().mirrorPosition, 0.25);
}

void PathMirrorTest::axisIsDrawnAtTheCentre()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_axis"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    QCOMPARE(f.canvas->pathOverlayMirrorAxisForTest(), QLineF(100, 0, 100, 100));
    penMirror(f, 2);
    QCOMPARE(f.canvas->pathOverlayMirrorAxisForTest(), QLineF(0, 50, 200, 50));
    penMirror(f, 0);
    QVERIFY(f.canvas->pathOverlayMirrorAxisForTest().isNull());
}

void PathMirrorTest::draggingTheAxisMovesIt()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_drag"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    const int base = f.view->history_index();
    const int subpaths = pictura::path_subpath_count(*f.view);
    f.drag({QPointF(100, 0), QPointF(80, 0), QPointF(50, 0)});
    QCOMPARE(f.tools->optionsFor<PenGroup>(ToolId::Pen)->get().mirrorPosition, 0.25);
    QCOMPARE(f.canvas->pathOverlayMirrorAxisForTest(), QLineF(50, 0, 50, 100));
    QCOMPARE(f.view->history_index(), base);
    QCOMPARE(pictura::path_subpath_count(*f.view), subpaths);

    // The shape tools drag their own axis the same way.
    window_->setActiveTool(ToolId::Rectangle);
    shapeMirror(f, 2);
    const int layers = f.view->layer_count();
    f.canvas->mousePressed(QPointF(0, 50), Qt::LeftButton, 0);
    f.canvas->mouseMoved(QPointF(0, 70));
    // The overlay follows the grip during the drag, not only on release.
    QCOMPARE(f.canvas->pathOverlayMirrorAxisForTest(), QLineF(0, 70, 200, 70));
    f.canvas->mouseMoved(QPointF(0, 75));
    f.canvas->mouseReleased(QPointF(0, 75));
    QCOMPARE(f.tools->optionsFor<ShapeGroup>(ToolId::Rectangle)->get().mirrorPosition, 0.75);
    QCOMPARE(f.canvas->pathOverlayMirrorAxisForTest(), QLineF(0, 75, 200, 75));
    QCOMPARE(f.view->layer_count(), layers);
    QCOMPARE(f.view->history_index(), base);
}

void PathMirrorTest::penPreviewsTheMirror()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_preview"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    click(f, QPointF(60, 20));
    click(f, QPointF(60, 80));
    QCOMPARE(pictura::path_point_count(*f.view, 0), 2);
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    const QRectF preview = f.canvas->pathOverlayPreviewForTest().boundingRect();
    QVERIFY2(qAbs(preview.right() - 140.0) < 0.01 && qAbs(preview.top() - 20.0) < 0.01
                 && qAbs(preview.bottom() - 80.0) < 0.01,
             "the reflected segment at x = 140 is previewed");
    pressEnter(f);
}

void PathMirrorTest::anchorSnapsOntoTheAxis()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_snap"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    click(f, QPointF(103, 50));
    click(f, QPointF(120, 60));
    QCOMPARE(anchors(f, 0).at(0), QPointF(100, 50));
    QCOMPARE(anchors(f, 0).at(1), QPointF(120, 60));
    pressEnter(f);
}

void PathMirrorTest::halfOutlineClosesOnTheAxis()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_join"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    click(f, QPointF(100, 10));
    click(f, QPointF(60, 50));
    click(f, QPointF(100, 90));
    pressEnter(f);
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QVERIFY(pictura::path_subpath_closed(*f.view, 0));
    QCOMPARE(anchors(f, 0),
             (QList<QPointF>{{100, 10}, {60, 50}, {100, 90}, {140, 50}}));
}

void PathMirrorTest::closingAddsTheMirrorInOneStep()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_close"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    const int base = f.view->history_index();
    for (const QPointF& p : {QPointF(10, 10), QPointF(40, 10), QPointF(10, 40)}) {
        click(f, p);
    }
    click(f, QPointF(10, 10));
    QVERIFY2(f.committedOnce(base + 3, "Close Path"), "one Close Path state");
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(pictura::path_subpath_closed(*f.view, 1));
    QVERIFY(sameSet(anchors(f, 1), reflectedX(anchors(f, 0), 100)));

    QVERIFY(f.view->undo());
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QVERIFY(!pictura::path_subpath_closed(*f.view, 0));
}

void PathMirrorTest::freeformStrokeIsMirrored()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_freeform"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::FreeformPen);
    penMirror(f, 1);
    QList<QPointF> stroke;
    for (int i = 0; i <= 40; ++i) {
        stroke.append(QPointF(20 + i, 20 + i * (i % 2 ? 1.0 : 0.9)));
    }
    const int base = f.view->history_index();
    f.drag(stroke);
    QVERIFY2(f.committedOnce(base, "Freeform Pen"), "one Freeform Pen state");
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(sameSet(anchors(f, 1), reflectedX(anchors(f, 0), 100)));
}

void PathMirrorTest::toolSwitchRecordsMirrorPath()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_finish"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 1);
    click(f, QPointF(20, 20));
    click(f, QPointF(60, 30));
    const int base = f.view->history_index();
    window_->setActiveTool(ToolId::Move);
    QVERIFY2(f.committedOnce(base, "Mirror Path"), "one Mirror Path state");
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QCOMPARE(anchors(f, 1), (QList<QPointF>{{140, 30}, {180, 20}}));

    QVERIFY(f.view->undo());
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QCOMPARE(anchors(f, 0), (QList<QPointF>{{20, 20}, {60, 30}}));
}

void PathMirrorTest::resumedSubpathIsNotMirrored()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_resume"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 0);
    click(f, QPointF(20, 20));
    click(f, QPointF(60, 30));
    pressEnter(f);
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);

    penMirror(f, 1);
    click(f, QPointF(60, 30));
    QCOMPARE(pictura::path_editing_subpath(*f.view), 0);
    click(f, QPointF(70, 60));
    pressEnter(f);
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QCOMPARE(pictura::path_point_count(*f.view, 0), 3);
}

void PathMirrorTest::mirrorOffDrawsNormally()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_off"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Pen);
    penMirror(f, 0);
    click(f, QPointF(100, 10));
    click(f, QPointF(60, 50));
    QVERIFY(f.canvas->pathOverlayMirrorAxisForTest().isNull());
    pressEnter(f);
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QVERIFY(!pictura::path_subpath_closed(*f.view, 0));
    QCOMPARE(anchors(f, 0), (QList<QPointF>{{100, 10}, {60, 50}}));
}

void PathMirrorTest::rectangleLandsWithItsMirror()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_rect"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Rectangle);
    shapeMirror(f, 1);
    const int layers = f.view->layer_count();
    const int base = f.view->history_index();
    f.drag({QPointF(10, 10), QPointF(25, 25), QPointF(40, 40)});
    QCOMPARE(f.view->layer_count(), layers + 1);
    QCOMPARE(f.view->history_index(), base + 1);
    const auto outline = outlineAnchors(pictura::shape_active_outline(*f.view));
    QCOMPARE(outline.size(), 2);
    QVERIFY(sameSet(outline.at(1), reflectedX(outline.at(0), 100)));
    for (const QPointF& p : outline.at(1)) {
        QVERIFY(p.x() >= 160.0 && p.x() <= 190.0);
    }
    QVERIFY(!pictura::path_target_is_live_shape(*f.view));
    QCOMPARE(f.view->sample_argb(25, 25), kRed);
    QCOMPARE(f.view->sample_argb(175, 25), kRed);
    QCOMPARE(f.view->sample_argb(100, 25), kWhite);
}

void PathMirrorTest::shapePreviewShowsTheMirror()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_shape_preview"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Rectangle);
    shapeMirror(f, 1);
    f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, 0);
    f.canvas->mouseMoved(QPointF(25, 25));
    f.canvas->mouseMoved(QPointF(40, 40));
    const QRectF bounds = f.canvas->pathOverlayPreviewForTest().boundingRect();
    f.canvas->mouseReleased(QPointF(40, 40));
    QCOMPARE(bounds, QRectF(10, 10, 180, 30));
}

void PathMirrorTest::overlappingShapeIsUnited()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_union"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Ellipse);
    shapeMirror(f, 1);
    f.drag({QPointF(70, 20), QPointF(90, 50), QPointF(110, 80)});
    // The ellipse spans x 70-110 and its reflection 90-130: the overlap is
    // filled, not cut out by the even-odd rule.
    QCOMPARE(f.view->sample_argb(100, 50), kRed);
    QCOMPARE(f.view->sample_argb(78, 50), kRed);
    QCOMPARE(f.view->sample_argb(122, 50), kRed);
    QCOMPARE(f.view->sample_argb(140, 50), kWhite);
    QVERIFY(!pictura::path_target_is_live_shape(*f.view));
}

void PathMirrorTest::pixelsModeFillsBothHalves()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_pixels"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Rectangle);
    shapeMirror(f, 2, 2);
    const int layers = f.view->layer_count();
    f.drag({QPointF(10, 10), QPointF(25, 20), QPointF(40, 30)});
    QCOMPARE(f.view->layer_count(), layers);
    QCOMPARE(f.view->sample_argb(25, 20), kRed);
    QCOMPARE(f.view->sample_argb(25, 80), kRed);
    QCOMPARE(f.view->sample_argb(25, 50), kWhite);
}

void PathMirrorTest::mirrorOffLandsOneShape()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_mirror_shape_off"));
    QVERIFY2(f.ok(), "fixture");
    const MirrorState state(f.tools);
    atFullSize(f);
    window_->setActiveTool(ToolId::Rectangle);
    shapeMirror(f, 0);
    f.drag({QPointF(10, 10), QPointF(25, 25), QPointF(40, 40)});
    QCOMPARE(outlineAnchors(pictura::shape_active_outline(*f.view)).size(), 1);
    QVERIFY(pictura::path_target_is_live_shape(*f.view));
    QCOMPARE(f.view->sample_argb(175, 25), kWhite);
    QVERIFY(f.canvas->pathOverlayMirrorAxisForTest().isNull());
}

PICTURA_QT_TEST_MAIN(PathMirrorTest)
#include "tst_path_mirror.moc"
