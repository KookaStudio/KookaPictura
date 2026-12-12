// View > Snap (#305): each tool's drag lands on the Snap To targets, and Smart
// Guides follow the Snap switch.

#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"
#include "commands.h"
#include "selftest_paint_fixture.h"
#include "session.h"
#include "smart_guides.h"

#include <QtGui/QAction>
#include <QtGui/QImage>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

QImage seed(int width = 200, int height = 200)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

QAction* action(pictura::PicturaMainWindow& frame, const char* id)
{
    frame.registry()->refresh();
    return frame.registry()->action(QString::fromLatin1(id));
}

// Flips a View menu toggle for the scope of a test. Declared after the
// fixture so it is undone while the document is still open.
class Toggled {
public:
    Toggled(pictura::PicturaMainWindow& frame, const char* id)
        : frame_(frame), id_(id)
    {
        action(frame_, id_)->trigger();
    }
    ~Toggled() { action(frame_, id_)->trigger(); }
    Toggled(const Toggled&) = delete;
    Toggled& operator=(const Toggled&) = delete;

private:
    pictura::PicturaMainWindow& frame_;
    const char* id_;
};

// A document at 100% zoom with one document guide.
void prepare(Fixture& f, bool vertical, double position)
{
    f.canvas->setZoom(1.0, f.canvas->rect().center());
    QVERIFY(pictura::add_guide(*f.view, vertical, position) >= 0);
    f.tools->refreshGuides();
}

QRect selectionBounds(const Fixture& f)
{
    const ::rust::Vec<std::int32_t> b = f.view->selection_bounds_extents();
    return b.size() == 4 ? QRect(b[0], b[1], b[2], b[3]) : QRect();
}

QRectF subpathBounds(const Fixture& f, int sp)
{
    const ::rust::Vec<double> b = pictura::path_subpath_bounds(*f.view, sp);
    return b.size() == 4 ? QRectF(QPointF(b[0], b[1]), QPointF(b[2], b[3])) : QRectF();
}

QRect userSlice(const Fixture& f)
{
    const auto fields = pictura::resolved_slice_fields(*f.view);
    for (size_t i = 0; i + 5 < fields.size(); i += 6) {
        if (fields[i + 5] >= 0) {
            return QRect(fields[i], fields[i + 1], fields[i + 2], fields[i + 3]);
        }
    }
    return QRect();
}

// A layer holding a copy of the Background's `rect`, selected.
QString addSquare(Fixture& f, const QRect& rect)
{
    f.view->select_rect(rect.x(), rect.y(), rect.width(), rect.height(), QStringLiteral("new"),
                        0.0);
    const QString path = f.view->layer_via_copy(QStringLiteral("0"));
    f.view->deselect();
    if (!path.isEmpty()) {
        f.frame.selectLayerPath(path);
    }
    return path;
}

double contentLeft(const Fixture& f, const QString& path)
{
    return pictura::transform_api::contentRect(*f.view, path).left;
}

// A paragraph type box from `from` to `to` holding "HH", still being edited.
void startParagraph(Fixture& f, const QPointF& from, const QPointF& to)
{
    f.frame.setActiveTool(pictura::ToolId::HorizontalType);
    f.drag({from, (from + to) / 2.0, to});
    QTest::keyClicks(f.canvas, QStringLiteral("HH"));
}

void setPenPathMode(Fixture& f)
{
    auto* group = f.tools->optionsFor<pictura::PenGroup>(pictura::ToolId::Pen);
    pictura::PenOptions o = group->get();
    o.mode = 1;
    group->set(o);
}

} // namespace

class ViewSnapToolsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void marquee();
    void marqueeSnapOff();
    void crop();
    void cropSnapOff();
    void slice();
    void sliceSelect();
    void shape();
    void penAnchor();
    void pathComponent();
    void moveLayer();
    void selectionMove();
    void transformHandle();
    void transformMove();
    void smartGuidesSnapOff();
    void nearerTargetWins();
    void typeMoveDashedBox();
    void typeMoveInkBox();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ViewSnapToolsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void ViewSnapToolsTest::marquee()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_marquee"));
    QVERIFY(f.ok());
    prepare(f, true, 40);
    window_->setActiveTool(pictura::ToolId::Marquee);
    f.drag({QPointF(15, 15), QPointF(30, 25), QPointF(37, 30)});
    QCOMPARE(selectionBounds(f), QRect(15, 15, 25, 15));
}

void ViewSnapToolsTest::marqueeSnapOff()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_marquee_off"));
    QVERIFY(f.ok());
    Toggled off(*window_, pictura::command_ids::ViewSnap);
    prepare(f, true, 40);
    window_->setActiveTool(pictura::ToolId::Marquee);
    f.drag({QPointF(15, 15), QPointF(30, 25), QPointF(37, 30)});
    QCOMPARE(selectionBounds(f), QRect(15, 15, 22, 15));
}

