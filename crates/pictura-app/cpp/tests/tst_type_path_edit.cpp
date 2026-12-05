// Editing a type layer's path (#1684): the Paths panel Type Path row, Path and
// Direct Selection anchor, handle, and whole-path drags, the start and end
// markers and the flip, Dynamic Text refitting, and save and reopen.

#include <QtTest/QtTest>

#include "api/layers_bridge.h"
#include "api/transform_api.h"
#include "api/type_api.h"
#include "panels/paths_panel.h"
#include "selftest_paint_fixture.h"

#include <QtWidgets/QListWidget>

#include <array>
#include <memory>
#include <vector>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using Segment = std::array<double, 8>;

const QString kFont = QStringLiteral("Liberation Sans");
// One straight segment from (40, 160) to (340, 160), handles at the thirds.
const QString kLine = QStringLiteral("40 160 140 160 240 160 340 160");

QImage seed()
{
    QImage image(420, 320, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

// Commit `text` at (40, 160), as point type or on-path type on `pathPoints`,
// optionally with an end marker, and make it the current layer.
QString addType(Fixture& f, const QString& text, const QString& pathPoints = QString(),
                double end = -1.0)
{
    pictura::TypeSetting setting{};
    setting.x = 40.0;
    setting.y = 160.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    if (!pathPoints.isEmpty()) {
        setting.path_kind = 1;
        setting.path_points = pathPoints;
        setting.path_has_end = end >= 0.0;
        setting.path_end = end;
    }
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 24.0;
    const QString path = pictura::type_api::commitLayer(
        *f.view, {text, kFont, setting, character, pictura::type_api::defaultParagraphSetting()});
    f.frame.selectLayerPath(path);
    f.frame.refresh();
    return path;
}

pictura::TypeSetting setting(const Fixture& f, const QString& path)
{
    return pictura::type_api::readLayer(*f.view, path).spec.setting;
}

std::vector<Segment> segments(const Fixture& f, const QString& path)
{
    std::vector<Segment> out;
    for (const QString& text :
         setting(f, path).path_points.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QStringList values = text.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (values.size() == 8) {
            Segment segment{};
            for (int i = 0; i < 8; ++i) {
                segment[i] = values[i].toDouble();
            }
            out.push_back(segment);
        }
    }
    return out;
}

QRectF layerRect(const Fixture& f, const QString& path)
{
    const QStringList r
        = pictura::transform_api::layerRect(*f.view, path).toString().split(QLatin1Char(' '));
    return r.size() == 4 ? QRectF(QPointF(r[0].toDouble(), r[1].toDouble()),
                                  QPointF(r[2].toDouble(), r[3].toDouble()))
                         : QRectF();
}

// Press at `from`, move in a few steps, and release at `to`.
void dragFrom(const Fixture& f, const QPointF& from, const QPointF& to)
{
    f.drag({from, from + (to - from) * 0.25, from + (to - from) * 0.5, to});
}

bool near(const QPointF& a, const QPointF& b, double tolerance = 1.0)
{
    return QLineF(a, b).length() <= tolerance;
}

// The targeted type's start and end markers, read with Path Selection active.
std::array<QPointF, 2> markers(Fixture& f)
{
    const ::rust::Vec<double> m = pictura::type_path_marker_points(*f.view);
    if (m.size() != 8) {
        return {QPointF(-1, -1), QPointF(-1, -1)};
    }
    return {QPointF(m[0], m[1]), QPointF(m[4], m[5])};
}

QPointF markerUp(Fixture& f, int which)
{
    const ::rust::Vec<double> m = pictura::type_path_marker_points(*f.view);
    return m.size() == 8 ? QPointF(m[4 * which + 2], m[4 * which + 3]) : QPointF();
}

QString reopenedTypeLayer(pictura::PictureView& view)
{
    for (int i = 0; i < view.layer_count(); ++i) {
        if (pictura::type_api::readLayer(view, QString::number(i)).isType) {
            return QString::number(i);
        }
    }
    return QString();
}

} // namespace

class TypePathEditTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void pathsPanelListsTypePath();
    void directSelectionDragsAnchor();
    void directSelectionDragsHandle();
    void pathSelectionMovesPath();
    void penIgnoresTypePath();
    void dynamicAnchorDragRefits();
    void dragStartMarker();
    void dragEndMarker();
    void dragAcrossFlips();
    void editSaveReopen();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void TypePathEditTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void TypePathEditTest::init()
{
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    auto* group = tools->optionsFor<pictura::PenGroup>(pictura::ToolId::Pen);
    QVERIFY(group);
    pictura::PenOptions o = group->get();
    o.mode = 1;
    o.pathAllLayers = false;
    group->set(o);
}

void TypePathEditTest::pathsPanelListsTypePath()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_row"));
    QVERIFY2(f.ok(), "fixture");
    auto* panel = window_->findChild<pictura::PathsPanel*>(QStringLiteral("pathsPanel"));
    QVERIFY(panel);
    panel->setView(f.view);
    const auto typeRows = [panel]() {
        int rows = 0;
        for (int i = 0; i < panel->listForTest()->count(); ++i) {
            rows += panel->listForTest()->item(i)->text().endsWith(QStringLiteral(" Type Path"));
        }
        return rows;
    };
    addType(f, QStringLiteral("Along"), kLine);
    panel->refresh();
    QCOMPARE(typeRows(), 1);
    addType(f, QStringLiteral("Point"));
    panel->refresh();
    QCOMPARE(typeRows(), 0);
}

