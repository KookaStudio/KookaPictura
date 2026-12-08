// Alt-drag of a transform scale handle scales about the reference point (#1723):
// a corner on both axes, a side handle on its own axis, and a modifier change
// mid-drag switches the anchor at once without committing.

#include <QtTest/QtTest>

#include "api/transform_api.h"
#include "frame.h"
#include "image_view.h"
#include "tools.h"

#include "api/paint_bridge.h"
#include "api/transform_bridge.h"

#include "qt_test_support.h"

namespace {

constexpr double kTolerance = 1e-6;

QPolygonF quadOf(pictura::PictureView* view)
{
    return pictura::transform_api::quad(*view).corners;
}

QPointF pivotOf(pictura::PictureView* view)
{
    return QPointF(pictura::transform_pivot_x(*view), pictura::transform_pivot_y(*view));
}

bool samePoint(const QPointF& a, const QPointF& b)
{
    return std::abs(a.x() - b.x()) < kTolerance && std::abs(a.y() - b.y()) < kTolerance;
}

bool sameQuad(const QPolygonF& a, const QPolygonF& b)
{
    if (a.size() != 4 || b.size() != 4) {
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (!samePoint(a.at(i), b.at(i))) {
            return false;
        }
    }
    return true;
}

// Every corner of `after` is `pivot + f·(before − pivot)` with the per-axis
// factor `f` the dragged corner `dragged` took.
bool scaledAbout(const QPolygonF& before, const QPolygonF& after, const QPointF& pivot,
                 int dragged)
{
    const QPointF from = before.at(dragged) - pivot;
    const QPointF to = after.at(dragged) - pivot;
    const double fx = to.x() / from.x();
    const double fy = to.y() / from.y();
    for (int i = 0; i < 4; ++i) {
        const QPointF d = before.at(i) - pivot;
        if (!samePoint(after.at(i), pivot + QPointF(fx * d.x(), fy * d.y()))) {
            return false;
        }
    }
    return true;
}

} // namespace

class TransformAltScaleTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();

    void altCornerScalesAboutThePivot();
    void altEdgeScalesOneAxis();
    void altToggleSwitchesWithoutCommitting();
    void scaleModeAltScalesAboutThePivot();
    void ctrlAltCornerStillDistorts();