void ViewSnapToolsTest::crop()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_crop"));
    QVERIFY(f.ok());
    prepare(f, false, 50);
    window_->setActiveTool(pictura::ToolId::Crop);
    f.drag({QPointF(10, 10), QPointF(30, 30), QPointF(60, 47)});
    QCOMPARE(f.tools->pendingCropRect().bottom() + 1, 50);
    QCOMPARE(f.tools->pendingCropRect().top(), 10);
}

void ViewSnapToolsTest::cropSnapOff()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_crop_off"));
    QVERIFY(f.ok());
    Toggled off(*window_, pictura::command_ids::ViewSnap);
    f.canvas->setZoom(1.0, f.canvas->rect().center());
    window_->setActiveTool(pictura::ToolId::Crop);
    f.drag({QPointF(10, 10), QPointF(30, 30), QPointF(60, 197)});
    QCOMPARE(f.tools->pendingCropRect().bottom() + 1, 197);
}

void ViewSnapToolsTest::slice()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_slice"));
    QVERIFY(f.ok());
    prepare(f, true, 40);
    window_->setActiveTool(pictura::ToolId::Slice);
    f.drag({QPointF(15, 15), QPointF(30, 25), QPointF(37, 30)});
    const QRect slice = userSlice(f);
    QCOMPARE(slice.left(), 15);
    QCOMPARE(slice.left() + slice.width(), 40);
}

void ViewSnapToolsTest::sliceSelect()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_slice_select"));
    QVERIFY(f.ok());
    prepare(f, true, 60);
    pictura::add_user_slice(*f.view, 10, 70, 20, 20);
    window_->setActiveTool(pictura::ToolId::SliceSelect);
    f.drag({QPointF(20, 80), QPointF(35, 80), QPointF(47, 80)});
    const QRect slice = userSlice(f);
    QCOMPARE(slice.left(), 40);
    QCOMPARE(slice.width(), 20);
}

void ViewSnapToolsTest::shape()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_shape"));
    QVERIFY(f.ok());
    prepare(f, true, 40);
    window_->setActiveTool(pictura::ToolId::Rectangle);
    f.drag({QPointF(15, 15), QPointF(30, 25), QPointF(37, 30)});
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    const QRectF bounds = subpathBounds(f, 0);
    // The shape path is stored in f32.
    QVERIFY2(qAbs(bounds.left() - 15.0) < 1e-3, qPrintable(QString::number(bounds.left())));
    QVERIFY2(qAbs(bounds.right() - 40.0) < 1e-3, qPrintable(QString::number(bounds.right())));
}

void ViewSnapToolsTest::penAnchor()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_pen"));
    QVERIFY(f.ok());
    setPenPathMode(f);
    prepare(f, true, 40);
    window_->setActiveTool(pictura::ToolId::Pen);
    f.drag({QPointF(37, 20)});
    const ::rust::Vec<double> point = pictura::path_point(*f.view, 0, 0);
    QCOMPARE(point.size(), size_t(9));
    QCOMPARE(QPointF(point[0], point[1]), QPointF(40, 20));
}

void ViewSnapToolsTest::pathComponent()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_path"));
    QVERIFY(f.ok());
    setPenPathMode(f);
    f.canvas->setZoom(1.0, f.canvas->rect().center());
    window_->setActiveTool(pictura::ToolId::Pen);
    for (const QPointF& p : {QPointF(10, 70), QPointF(30, 70), QPointF(30, 90), QPointF(10, 90),
                             QPointF(10, 70)}) {
        f.drag({p});
    }
    QCOMPARE(subpathBounds(f, 0).left(), 10.0);
    QVERIFY(pictura::add_guide(*f.view, true, 40) >= 0);
    f.tools->refreshGuides();
    window_->setActiveTool(pictura::ToolId::PathSelection);
    f.drag({QPointF(20, 80), QPointF(30, 80), QPointF(47, 80)});
    QCOMPARE(subpathBounds(f, 0).left(), 40.0);
}

void ViewSnapToolsTest::moveLayer()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_move"));
    QVERIFY(f.ok());
    Toggled smartOff(*window_, pictura::command_ids::ViewShowSmartGuides);
    prepare(f, true, 40);
    const QString layer = addSquare(f, QRect(60, 100, 20, 20));
    QVERIFY(!layer.isEmpty());
    window_->setActiveTool(pictura::ToolId::Move);
    f.drag({QPointF(70, 110), QPointF(60, 110), QPointF(53, 110)});
    QCOMPARE(contentLeft(f, layer), 40.0);
}

void ViewSnapToolsTest::selectionMove()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_selection_move"));
    QVERIFY(f.ok());
    prepare(f, true, 40);
    window_->setActiveTool(pictura::ToolId::Marquee);
    QVERIFY(f.view->select_rect(10, 100, 20, 20, QStringLiteral("new"), 0.0));
    f.drag({QPointF(20, 110), QPointF(35, 110), QPointF(47, 110)});
    QCOMPARE(selectionBounds(f).left(), 40);
}

void ViewSnapToolsTest::transformHandle()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_transform_handle"));
    QVERIFY(f.ok());
    prepare(f, true, 80);
    const QString layer = addSquare(f, QRect(40, 100, 20, 20));
    QVERIFY(!layer.isEmpty());
    QVERIFY(f.tools->beginFreeTransform(layer));
    f.drag({QPointF(60, 110), QPointF(70, 110), QPointF(77, 110)});
    const QPolygonF quad = pictura::transform_api::quad(*f.view).corners;
    QCOMPARE(quad.boundingRect().right(), 80.0);
    f.tools->cancelFreeTransform();
}