void TypePathEditTest::directSelectionDragsAnchor()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_anchor"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Anchor edit"), kLine);
    const QString before = setting(f, path).path_points;
    const QRectF rectBefore = layerRect(f, path);
    window_->setActiveTool(pictura::ToolId::DirectSelection);
    QVERIFY(pictura::path_target_is_type(*f.view));
    QVERIFY(pictura::path_selection_target_editable(*f.view));
    const int base = f.view->history_index();
    dragFrom(f, QPointF(340, 160), QPointF(340, 220));
    QVERIFY2(f.committedOnce(base, "Drag Anchor Point"), "one Drag Anchor Point state");
    const std::vector<Segment> moved = segments(f, path);
    QCOMPARE(int(moved.size()), 1);
    QVERIFY2(near(QPointF(moved[0][6], moved[0][7]), QPointF(340, 220)), "the end anchor moved");
    QVERIFY2(layerRect(f, path) != rectBefore, "the type re-laid along the path");
    QVERIFY(f.view->undo());
    QCOMPARE(setting(f, path).path_points, before);
}

void TypePathEditTest::directSelectionDragsHandle()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_handle"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Handle"),
                                 QStringLiteral("40 160 140 80 240 160 340 160"));
    pictura::ShapeSpec box{};
    box.boxed = true;
    box.x0 = 120;
    box.x1 = 160;
    box.y0 = 60;
    box.y1 = 95;
    QVERIFY(!pictura::shape_add_layer(*f.view, box, 0xff2244aau).isEmpty());
    window_->selectLayerPath(path);
    auto* pen = f.tools->optionsFor<pictura::PenGroup>(pictura::ToolId::Pen);
    QVERIFY(pen);
    auto options = pen->get();
    options.pathAllLayers = true;
    pen->set(options);
    window_->setActiveTool(pictura::ToolId::DirectSelection);
    f.drag({QPointF(40, 160)});
    const int base = f.view->history_index();
    dragFrom(f, QPointF(140, 80), QPointF(140, 100));
    QCOMPARE(window_->layerAnchor(), path);
    QVERIFY2(f.committedOnce(base, "Drag Direction Point"), "one Drag Direction Point state");
    const std::vector<Segment> moved = segments(f, path);
    QCOMPARE(int(moved.size()), 1);
    QVERIFY2(near(QPointF(moved[0][2], moved[0][3]), QPointF(140, 100)), "the out handle moved");
}

void TypePathEditTest::pathSelectionMovesPath()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_whole"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Whole"), kLine);
    window_->setActiveTool(pictura::ToolId::PathSelection);
    const int base = f.view->history_index();
    dragFrom(f, QPointF(190, 160), QPointF(220, 160));
    QVERIFY2(f.committedOnce(base, "Drag Path"), "one Drag Path state");
    const std::vector<Segment> moved = segments(f, path);
    QCOMPARE(int(moved.size()), 1);
    QVERIFY(near(QPointF(moved[0][0], moved[0][1]), QPointF(70, 160)));
    QVERIFY(near(QPointF(moved[0][6], moved[0][7]), QPointF(370, 160)));
}

void TypePathEditTest::penIgnoresTypePath()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_pen"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Untouched"), kLine);
    window_->setActiveTool(pictura::ToolId::Pen);
    f.drag({QPointF(60, 40)});
    f.drag({QPointF(200, 40)});
    QVERIFY2(pictura::paths_has_work_path(*f.view), "the Pen draws a Work Path");
    QCOMPARE(setting(f, path).path_points, kLine);
}

void TypePathEditTest::dynamicAnchorDragRefits()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_dynamic"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Round and round"));
    pictura::type_api::DynamicSetting circle;
    circle.shape = pictura::type_api::DynamicShape::Circle;
    QVERIFY(pictura::type_api::commitDynamic(*f.view, path, circle));
    const double sizeBefore = pictura::type_api::readLayer(*f.view, path).spec.character.size;
    const std::vector<Segment> before = segments(f, path);
    QVERIFY(!before.empty());
    // The circle starts at its leftmost anchor; pull it further out.
    const QPointF anchor(before[0][0], before[0][1]);
    window_->setActiveTool(pictura::ToolId::DirectSelection);
    const int base = f.view->history_index();
    dragFrom(f, anchor, anchor - QPointF(40, 0));
    QVERIFY2(f.committedOnce(base, "Drag Anchor Point"), "one Drag Anchor Point state");
    QCOMPARE(int(pictura::type_api::layerDynamic(*f.view, path).shape),
             int(pictura::type_api::DynamicShape::OnPath));
    const double sizeAfter = pictura::type_api::readLayer(*f.view, path).spec.character.size;
    QVERIFY2(sizeAfter > sizeBefore, "the longer path refits the size up");
}

