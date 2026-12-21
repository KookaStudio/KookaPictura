// Move tool feedback: Show Transform Controls starts checked, a Move drag
// draws marching ants round the moving content with a ΔX / ΔY readout in the
// rulers' unit, switching to the tool builds no preview, and a layer too large
// to bake whole previews from the view (#1148).

#include <QtTest/QtTest>

#include "api/transform_api.h"
#include "api/type_api.h"
#include "api/selection_api.h"
#include "canvas_ruler.h"
#include "selftest_paint_fixture.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"

#include <memory>

#include "qt_test_support.h"

#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>

namespace {

using paint_fixture::Fixture;

// 200 × 160 white at 72 ppi (2835 dots per metre).
QImage seed()
{
    QImage image(200, 160, QImage::Format_RGB32);
    image.fill(Qt::white);
    image.setDotsPerMeterX(2835);
    image.setDotsPerMeterY(2835);
    return image;
}

QString typeLayer(const Fixture& f)
{
    for (int i = 0; i < f.view->layer_count(); ++i) {
        if (pictura::type_api::readLayer(*f.view, QString::number(i)).isType) {
            return QString::number(i);
        }
    }
    return QString();
}

} // namespace

class MoveFeedbackTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void transformControlsOnByDefault();
    void dragShowsAntsAndReadout();
    void typeLayerMovesWholeWithASelection();
    void pixelSelectionStillContentMoves();
    void featheredFillMovesWholeWithItsSelection();
    void ctrlDragOfAFeatheredFillMovesItWhole();
    void positionLockedTypeLayerRefusesCleanly();
    void largeTypeMoveKeepsLayerEdgesOnTheText();
    void readoutFollowsTheRulerUnit();
    void switchingToMoveBuildsNoPreview();
    void largeLayerPreviewsFromTheView();
    void largeShapePreviewsFromTheView();
    void largeLinkSetPreviewsFromTheView();
    void maskedLayerPreviewsMasked();
    void moveThenFillOutsideTheLayer();
    void movedLayerStaysUnderTheLayersAbove();
    void movedLayerKeepsItsBlendMode();
    void linkedSetStaysUnderTheLayersAbove();
    void antsRepaintClearsThePreviousFrame();
    void largeLayerUnderOthersLeavesNoResidue();
    void rasterizedShapeLayersLeaveNoResidue();
    void scrolledDocumentLeavesNoResidue();
    void secondDragAfterACommittedMoveLeavesNoResidue();
    void basePatchEdgeLeavesNoSeam();

private:
    void showFrame();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void MoveFeedbackTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void MoveFeedbackTest::showFrame()
{
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
}

void MoveFeedbackTest::transformControlsOnByDefault()
{
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    const pictura::MoveGroup* move = tools->optionsFor<pictura::MoveGroup>(pictura::ToolId::Move);
    QVERIFY(move);
    QVERIFY(move->get().showTransformControls);
}