private:
    // A new document with one filled raster layer selected; returns its path.
    QString beginLayer();
    // Move the session's reference point off-centre, a quarter into the box.
    QPointF movePivot(pictura::ToolController& tools, pictura::PictureView* view);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void TransformAltScaleTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void TransformAltScaleTest::cleanup()
{
    if (window_) {
        if (pictura::PictureView* view = window_->activeView();
            view && view->transform_session_active()) {
            view->cancel_transform();
        }
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

QString TransformAltScaleTest::beginLayer()
{
    pictura::PicturaMainWindow& frame = *window_;
    if (!frame.newDocument(QStringLiteral("Alt scale"), 100, 80, QStringLiteral("rgb"), 8,
                           QStringLiteral("white"))) {
        return QString();
    }
    pictura::PictureView* view = frame.activeView();
    if (!view) {
        return QString();
    }
    const int added = view->add_layer(0);
    if (added <= 0) {
        return QString();
    }
    const QString layer = QString::number(added);
    frame.selectLayerPath(layer);
    if (!view->select_rect(10, 8, 40, 30, QStringLiteral("new"), 0.0)
        || !pictura::edit_fill(*view, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 100,
                               false)) {
        return QString();
    }
    view->deselect();
    return layer;
}

QPointF TransformAltScaleTest::movePivot(pictura::ToolController& tools,
                                         pictura::PictureView* view)
{
    const QPolygonF box = quadOf(view);
    const QPointF target = box.at(0) + (box.at(2) - box.at(0)) / 4.0;
    if (!tools.setTransformPivot(target.x(), target.y())) {
        return QPointF(-1.0, -1.0);
    }
    return pivotOf(view);
}

void TransformAltScaleTest::altCornerScalesAboutThePivot()
{
    const QString layer = beginLayer();
    QVERIFY(!layer.isEmpty());
    pictura::PictureView* view = window_->activeView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(view && tools && canvas);
    QVERIFY(tools->beginFreeTransform(layer));
    const QPointF pivot = movePivot(*tools, view);
    QVERIFY(pivot.x() >= 0.0);
    const QPolygonF before = quadOf(view);

    const QPointF target = before.at(2) + QPointF(6.0, 9.0);
    canvas->mousePressed(before.at(2), Qt::LeftButton, int(Qt::AltModifier));
    canvas->mouseMoved(target);
    emit canvas->modifierKeyChanged(int(Qt::AltModifier));
    const QPolygonF after = quadOf(view);
    QVERIFY2(samePoint(pivotOf(view), pivot), "the reference point stays put");
    QVERIFY2(!samePoint(after.at(2), before.at(2)), "the dragged corner moves");
    QVERIFY2(scaledAbout(before, after, pivot, 2), "every corner scales about the pivot");
    QVERIFY2(after.at(0).x() < before.at(0).x() && after.at(0).y() < before.at(0).y(),
             "the opposite corner moves away from the pivot");
    canvas->mouseReleased(target);
    tools->cancelFreeTransform();
}

void TransformAltScaleTest::altEdgeScalesOneAxis()
{
    const QString layer = beginLayer();
    QVERIFY(!layer.isEmpty());
    pictura::PictureView* view = window_->activeView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(view && tools && canvas);
    QVERIFY(tools->beginFreeTransform(layer));
    const QPointF pivot = movePivot(*tools, view);
    QVERIFY(pivot.x() >= 0.0);
    const QPolygonF before = quadOf(view);

    const QPointF right = (before.at(1) + before.at(2)) / 2.0;
    const QPointF target = right + QPointF(8.0, 5.0);
    canvas->mousePressed(right, Qt::LeftButton, int(Qt::AltModifier));
    canvas->mouseMoved(target);
    emit canvas->modifierKeyChanged(int(Qt::AltModifier));
    const QPolygonF after = quadOf(view);
    QVERIFY2(samePoint(pivotOf(view), pivot), "the reference point stays put");
    QVERIFY2(after.at(1).x() > before.at(1).x(), "the dragged side moves right");
    QVERIFY2(after.at(0).x() < before.at(0).x(), "the opposite side moves left");
    QVERIFY2(std::abs(after.at(0).y() - before.at(0).y()) < kTolerance
                 && std::abs(after.at(3).y() - before.at(3).y()) < kTolerance,
             "the height is unchanged");
    canvas->mouseReleased(target);
    tools->cancelFreeTransform();
}

void TransformAltScaleTest::altToggleSwitchesWithoutCommitting()
{
    const QString layer = beginLayer();
    QVERIFY(!layer.isEmpty());
    pictura::PictureView* view = window_->activeView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(view && tools && canvas);
    QVERIFY(tools->beginFreeTransform(layer));
    QVERIFY(movePivot(*tools, view).x() >= 0.0);
    const QPolygonF before = quadOf(view);
    const int history = view->history_count();

    const QPointF target = before.at(2) + QPointF(6.0, 9.0);
    canvas->mousePressed(before.at(2), Qt::LeftButton, int(Qt::NoModifier));
    canvas->mouseMoved(target);
    const QPolygonF anchored = quadOf(view);
    QVERIFY2(samePoint(anchored.at(0), before.at(0)), "a plain drag keeps the opposite corner");

    emit canvas->modifierKeyChanged(int(Qt::AltModifier));
    const QPolygonF centred = quadOf(view);
    QVERIFY2(!samePoint(centred.at(0), before.at(0)), "Alt switches to the pivot anchor");
    emit canvas->modifierKeyChanged(int(Qt::NoModifier));
    QVERIFY2(sameQuad(quadOf(view), anchored), "releasing Alt restores the opposite anchor");
    emit canvas->modifierKeyChanged(int(Qt::AltModifier));
    QVERIFY2(sameQuad(quadOf(view), centred), "Alt again restores the pivot anchor");

    QVERIFY(view->transform_session_active());
    QCOMPARE(view->history_count(), history);
    canvas->mouseReleased(target);
    QVERIFY(view->transform_session_active());
    tools->cancelFreeTransform();
}

void TransformAltScaleTest::scaleModeAltScalesAboutThePivot()
{
    const QString layer = beginLayer();
    QVERIFY(!layer.isEmpty());
    pictura::PictureView* view = window_->activeView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(view && tools && canvas);
    QVERIFY(tools->beginTransformMode(layer, QStringLiteral("scale")));
    const QPointF pivot = movePivot(*tools, view);
    QVERIFY(pivot.x() >= 0.0);
    const QPolygonF before = quadOf(view);

    const QPointF target = before.at(2) + QPointF(6.0, 9.0);
    canvas->mousePressed(before.at(2), Qt::LeftButton, int(Qt::AltModifier));
    canvas->mouseMoved(target);
    emit canvas->modifierKeyChanged(int(Qt::AltModifier));
    const QPolygonF after = quadOf(view);
    QVERIFY2(samePoint(pivotOf(view), pivot), "the reference point stays put");
    QVERIFY2(scaledAbout(before, after, pivot, 2), "every corner scales about the pivot");
    QVERIFY2(!samePoint(after.at(0), before.at(0)), "the opposite corner moves");
    canvas->mouseReleased(target);
    tools->cancelFreeTransform();
}

void TransformAltScaleTest::ctrlAltCornerStillDistorts()
{
    const QString layer = beginLayer();
    QVERIFY(!layer.isEmpty());
    pictura::PictureView* view = window_->activeView();
    auto* tools = window_->findChild<pictura::ToolController*>();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(view && tools && canvas);
    QVERIFY(tools->beginFreeTransform(layer));
    const QPolygonF before = quadOf(view);

    const int mods = int(Qt::ControlModifier | Qt::AltModifier);
    const QPointF target = before.at(2) + QPointF(6.0, 9.0);
    canvas->mousePressed(before.at(2), Qt::LeftButton, mods);
    canvas->mouseMoved(target);
    emit canvas->modifierKeyChanged(mods);
    const QPolygonF after = quadOf(view);
    QVERIFY(!samePoint(after.at(2), before.at(2)));
    QVERIFY(samePoint(after.at(0), before.at(0)));
    QVERIFY(samePoint(after.at(1), before.at(1)));
    QVERIFY(samePoint(after.at(3), before.at(3)));
    canvas->mouseReleased(target);
    tools->cancelFreeTransform();
}

PICTURA_QT_TEST_MAIN(TransformAltScaleTest)
#include "tst_transform_alt_scale.moc"