void ViewSnapToolsTest::transformMove()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_transform_move"));
    QVERIFY(f.ok());
    prepare(f, true, 40);
    const QString layer = addSquare(f, QRect(20, 100, 20, 20));
    QVERIFY(!layer.isEmpty());
    QVERIFY(f.tools->beginFreeTransform(layer));
    // Off the centre, where the reference point would take the press.
    f.drag({QPointF(25, 105), QPointF(35, 105), QPointF(42, 105)});
    const QPolygonF quad = pictura::transform_api::quad(*f.view).corners;
    QCOMPARE(quad.boundingRect().left(), 40.0);
    f.tools->cancelFreeTransform();
}

void ViewSnapToolsTest::smartGuidesSnapOff()
{
    Fixture f(*window_, seed(200, 160), QStringLiteral("snap_tools_smart_off"));
    QVERIFY(f.ok());
    Toggled off(*window_, pictura::command_ids::ViewSnap);
    f.canvas->setZoom(1.0, f.canvas->rect().center());
    const QString layer = addSquare(f, QRect(60, 60, 20, 20));
    QVERIFY(!layer.isEmpty());
    window_->setActiveTool(pictura::ToolId::Move);
    // Two pixels short of the document centre (100, 80) on both axes.
    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(178, 148));
    QVERIFY2(!f.canvas->hasSmartGuidesForTest(), "no guide without an exact alignment");
    QCOMPARE(f.canvas->moveOutlineForTest().center(), QPointF(98, 78));
    f.canvas->mouseReleased(QPointF(178, 148));
    QCOMPARE(contentLeft(f, layer), 88.0);
}

void ViewSnapToolsTest::nearerTargetWins()
{
    Fixture f(*window_, seed(200, 160), QStringLiteral("snap_tools_smart_compete"));
    QVERIFY(f.ok());
    prepare(f, true, 88);
    const QString layer = addSquare(f, QRect(60, 60, 20, 20));
    QVERIFY(!layer.isEmpty());
    window_->setActiveTool(pictura::ToolId::Move);
    // Moved 27 right: the centre is 3 short of 100, the left edge 1 short of 88.
    f.canvas->mousePressed(QPointF(150, 140), Qt::LeftButton, int(Qt::NoModifier));
    f.canvas->mouseMoved(QPointF(177, 140));
    for (const pictura::SmartGuideLine& line : f.canvas->smartGuidesForTest()) {
        QVERIFY2(!line.vertical, "the guide won the vertical axis");
    }
    f.canvas->mouseReleased(QPointF(177, 140));
    QCOMPARE(contentLeft(f, layer), 88.0);
}

void ViewSnapToolsTest::typeMoveDashedBox()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_type_box"));
    QVERIFY(f.ok());
    Toggled smartOff(*window_, pictura::command_ids::ViewShowSmartGuides);
    prepare(f, true, 170);
    startParagraph(f, QPointF(20, 20), QPointF(140, 100));
    QCOMPARE(f.canvas->typeOverlayBoxForTest().boundingRect().right(), 140.0);
    // The dashed right edge moves to 167, three pixels short of the guide.
    f.drag({QPointF(150, 180), QPointF(160, 180), QPointF(177, 180)});
    const double right = f.canvas->typeOverlayBoxForTest().boundingRect().right();
    QVERIFY2(qAbs(right - 170.0) < 0.01, qPrintable(QString::number(right)));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
}

void ViewSnapToolsTest::typeMoveInkBox()
{
    Fixture f(*window_, seed(), QStringLiteral("snap_tools_type_ink"));
    QVERIFY(f.ok());
    Toggled smartOff(*window_, pictura::command_ids::ViewShowSmartGuides);
    startParagraph(f, QPointF(20, 20), QPointF(160, 100));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    const QString path = QString(f.view->active_layer_path());
    const pictura::transform_api::LayerRect ink = pictura::transform_api::contentRect(*f.view, path);
    QVERIFY2(ink.valid, "the text has ink");
    // The guide sits 30 pixels right of the ink; the dashed edges stay out of reach.
    const double guide = ink.right + 30.0;
    prepare(f, true, guide);
    f.drag({QPointF(60, 40)});
    QVERIFY2(f.tools->textSession() && f.tools->textSession()->textActive(), "reopened");
    f.drag({QPointF(150, 180), QPointF(160, 180), QPointF(178, 180)});
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    const pictura::transform_api::LayerRect moved =
        pictura::transform_api::contentRect(*f.view, path);
    QVERIFY2(qAbs(moved.right - guide) <= 1.0,
             qPrintable(QStringLiteral("ink right %1, guide %2")
                            .arg(moved.right)
                            .arg(guide)));
}

PICTURA_QT_TEST_MAIN(ViewSnapToolsTest)
#include "tst_view_snap_tools.moc"