void MoveFeedbackTest::dragShowsAntsAndReadout()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_feedback"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    QVERIFY2(qAbs(pictura::document_ppi(*f.view) - 72.0) < 0.1, "72 ppi");
    // This check is about the ants and readout, not snapping.
    f.canvas->setSmartGuidesEnabled(false);

    frame.setActiveTool(pictura::ToolId::HorizontalType);
    f.drag({QPointF(20, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("Move me"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    QVERIFY2(!typeLayer(f).isEmpty(), "a type layer");
    frame.setActiveTool(pictura::ToolId::Move);

    // Press off the transform box: an ordinary Move drag of the active layer.
    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    const QRectF start = f.canvas->moveOutlineForTest();
    QVERIFY2(!start.isEmpty() && start.left() >= 19.0 && start.top() < 60.0
                 && start.bottom() > 55.0,
             "the ants box the text");
    f.canvas->mouseMoved(QPointF(170, 150));
    f.canvas->mouseMoved(QPointF(186, 158));
    const QRectF moved = f.canvas->moveOutlineForTest();
    QCOMPARE(moved.topLeft() - start.topLeft(), QPointF(36, 18));
    QCOMPARE(moved.size(), start.size());
    QVERIFY(f.canvas->hasDragSizeHintForTest());
    QCOMPARE(f.canvas->dragSizeHintForTest(), QStringLiteral("ΔX: 0.500 in\nΔY: 0.250 in"));

    const pictura::transform_api::LayerRect before =
        pictura::transform_api::layerRect(*f.view, typeLayer(f));
    f.canvas->mouseReleased(QPointF(186, 158));
    QVERIFY(!f.canvas->hasDragSizeHintForTest());
    QVERIFY(f.canvas->moveOutlineForTest().isEmpty());
    const pictura::transform_api::LayerRect after =
        pictura::transform_api::layerRect(*f.view, typeLayer(f));
    QVERIFY(before.valid && after.valid);
    QCOMPARE(QPoint(after.left, after.top), QPoint(before.left + 36, before.top + 18));
}

// [lct_move_type_selection] A selection over a type layer moves the whole type
// layer, not a content move the type's pixel lock refuses.
void MoveFeedbackTest::typeLayerMovesWholeWithASelection()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_type_selection"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    frame.setActiveTool(pictura::ToolId::HorizontalType);
    f.drag({QPointF(20, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("Move me"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    frame.setActiveTool(pictura::ToolId::Move);
    const QString path = typeLayer(f);
    QVERIFY2(!path.isEmpty(), "a type layer");
    QVERIFY(f.view->select_rect(10, 10, 120, 100, QStringLiteral("new"), 0.0));
    const QString selection = pictura::selection_api::bounds(*f.view).toString();
    const pictura::transform_api::LayerRect before = pictura::transform_api::layerRect(*f.view, path);
    QVERIFY(before.valid);
    const int base = f.view->history_index();

    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY2(f.canvas->movePreviewActive(),
             "the whole type layer previews instead of a refused content move");
    f.canvas->mouseMoved(QPointF(186, 158));
    f.canvas->mouseReleased(QPointF(186, 158));

    const pictura::transform_api::LayerRect after = pictura::transform_api::layerRect(*f.view, path);
    QVERIFY(after.valid);
    QCOMPARE(QPoint(after.left, after.top), QPoint(before.left + 36, before.top + 18));
    QVERIFY2(f.committedOnce(base, "Move Layer"), "one whole-layer Move state");
    QCOMPARE(pictura::selection_api::bounds(*f.view).toString(), selection);
}

// A plain pixel layer keeps the selected-pixel content move under a selection.
void MoveFeedbackTest::pixelSelectionStillContentMoves()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_pixel_selection"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);
    QCOMPARE(f.view->duplicate_layer(0), 1);
    f.view->set_active_layer(QStringLiteral("1"));
    QVERIFY(f.view->select_rect(10, 10, 40, 40, QStringLiteral("new"), 0.0));
    const int base = f.view->history_index();
    frame.setActiveTool(pictura::ToolId::Move);

    f.canvas->mousePressed(QPointF(20, 20), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY2(!f.canvas->movePreviewActive(), "a content move, not a whole-layer preview");
    f.canvas->mouseMoved(QPointF(60, 50));
    f.canvas->mouseReleased(QPointF(60, 50));
    QVERIFY2(f.committedOnce(base, "Move Selection"), "one content-move state");
}

namespace {

// A new layer filled black through a 10 px feathered selection at
// (40, 30) 60 × 50; the selection stays active. Returns the layer's path.
QString featheredFill(Fixture& f)
{
    const int index = f.view->add_layer(0);
    if (index <= 0) {
        return QString();
    }
    const QString path = QString::number(index);
    f.view->set_active_layer(path);
    if (!f.view->select_rect(40, 30, 60, 50, QStringLiteral("new"), 10.0)
        || !pictura::edit_fill(*f.view, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false)) {
        return QString();
    }
    return path;
}

// Checks a (40, 20) move of featheredFill: the fringe went with the layer and
// left white behind, the selection moved too, and one undo restores both.
void verifyFeatheredFillMoved(Fixture& f, int base, const char* label, QRgb fringe)
{
    QVERIFY2(f.committedOnce(base, label), label);
    QCOMPARE(f.view->sample_argb(35, 55), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(75, 75), fringe);
    QCOMPARE(f.view->selection_coverage(50, 55), 0);
    QVERIFY(f.view->selection_coverage(110, 75) > 0);

    QVERIFY(f.view->undo());
    QCOMPARE(f.view->sample_argb(35, 55), fringe);
    QVERIFY(f.view->selection_coverage(50, 55) > 0);
}

} // namespace

// [scm_feather_fill_whole] A fill made through a feathered selection moves
// whole with the Move tool: the fringe outside the selection goes with it.
void MoveFeedbackTest::featheredFillMovesWholeWithItsSelection()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_feather_fill"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);
    QVERIFY(!featheredFill(f).isEmpty());
    const QRgb fringe = f.view->sample_argb(35, 55);
    QVERIFY2(fringe != QColor(Qt::white).rgba(), "the feather paints outside the rect");
    frame.setActiveTool(pictura::ToolId::Move);
    const int base = f.view->history_index();

    f.canvas->mousePressed(QPointF(70, 55), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY2(f.canvas->movePreviewActive(), "the whole layer previews");
    f.canvas->mouseMoved(QPointF(110, 75));
    f.canvas->mouseReleased(QPointF(110, 75));
    verifyFeatheredFillMoved(f, base, "Move Layer", fringe);
}

// [scm_feather_fill_ctrl] Ctrl-dragging the same fill with a selection tool
// moves it whole too.
void MoveFeedbackTest::ctrlDragOfAFeatheredFillMovesItWhole()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_feather_ctrl"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);
    QVERIFY(!featheredFill(f).isEmpty());
    const QRgb fringe = f.view->sample_argb(35, 55);
    frame.setActiveTool(pictura::ToolId::Marquee);
    const int base = f.view->history_index();

    f.drag({QPointF(70, 55), QPointF(90, 65), QPointF(110, 75)}, Qt::ControlModifier);
    verifyFeatheredFillMoved(f, base, "Move Selection", fringe);
}

// [llk_position_drag] A position-locked type layer refuses the Move drag
// cleanly: no preview, no history, and no half-applied selection outline.
void MoveFeedbackTest::positionLockedTypeLayerRefusesCleanly()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_type_locked"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    frame.setActiveTool(pictura::ToolId::HorizontalType);
    f.drag({QPointF(20, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("Move me"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    frame.setActiveTool(pictura::ToolId::Move);
    const QString path = typeLayer(f);
    QVERIFY2(!path.isEmpty(), "a type layer");
    QVERIFY(f.view->set_layers_lock({path}, QStringLiteral("position"), true));
    const pictura::transform_api::LayerRect before = pictura::transform_api::layerRect(*f.view, path);
    QVERIFY(before.valid);
    const int base = f.view->history_index();

    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY2(!f.canvas->movePreviewActive(), "a locked layer starts no preview");
    f.canvas->mouseMoved(QPointF(186, 158));
    f.canvas->mouseReleased(QPointF(186, 158));
    QCOMPARE(f.view->history_index(), base);
    const pictura::transform_api::LayerRect after = pictura::transform_api::layerRect(*f.view, path);
    QVERIFY(after.valid);
    QCOMPARE(QPoint(after.left, after.top), QPoint(before.left, before.top));

    // With a selection the same press must not preview a content move either.
    QVERIFY(f.view->select_rect(10, 10, 120, 100, QStringLiteral("new"), 0.0));
    const int withSelection = f.view->history_index();
    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY2(!f.canvas->movePreviewActive(), "no selection-content preview either");
    f.canvas->mouseMoved(QPointF(186, 158));
    f.canvas->mouseReleased(QPointF(186, 158));
    QCOMPARE(f.view->history_index(), withSelection);
}

// On a large document the deferred/lazy Move path must still leave the Layer
// Edges outline on the moved type text, not at an older place.
void MoveFeedbackTest::largeTypeMoveKeepsLayerEdgesOnTheText()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage big(4000, 4000, QImage::Format_RGB32);
    big.fill(Qt::white);
    Fixture f(frame, big, QStringLiteral("pictura_move_type_edges"));
    QVERIFY2(f.ok(), "large move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    frame.setActiveTool(pictura::ToolId::HorizontalType);
    f.drag({QPointF(200, 200), QPointF(1200, 900)});
    QTest::keyClicks(f.canvas, QStringLiteral("Hello"));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    frame.setActiveTool(pictura::ToolId::Move);
    window_->refresh();
    const QRectF before = f.canvas->layerEdgesForTest();
    QVERIFY2(!before.isEmpty(), "the type layer edges box the text");

    f.canvas->mousePressed(QPointF(700, 550), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(740, 570));
    QCOMPARE(f.canvas->layerEdgesForTest().topLeft(), before.topLeft() + QPointF(40, 20));
    f.canvas->mouseReleased(QPointF(740, 570));
    // A deferred/lazy commit keeps the preview until its tiles land; the
    // outline is already at the committed text and must not add the drag delta
    // a second time.
    QCOMPARE(f.canvas->layerEdgesForTest().topLeft(), before.topLeft() + QPointF(40, 20));
    QCoreApplication::processEvents();
    window_->refresh();
    QCOMPARE(f.canvas->layerEdgesForTest().topLeft(), before.topLeft() + QPointF(40, 20));
}

void MoveFeedbackTest::readoutFollowsTheRulerUnit()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_units"));
    QVERIFY2(f.ok(), "move fixture");
    const QPointF offset(36, 72);
    f.canvas->setMeasureUnit(pictura::RulerUnit::Pixels, false);
    QCOMPARE(f.canvas->offsetReadout(offset), QStringLiteral("ΔX: 36 px\nΔY: 72 px"));
    f.canvas->setMeasureUnit(pictura::RulerUnit::Centimeters, false);
    QCOMPARE(f.canvas->offsetReadout(offset), QStringLiteral("ΔX: 1.27 cm\nΔY: 2.54 cm"));
    f.canvas->setMeasureUnit(pictura::RulerUnit::Percent, false);
    QCOMPARE(f.canvas->offsetReadout(offset), QStringLiteral("ΔX: 18.0%\nΔY: 45.0%"));
    f.canvas->setMeasureUnit(pictura::RulerUnit::Inches, false);
}

// [mvp_no_activation_bake]
void MoveFeedbackTest::switchingToMoveBuildsNoPreview()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_activate"));
    QVERIFY2(f.ok(), "move fixture");
    QCOMPARE(f.view->duplicate_layer(0), 1);
    frame.setActiveTool(pictura::ToolId::HorizontalType);
    frame.setActiveTool(pictura::ToolId::Move);
    QVERIFY2(f.view->move_preview_base().isNull(), "switching to the tool builds nothing");

    // An undo re-applies the tool policy; it builds nothing either.
    QVERIFY(f.view->add_layer(1) >= 0);
    QVERIFY(f.view->undo());
    QCoreApplication::processEvents();
    QVERIFY2(f.view->move_preview_base().isNull(), "an undo builds nothing");

    QVERIFY(f.view->begin_move_preview());
    QVERIFY2(!f.view->move_preview_cache_hit(), "the press builds the preview");
    QVERIFY(!f.view->move_preview_base().isNull());
    f.view->end_move_preview();
}

// [mvp_view_preview]
void MoveFeedbackTest::largeLayerPreviewsFromTheView()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage big(2400, 2000, QImage::Format_RGB32);
    big.fill(Qt::white);
    Fixture f(frame, big, QStringLiteral("pictura_move_view"));
    QVERIFY2(f.ok(), "large move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);
    QCOMPARE(f.view->duplicate_layer(0), 1);
    f.view->set_active_layer(QStringLiteral("1"));
    frame.setActiveTool(pictura::ToolId::Move);
    QVERIFY2(f.view->move_preview_base().isNull(), "switching to the tool builds nothing");

    // At 1/8 zoom the canvas presents level 3; a paint reports it.
    f.canvas->setZoom(0.125, QPointF(f.canvas->width() / 2.0, f.canvas->height() / 2.0));
    f.canvas->repaint();
    f.canvas->mousePressed(QPointF(1200, 1000), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    QCOMPARE(pictura::move_preview_scale(*f.view), 8);
    const QImage layer = f.view->move_preview_layer();
    QVERIFY2(!layer.isNull() && layer.width() <= 2400 / 8 && layer.height() <= 2000 / 8,
             "the moving image is at the presented level");
    QCOMPARE(f.canvas->moveOutlineForTest(), QRectF(0, 0, 2400, 2000));

    f.canvas->mouseMoved(QPointF(1240, 1016));
    QCOMPARE(f.canvas->moveOutlineForTest().topLeft(), QPointF(40, 16));
    f.canvas->mouseReleased(QPointF(1240, 1016));
    QVERIFY(!f.canvas->movePreviewActive());
    const pictura::transform_api::LayerRect moved =
        pictura::transform_api::layerRect(*f.view, QStringLiteral("1"));
    QVERIFY(moved.valid);
    QCOMPARE(QPoint(moved.left, moved.top), QPoint(40, 16));
}

// [mvp_group_view] a link set too large to bake whole previews from the view
void MoveFeedbackTest::largeLinkSetPreviewsFromTheView()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage big(2400, 2000, QImage::Format_RGB32);
    big.fill(Qt::white);
    Fixture f(frame, big, QStringLiteral("pictura_move_view_link"));
    QVERIFY2(f.ok(), "large move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);
    QCOMPARE(f.view->duplicate_layer(0), 1);
    QCOMPARE(f.view->duplicate_layer(1), 2);
    QCOMPARE(f.view->link_layers({QStringLiteral("1"), QStringLiteral("2")}, true), 2);
    f.view->set_active_layer(QStringLiteral("1"));
    frame.setActiveTool(pictura::ToolId::Move);

    f.canvas->setZoom(0.125, QPointF(f.canvas->width() / 2.0, f.canvas->height() / 2.0));
    f.canvas->repaint();
    f.canvas->mousePressed(QPointF(1200, 1000), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    QCOMPARE(pictura::move_preview_scale(*f.view), 8);
    const QImage layer = f.view->move_preview_layer();
    QVERIFY2(!layer.isNull() && layer.width() <= 2400 / 8 && layer.height() <= 2000 / 8,
             "the set's moving image is at the presented level");
    QCOMPARE(f.view->move_preview_opacity(), 255);
    QCOMPARE(f.canvas->moveOutlineForTest(), QRectF(0, 0, 2400, 2000));

    f.canvas->mouseMoved(QPointF(1240, 1016));
    f.canvas->mouseReleased(QPointF(1240, 1016));
    QVERIFY(!f.canvas->movePreviewActive());
    for (const QString& path : {QStringLiteral("1"), QStringLiteral("2")}) {
        const pictura::transform_api::LayerRect moved =
            pictura::transform_api::layerRect(*f.view, path);
        QVERIFY(moved.valid);
        QCOMPARE(QPoint(moved.left, moved.top), QPoint(40, 16));
    }
}

// [mvp_shape_view] a shape too large to bake whole previews from the view
void MoveFeedbackTest::largeShapePreviewsFromTheView()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage big(2400, 2000, QImage::Format_RGB32);
    big.fill(Qt::white);
    Fixture f(frame, big, QStringLiteral("pictura_move_shape_view"));
    QVERIFY2(f.ok(), "large shape move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    pictura::ShapeSpec spec{};
    spec.kind = 0;
    spec.boxed = true;
    spec.x0 = 50;
    spec.y0 = 50;
    spec.x1 = 2350;
    spec.y1 = 1950;
    const QString shape = pictura::shape_add_layer(*f.view, spec, 0xffff0000u);
    QVERIFY2(!shape.isEmpty(), "shape layer");
    f.view->set_active_layer(shape);
    frame.setActiveTool(pictura::ToolId::Move);
    QVERIFY2(f.view->move_preview_base().isNull(), "switching to the tool builds nothing");

    // At 1/8 zoom the canvas presents level 3; a paint reports it.
    f.canvas->setZoom(0.125, QPointF(f.canvas->width() / 2.0, f.canvas->height() / 2.0));
    f.canvas->repaint();
    f.canvas->mousePressed(QPointF(1200, 1000), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    QCOMPARE(pictura::move_preview_scale(*f.view), 8);
    const QImage layer = f.view->move_preview_layer();
    QVERIFY2(!layer.isNull() && layer.width() <= 2400 / 8 && layer.height() <= 2000 / 8,
             "the shape's moving image is at the presented level");

    // The ants box the shape's reach, not its canvas-sized layer rect.
    const ::rust::Vec<int32_t> content = pictura::move_preview_content_extents(*f.view);
    QCOMPARE(int(content.size()), 4);
    QCOMPARE(content[0], 50);
    QCOMPARE(content[1], 50);
    QVERIFY2(content[2] >= 2350 && content[2] <= 2351, "the reach's right edge");
    QVERIFY2(content[3] >= 1950 && content[3] <= 1951, "the reach's bottom edge");

    f.canvas->mouseMoved(QPointF(1240, 1016));
    QCOMPARE(f.canvas->moveOutlineForTest().topLeft(), QPointF(90, 66));
    f.canvas->mouseReleased(QPointF(1240, 1016));
    QVERIFY(!f.canvas->movePreviewActive());
    const ::rust::Vec<int32_t> moved = pictura::controls_box_extents(*f.view, shape);
    QCOMPARE(int(moved.size()), 4);
    QCOMPARE(QPoint(moved[0], moved[1]), QPoint(90, 66));
}

// [lct_move_preview_mask] a dragged layer keeps its layer mask
void MoveFeedbackTest::maskedLayerPreviewsMasked()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_mask"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const int index = f.view->add_layer(0);
    QVERIFY(index > 0);
    const QString path = QString::number(index);
    f.view->set_active_layer(path);
    QVERIFY(f.view->select_rect(20, 20, 40, 40, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(0, 0, 255, 255), -1, QStringLiteral("normal"),
                               100, false));
    f.view->deselect();

    // Hide the square's left half in its layer mask.
    QVERIFY(pictura::layer_mask_add(*f.view, QStringLiteral("reveal-all")));
    QVERIFY(pictura::mask_edit_target_set(*f.view, path));
    QVERIFY(f.view->select_rect(20, 20, 20, 40, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false));
    f.view->deselect();
    QVERIFY(pictura::mask_edit_target_set(*f.view, QString()));

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(path);
    QCoreApplication::processEvents();

    // Press the revealed half and drag by (40, 0). The square lands at
    // (60, 20) - (100, 60); its left half is still masked.
    f.canvas->mousePressed(QPointF(50.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(90.0, 30.0));
    const QImage shot = f.canvas->grab().toImage();
    const auto at = [&](double x, double y) {
        return shot.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(70.0, 40.0), QColor(Qt::white));  // masked-out half
    QCOMPARE(at(90.0, 40.0), QColor(Qt::blue));   // revealed half
    QCOMPARE(at(30.0, 40.0), QColor(Qt::white));  // the old place is the backdrop
    f.canvas->mouseReleased(QPointF(90.0, 30.0));

    // The committed move agrees with the preview.
    QCOMPARE(f.view->sample_argb(70, 40), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(90, 40), qRgba(0, 0, 255, 255));
}

void MoveFeedbackTest::moveThenFillOutsideTheLayer()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_grow"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    // A small mark on a new layer, then the Move tool drags it.
    const int layer = f.view->add_layer(0);
    QVERIFY(layer >= 0);
    f.view->set_active_layer(QString::number(layer));
    QVERIFY(f.view->select_rect(40, 40, 20, 20, QStringLiteral("new"), 0.0));
    const QColor foreground(10, 20, 30);
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100,
                               false));
    f.view->deselect();
    frame.setActiveTool(pictura::ToolId::Move);

    f.canvas->mousePressed(QPointF(50, 50), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(80, 50));
    f.canvas->mouseReleased(QPointF(80, 50));
    QCOMPARE(f.view->sample_argb(85, 50), foreground.rgba());
    QCOMPARE(f.view->sample_argb(45, 50), QColor(Qt::white).rgba());

    // The moved layer is content-sized; a fill outside it grows it (#1208).
    QVERIFY(f.view->select_rect(5, 5, 10, 10, QStringLiteral("new"), 0.0));
    const int base = f.view->history_index();
    QVERIFY(pictura::edit_fill(*f.view, foreground.rgba(), -1, QStringLiteral("normal"), 100,
                               false));
    QVERIFY2(f.committedOnce(base, "Fill"), "the moved layer grows for a fill");
    QCOMPARE(f.view->sample_argb(10, 10), foreground.rgba());
}

// [lct_move_preview_stack] a moved layer keeps the layers above it on top
void MoveFeedbackTest::movedLayerStaysUnderTheLayersAbove()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_stack"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    // A blue square below a red square; the two overlap once the blue moves.
    const int blueIndex = f.view->add_layer(0);
    QVERIFY(blueIndex > 0);
    const QString blue = QString::number(blueIndex);
    f.view->set_active_layer(blue);
    QVERIFY(f.view->select_rect(20, 20, 40, 40, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(0, 0, 255, 255), -1, QStringLiteral("normal"), 100,
                               false));
    f.view->deselect();
    const int redIndex = f.view->add_layer(blueIndex);
    QVERIFY(redIndex > blueIndex);
    f.view->set_active_layer(QString::number(redIndex));
    QVERIFY(f.view->select_rect(40, 40, 40, 40, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(255, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false));
    f.view->deselect();

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(blue);
    QCoreApplication::processEvents();

    // Press the blue (the red does not reach its top-left), drag it under the
    // red. The blue lands at (60, 40) - (100, 80); the red stays at (40, 40).
    f.canvas->mousePressed(QPointF(30.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(70.0, 50.0));
    const QImage shot = f.canvas->grab().toImage();
    const auto at = [&](double x, double y) {
        return shot.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(70.0, 50.0), QColor(Qt::red));    // the layer above stays on top
    QCOMPARE(at(90.0, 45.0), QColor(Qt::blue));   // the moving content shows
    QCOMPARE(at(25.0, 25.0), QColor(Qt::white));  // the old place is the backdrop
    f.canvas->mouseReleased(QPointF(70.0, 50.0));
}

// [mvp_blend] a moved layer keeps its blend mode for the whole drag (#832)
void MoveFeedbackTest::movedLayerKeepsItsBlendMode()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage grey(200, 160, QImage::Format_RGB32);
    grey.fill(QColor(128, 128, 128));
    Fixture f(frame, grey, QStringLiteral("pictura_move_blend"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const int index = f.view->add_layer(0);
    QVERIFY(index > 0);
    const QString path = QString::number(index);
    f.view->set_active_layer(path);
    QVERIFY(f.view->select_rect(20, 20, 40, 40, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(200, 100, 50, 255), -1,
                               QStringLiteral("normal"), 100, false));
    f.view->deselect();
    QVERIFY(f.view->set_layer_blend(index, QStringLiteral("mul ")));

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(path);
    QCoreApplication::processEvents();

    // The square at (20, 20)-(60, 60) lands at (60, 20)-(100, 60). Multiply of
    // (200, 100, 50) over the grey backdrop is (100, 50, 25), not the source.
    f.canvas->mousePressed(QPointF(30.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(70.0, 30.0));
    const QImage shot = f.canvas->grab().toImage();
    const auto at = [&](double x, double y) {
        return shot.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(90.0, 40.0), QColor(100, 50, 25));     // the blend applies mid-drag
    QCOMPARE(at(30.0, 40.0), QColor(128, 128, 128));   // the old place is the backdrop
    f.canvas->mouseReleased(QPointF(70.0, 30.0));

    // The committed result agrees with the preview.
    QCOMPARE(f.view->sample_argb(90, 40), qRgba(100, 50, 25, 255));
}

// [lct_move_preview_link_stack] a moved linked set keeps the layers above it on top
void MoveFeedbackTest::linkedSetStaysUnderTheLayersAbove()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_link_stack"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const auto square = [&](int above, const QRect& box, QRgb colour) {
        const int index = f.view->add_layer(above);
        if (index < 0) {
            return QString();
        }
        const QString path = QString::number(index);
        f.view->set_active_layer(path);
        if (!f.view->select_rect(box.x(), box.y(), box.width(), box.height(),
                                 QStringLiteral("new"), 0.0)
            || !pictura::edit_fill(*f.view, colour, -1, QStringLiteral("normal"), 100, false)) {
            return QString();
        }
        f.view->deselect();
        return path;
    };
    const QString a = square(0, QRect(10, 10, 30, 30), qRgba(0, 0, 255, 255));
    QVERIFY2(!a.isEmpty(), "first linked square");
    const QString b = square(a.toInt(), QRect(90, 10, 30, 30), qRgba(0, 0, 255, 255));
    QVERIFY2(!b.isEmpty(), "second linked square");
    const QString red = square(b.toInt(), QRect(50, 40, 40, 40), qRgba(255, 0, 0, 255));
    QVERIFY2(!red.isEmpty(), "layer above the set");
    QCOMPARE(f.view->link_layers({a, b}, true), 2);

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(a);
    QCoreApplication::processEvents();

    // Drag the set by (40, 30): the first square lands under the red layer.
    f.canvas->mousePressed(QPointF(20.0, 20.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(60.0, 50.0));
    const QImage shot = f.canvas->grab().toImage();
    const auto at = [&](double x, double y) {
        return shot.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(60.0, 50.0), QColor(Qt::red));    // the layer above stays on top
    QCOMPARE(at(135.0, 50.0), QColor(Qt::blue));  // the second member shows
    f.canvas->mouseReleased(QPointF(60.0, 50.0));
}

// [cvda_move_previous_frame] a repaint limited to the ants clears the last frame
void MoveFeedbackTest::antsRepaintClearsThePreviousFrame()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_repaint"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const int index = f.view->add_layer(0);
    QVERIFY(index > 0);
    f.view->set_active_layer(QString::number(index));
    QVERIFY(f.view->select_rect(20, 20, 40, 40, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(0, 0, 255, 255), -1, QStringLiteral("normal"), 100,
                               false));
    f.view->deselect();
    frame.setActiveTool(pictura::ToolId::Move);

    f.canvas->mousePressed(QPointF(30.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(40.0, 30.0));
    QImage shot = f.canvas->grab().toImage();
    const QPoint previous = f.canvas->imageToWidget(QPointF(45.0, 30.0)).toPoint();
    QCOMPARE(shot.pixelColor(previous), QColor(Qt::blue));

    // Move again, then keep only what a repaint limited to the marching ants
    // would repaint: the previous frame's pixels must not survive it.
    f.canvas->mouseMoved(QPointF(60.0, 30.0));
    const QRect ants = f.canvas->antsUpdateRectForTest();
    const QImage current = f.canvas->grab().toImage();
    QPainter painter(&shot);
    painter.setClipRect(ants);
    painter.drawImage(QPoint(), current);
    painter.end();
    QCOMPARE(shot.pixelColor(previous), QColor(Qt::white));
    QCOMPARE(shot.pixelColor(f.canvas->imageToWidget(QPointF(75.0, 30.0)).toPoint()),
             QColor(Qt::blue));
    f.canvas->mouseReleased(QPointF(60.0, 30.0));
}

// A large layer below smaller layers: a two-step drag leaves no strip behind.
void MoveFeedbackTest::largeLayerUnderOthersLeavesNoResidue()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_residue"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const auto square = [&](int above, const QRect& box, QRgb colour) {
        const int index = f.view->add_layer(above);
        if (index < 0) {
            return QString();
        }
        const QString path = QString::number(index);
        f.view->set_active_layer(path);
        if (!f.view->select_rect(box.x(), box.y(), box.width(), box.height(),
                                 QStringLiteral("new"), 0.0)
            || !pictura::edit_fill(*f.view, colour, -1, QStringLiteral("normal"), 100, false)) {
            return QString();
        }
        f.view->deselect();
        return path;
    };
    const QString black = square(0, QRect(20, 20, 80, 80), qRgba(0, 0, 0, 255));
    QVERIFY2(!black.isEmpty(), "black layer");
    const QString red = square(black.toInt(), QRect(40, 40, 20, 20), qRgba(255, 0, 0, 255));
    QVERIFY2(!red.isEmpty(), "red layer");
    QVERIFY(!square(red.toInt(), QRect(40, 70, 20, 20), qRgba(0, 128, 0, 255)).isEmpty());

    frame.setActiveTool(pictura::ToolId::Move);
    auto* box = frame.findChild<QCheckBox*>(QStringLiteral("optionsMoveTransform"));
    QVERIFY(box);
    box->setChecked(true);
    f.view->set_active_layer(black);
    QCoreApplication::processEvents();

    // Right, then up: the previous frame's bottom strip is the residue the
    // report shows.
    f.canvas->mousePressed(QPointF(30.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(70.0, 30.0));
    QImage shot = f.canvas->grab().toImage();
    f.canvas->mouseMoved(QPointF(70.0, 10.0));
    const QRect ants = f.canvas->antsUpdateRectForTest();
    const QImage current = f.canvas->grab().toImage();
    const auto at = [&](const QImage& image, double x, double y) {
        return image.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(current, 80.0, 90.0), QColor(Qt::white));  // full paint clears it
    QCOMPARE(at(current, 25.0, 50.0), QColor(Qt::white));
    QPainter painter(&shot);
    painter.setClipRect(ants);
    painter.drawImage(QPoint(), current);
    painter.end();
    QCOMPARE(at(shot, 80.0, 90.0), QColor(Qt::white));     // partial repaint too
    QCOMPARE(at(shot, 25.0, 50.0), QColor(Qt::white));
    f.canvas->mouseReleased(QPointF(70.0, 10.0));
}

// A pixel layer under canvas-sized shape layers: the residue the report shows.
void MoveFeedbackTest::rasterizedShapeLayersLeaveNoResidue()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_shape_above"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    // The report's layers: rectangle shapes, each a canvas-sized fill cut to a
    // small square, so their panel thumbnails are mostly checkerboard.
    const auto shape = [&](const QRect& box, uint32_t colour) {
        pictura::ShapeSpec spec{};
        spec.kind = 0;
        spec.boxed = true;
        spec.x0 = box.x();
        spec.y0 = box.y();
        spec.x1 = box.x() + box.width();
        spec.y1 = box.y() + box.height();
        const QString path = pictura::shape_add_layer(*f.view, spec, colour);
        if (!path.isEmpty()) {
            pictura::shape_rasterize(*f.view, path);
        }
        return path;
    };
    const QString black = shape(QRect(20, 20, 80, 80), 0xff000000u);
    QVERIFY2(!black.isEmpty(), "black layer");
    QVERIFY2(!shape(QRect(40, 40, 20, 20), 0xffff0000u).isEmpty(), "red shape");
    QVERIFY2(!shape(QRect(40, 70, 20, 20), 0xff008000u).isEmpty(), "green shape");

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(black);
    QCoreApplication::processEvents();

    f.canvas->mousePressed(QPointF(30.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    // A fast drag right and down, as the report's pointer moves.
    for (int i = 1; i <= 12; ++i) {
        f.canvas->mouseMoved(
            QPointF(30.0 + i * (40.0 / 12.0), 30.0 + i * (20.0 / 12.0)));
    }
    QTest::qWait(150);  // let the marching-ants tick clear the last frame
    const QImage current = f.canvas->grab().toImage();
    const auto at = [&](const QImage& image, double x, double y) {
        return image.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(current, 95.0, 25.0), QColor(Qt::white));  // old top-right corner
    QCOMPARE(at(current, 25.0, 95.0), QColor(Qt::white));  // old bottom-left corner
    QCOMPARE(at(current, 80.0, 50.0), QColor(Qt::black));  // the moved square
    f.canvas->mouseReleased(QPointF(70.0, 50.0));
}

// The report's document: 1280x800 at 126%, larger than the canvas.
void MoveFeedbackTest::scrolledDocumentLeavesNoResidue()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(1280, 800, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_move_scrolled"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();

    const auto shape = [&](const QRect& box, uint32_t colour) {
        pictura::ShapeSpec spec{};
        spec.kind = 0;
        spec.boxed = true;
        spec.x0 = box.x();
        spec.y0 = box.y();
        spec.x1 = box.x() + box.width();
        spec.y1 = box.y() + box.height();
        const QString path = pictura::shape_add_layer(*f.view, spec, colour);
        if (!path.isEmpty()) {
            pictura::shape_rasterize(*f.view, path);
        }
        return path;
    };
    const QString black = shape(QRect(250, 150, 250, 266), 0xff000000u);
    QVERIFY2(!black.isEmpty(), "black layer");
    QVERIFY(!shape(QRect(300, 250, 150, 100), 0xffff0000u).isEmpty());
    QVERIFY(!shape(QRect(300, 400, 100, 80), 0xff008000u).isEmpty());

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(black);
    f.canvas->setZoom(1.26, QPointF(f.canvas->width() / 2.0, f.canvas->height() / 2.0));
    f.canvas->repaint();
    QCoreApplication::processEvents();

    f.canvas->mousePressed(QPointF(300.0, 200.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    QTest::qWait(60);  // let the press frame paint
    f.canvas->mouseMoved(QPointF(412.0, 200.0));
    QTest::qWait(200);  // let the ants tick clear the previous frame
    f.canvas->mouseMoved(QPointF(412.0, 129.0));
    QTest::qWait(200);  // let the ants tick clear the previous frame

    const QImage current = f.canvas->grab().toImage();
    const auto at = [&](const QImage& image, double x, double y) {
        return image.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(current, 400.0, 390.0), QColor(Qt::white));  // the old bottom strip
    f.canvas->mouseReleased(QPointF(412.0, 129.0));
}

// A second drag after a committed move: the cached preview is placed from the
// layer's new rect, so its old patch origin must not survive the move.
void MoveFeedbackTest::secondDragAfterACommittedMoveLeavesNoResidue()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_move_second_drag"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const auto square = [&](int above, const QRect& box, QRgb colour) {
        const int index = f.view->add_layer(above);
        if (index < 0) {
            return QString();
        }
        const QString path = QString::number(index);
        f.view->set_active_layer(path);
        if (!f.view->select_rect(box.x(), box.y(), box.width(), box.height(),
                                 QStringLiteral("new"), 0.0)
            || !pictura::edit_fill(*f.view, colour, -1, QStringLiteral("normal"), 100, false)) {
            return QString();
        }
        f.view->deselect();
        return path;
    };
    const QString black = square(0, QRect(20, 20, 80, 80), qRgba(0, 0, 0, 255));
    QVERIFY2(!black.isEmpty(), "black layer");
    QVERIFY(!square(black.toInt(), QRect(40, 40, 20, 20), qRgba(255, 0, 0, 255)).isEmpty());
    QVERIFY(!square(black.toInt(), QRect(40, 70, 20, 20), qRgba(0, 128, 0, 255)).isEmpty());

    frame.setActiveTool(pictura::ToolId::Move);
    f.view->set_active_layer(black);
    QCoreApplication::processEvents();

    // First drag commits: the black layer lands at (60, 20).
    f.canvas->mousePressed(QPointF(30.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(70.0, 30.0));
    f.canvas->mouseReleased(QPointF(70.0, 30.0));

    // A second drag from the committed position. The press rect (60, 20) is
    // hidden by the backdrop; the moving image leaves it for (60, 60), so the
    // strip beyond the old patch's right edge must not still show the layer.
    f.canvas->mousePressed(QPointF(70.0, 30.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(70.0, 70.0));
    const QImage current = f.canvas->grab().toImage();
    const auto at = [&](const QImage& image, double x, double y) {
        return image.pixelColor(f.canvas->imageToWidget(QPointF(x, y)).toPoint());
    };
    QCOMPARE(at(current, 120.0, 40.0), QColor(Qt::white));
    QCOMPARE(at(current, 80.0, 40.0), QColor(Qt::white));  // no shifted above-layer ghost
    QCOMPARE(at(current, 80.0, 80.0), QColor(Qt::black));
    f.canvas->mouseReleased(QPointF(70.0, 70.0));
}

// The backdrop patch is scaled at a fractional zoom; its edge must not blend
// with the live canvas's old layer pixels and leave a seam (#1250).
void MoveFeedbackTest::basePatchEdgeLeavesNoSeam()
{
    pictura::PicturaMainWindow& frame = *window_;
    QImage seed(1280, 800, QImage::Format_RGB32);
    seed.fill(Qt::white);
    Fixture f(frame, seed, QStringLiteral("pictura_move_seam"));
    QVERIFY2(f.ok(), "move fixture");
    showFrame();
    f.canvas->setSmartGuidesEnabled(false);

    const int index = f.view->add_layer(0);
    QVERIFY(index > 0);
    f.view->set_active_layer(QString::number(index));
    QVERIFY(f.view->select_rect(300, 150, 200, 200, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*f.view, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false));
    f.view->deselect();
    frame.setActiveTool(pictura::ToolId::Move);
    // A fractional zoom makes the backdrop patch land between device pixels.
    f.canvas->setZoom(0.51, QPointF(f.canvas->width() / 2.0, f.canvas->height() / 2.0));
    f.canvas->repaint();
    QCoreApplication::processEvents();

    f.canvas->mousePressed(QPointF(350.0, 200.0), Qt::LeftButton, int(Qt::NoModifier));
    QVERIFY(f.canvas->movePreviewActive());
    f.canvas->mouseMoved(QPointF(400.0, 200.0));
    const QImage current = f.canvas->grab().toImage();
    // The layer's old left edge (x = 300) is backdrop now; the moving image
    // starts at x = 350. Scan every widget pixel of the strip between them: a
    // seam is a partially blended pixel along the patch's edge.
    const int first = f.canvas->imageToWidget(QPointF(280.0, 200.0)).x();
    const int last = f.canvas->imageToWidget(QPointF(345.0, 200.0)).x();
    const int row = f.canvas->imageToWidget(QPointF(320.0, 200.0)).y();
    for (int x = first; x <= last; ++x) {
        const QColor pixel = current.pixelColor(x, row);
        QVERIFY2(pixel == QColor(Qt::white),
                 qPrintable(QStringLiteral("seam at widget x=%1: %2").arg(x).arg(pixel.name())));
    }
    f.canvas->mouseReleased(QPointF(400.0, 200.0));
}

PICTURA_QT_TEST_MAIN(MoveFeedbackTest)
#include "tst_move_feedback.moc"