void TypePathEditTest::dragStartMarker()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_start"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Start"), kLine);
    window_->setActiveTool(pictura::ToolId::PathSelection);
    const auto [start, end] = markers(f);
    QVERIFY(near(start, QPointF(40, 160)));
    QVERIFY(near(end, QPointF(340, 160)));
    const QRectF rectBefore = layerRect(f, path);
    const int base = f.view->history_index();
    dragFrom(f, start, QPointF(80, 158));
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "one Edit Type Layer state");
    QVERIFY2(qAbs(setting(f, path).path_start - 40.0) < 1.5, "the start moved 40 px");
    QVERIFY2(layerRect(f, path).left() > rectBefore.left() + 30, "the text moved right");
}

void TypePathEditTest::dragEndMarker()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_end"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("End"), kLine, 250.0);
    window_->setActiveTool(pictura::ToolId::DirectSelection);
    const auto [start, end] = markers(f);
    QVERIFY(near(end, QPointF(290, 160)));
    const int base = f.view->history_index();
    dragFrom(f, end, QPointF(190, 158));
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "one Edit Type Layer state");
    const pictura::TypeSetting s = setting(f, path);
    QVERIFY(s.path_has_end);
    QVERIFY2(qAbs(s.path_end - 150.0) < 1.5, "the end sits half-way");
    Q_UNUSED(start);
}

void TypePathEditTest::dragAcrossFlips()
{
    Fixture f(*window_, seed(), QStringLiteral("pictura_type_path_flip"));
    QVERIFY2(f.ok(), "fixture");
    const QString plain = addType(f, QStringLiteral("Flip"), kLine);
    window_->setActiveTool(pictura::ToolId::PathSelection);
    int base = f.view->history_index();
    QPointF start = markers(f)[0];
    QPointF up = markerUp(f, 0);
    dragFrom(f, start, start - up * 40.0);
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "one state for the plain flip");
    QVERIFY2(setting(f, plain).path_flip, "the plain layer flipped");

    const QString arch = addType(f, QStringLiteral("Arching"));
    pictura::type_api::DynamicSetting setting;
    setting.shape = pictura::type_api::DynamicShape::Arch;
    QVERIFY(pictura::type_api::commitDynamic(*f.view, arch, setting));
    window_->setActiveTool(pictura::ToolId::PathSelection);
    f.frame.refresh();
    base = f.view->history_index();
    start = markers(f)[0];
    up = markerUp(f, 0);
    QVERIFY(!up.isNull());
    dragFrom(f, start, start - up * 40.0);
    QVERIFY2(f.committedOnce(base, "Edit Type Layer"), "one state for the dynamic flip");
    QVERIFY2(pictura::type_api::layerDynamic(*f.view, arch).reverse,
             "the dynamic layer reverses direction");
}

void TypePathEditTest::editSaveReopen()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_path_save"));
    QVERIFY2(f.ok(), "fixture");
    const QString path = addType(f, QStringLiteral("Saved edit"), kLine);
    frame.setActiveTool(pictura::ToolId::DirectSelection);
    dragFrom(f, QPointF(340, 160), QPointF(340, 220));
    const QString file = QDir::temp().filePath(QStringLiteral("pictura_type_path_edit.psd"));
    QFile::remove(file);
    QVERIFY2(frame.saveActiveAs(file), "saves the PSD");
    QVERIFY2(frame.openDocumentAtPath(file, false), "reopens the PSD");
    pictura::PictureView* reopened = frame.activeView();
    QVERIFY(reopened != nullptr);
    const QString layer = reopenedTypeLayer(*reopened);
    QVERIFY2(!layer.isEmpty(), "the type layer reopens");
    const QStringList values = pictura::type_api::readLayer(*reopened, layer)
                                   .spec.setting.path_points.split(QLatin1Char(' '),
                                                                   Qt::SkipEmptyParts);
    QCOMPARE(values.size(), 8);
    QVERIFY2(near(QPointF(values[6].toDouble(), values[7].toDouble()), QPointF(340, 220)),
             "the dragged anchor survives");
    frame.closeDocument(frame.activeDocumentIndex(), false);
    QFile::remove(file);
    Q_UNUSED(path);
}

PICTURA_QT_TEST_MAIN(TypePathEditTest)
#include "tst_type_path_edit.moc"
