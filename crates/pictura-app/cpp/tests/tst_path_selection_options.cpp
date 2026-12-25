#include <QtTest/QtTest>

#include "api/layers_bridge.h"
#include "commands.h"
#include "api/transform_bridge.h"
#include "panels/layers_panel_test_access.h"
#include "panels/numeric_field.h"
#include "panels/paths_panel.h"
#include "path_overlay.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"

#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QMenu>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QMessageBox>

#include <cmath>
#include <limits>

namespace {
using paint_fixture::Fixture;

// Two 8.24 mask encodes can round each coordinate by half a grid step.
constexpr double kMaskTolerance = 100.0 / double(1u << 24);

bool maskPointNear(QPointF actual, QPointF expected)
{
    return std::abs(actual.x() - expected.x()) <= kMaskTolerance
        && std::abs(actual.y() - expected.y()) <= kMaskTolerance;
}

QImage seed()
{
    QImage image(100, 100, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

QString addShape(Fixture& f, double left, double top, double right, double bottom,
                 bool stroke = false, QRgb fill = 0xffcc2233u)
{
    pictura::ShapeSpec spec{};
    spec.boxed = true;
    spec.stroke = stroke;
    spec.stroke_width = 2;
    spec.stroke_color = 0xff00ff00u;
    spec.x0 = left;
    spec.y0 = top;
    spec.x1 = right;
    spec.y1 = bottom;
    return pictura::shape_add_layer(*f.view, spec, fill);
}

void click(Fixture& f, QPointF point, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QTest::mouseClick(f.canvas, Qt::LeftButton, mods, f.canvas->imageToWidget(point).toPoint());
}

void rectangle(rust::Vec<double>& values, double l, double t, double r, double b)
{
    values.push_back(std::numeric_limits<double>::quiet_NaN());
    for (double n : {1.0, 0.0, 0.0, 0.0, 0.0}) values.push_back(n);
    for (QPointF p : {QPointF(l, t), QPointF(r, t), QPointF(r, b), QPointF(l, b)})
        for (double n : {p.x(), p.y(), p.x(), p.y(), p.x(), p.y()}) values.push_back(n);
}

QAction* pathAction(Fixture& f, const char* buttonName, const char* actionName)
{
    auto* button = f.frame.findChild<QToolButton*>(QString::fromLatin1(buttonName));
    if (!button || !button->menu()) return nullptr;
    QMetaObject::invokeMethod(button->menu(), "aboutToShow");
    return button->menu()->findChild<QAction*>(QString::fromLatin1(actionName));
}

void selectLayerRows(Fixture& f, const QStringList& paths)
{
    auto* panel = f.frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    auto* tree = panel->findChild<QTreeView*>();
    QVERIFY(tree);
    panel->refresh();
    for (int i = 0; i < paths.size(); ++i) {
        const QRect row = layersTest(*panel).rowViewportRectForTest(paths.at(i));
        const QRect name = layersTest(*panel).rowNameRectForTest(paths.at(i));
        QVERIFY(!row.isEmpty() && !name.isEmpty());
        QTest::mouseClick(tree->viewport(), Qt::LeftButton,
                          i == 0 ? Qt::NoModifier : Qt::ControlModifier,
                          row.topLeft() + name.center());
    }
    const auto selected = f.frame.selectedLayerPaths();
    QCOMPARE(selected.size(), paths.size());
    for (const QString& path : paths) {
        QVERIFY(selected.contains(path));
    }
}

QPointF anchor(Fixture& f, int component, int point)
{
    const auto p = pictura::path_point(*f.view, component, point);
    return p.size() == 9 ? QPointF(p[0], p[1]) : QPointF(-1, -1);
}

} // namespace

class PathSelectionOptionsTest : public QObject {
    Q_OBJECT
private slots:
    void canvasTargets();
    void pathsRowRouting();
    void openLineHitPrecedence();
    void shapeControls();
    void focusedLayerCommands();
    void pathOperationsMenu();
    void selectedShapeOutlines();
    void componentPathOperations_data();
    void componentPathOperations();
    void selectedShapeLayerOperations_data();
    void selectedShapeLayerOperations();
    void ineligibleShapeLayerOperations_data();
    void ineligibleShapeLayerOperations();
    void explicitPathKeepsShapeLayers();
    void arrangementAndDisplay();
    void layerEligibility();
    void targetChangeCancelsGestureAndTransform();
    void liveShapeRetarget();
    void edgeSnapAndConstrainedDrag();
    void curvedEdgeSnap();
private:
    pictura::test::ScopedStateHome stateHome_;
};

void PathSelectionOptionsTest::canvasTargets()
{
    QVERIFY(stateHome_.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_targets"));
    QVERIFY(f.ok());
    const QString lower = addShape(f, 10, 10, 60, 60);
    QVERIFY(!lower.isEmpty());
    const QString upper = addShape(f, 30, 30, 80, 80);
    QVERIFY(!upper.isEmpty());
    window->selectLayerPath(lower);
    window->setActiveTool(pictura::ToolId::PathSelection);
    auto* scope = window->findChild<QComboBox*>(QStringLiteral("optionsPathScope"));
    QVERIFY(scope);
    scope->setCurrentIndex(0);
    click(f, {40, 40});
    QCOMPARE(window->layerAnchor(), lower);
    QVERIFY(pictura::path_target_is_layer(*f.view));
    scope->setCurrentIndex(1);
    click(f, {40, 40});
    QCOMPARE(window->layerAnchor(), upper);
    click(f, {15, 15}, Qt::ShiftModifier);
    QCOMPARE(window->layerAnchor(), lower);
    QVERIFY(window->selectedLayerPaths().contains(lower));
    QVERIFY(window->selectedLayerPaths().contains(upper));
    click(f, {15, 15});
    QCOMPARE(window->layerAnchor(), lower);
    QCOMPARE(window->selectedLayerPaths(), QStringList{lower});
}

void PathSelectionOptionsTest::pathsRowRouting()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_row_routing"));
    QVERIFY(f.ok());
    const QString lower = addShape(f, 10, 10, 40, 40);
    const QString upper = addShape(f, 55, 55, 85, 85);
    QVERIFY(!lower.isEmpty() && !upper.isEmpty());
    window->selectLayerPath(lower);
    const int saved = pictura::paths_new(*f.view, QStringLiteral("Saved geometry"));
    QVERIFY(saved >= 0);
    rust::Vec<double> outline;
    rectangle(outline, 15, 15, 35, 35);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    auto* panel = window->findChild<pictura::PathsPanel*>(QStringLiteral("pathsPanel"));
    QVERIFY(panel);
    panel->refresh();
    auto* list = panel->listForTest();
    QVERIFY(list);
    int row = -1;
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i)->data(Qt::UserRole).toInt() == saved) row = i;
    }
    QVERIFY(row >= 0);
    list->setCurrentRow(row);
    QCOMPARE(pictura::paths_active(*f.view), saved);
    window->setActiveTool(pictura::ToolId::PathSelection);
    pictura::set_layer_target(*f.view, {lower, upper}, lower);
    QCOMPARE(window->layerAnchor(), lower);
    QCOMPARE(window->selectedLayerPaths().size(), 2);
    QCOMPARE(pictura::paths_active(*f.view), saved);
    QVERIFY(!pictura::path_target_is_layer(*f.view));
    const QPointF original = anchor(f, 0, 0);
    const int before = f.view->history_index();
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget({25, 25}).toPoint());
    QTest::mouseMove(f.canvas, f.canvas->imageToWidget({30, 30}).toPoint());
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget({30, 30}).toPoint());
    const QPointF moved = anchor(f, 0, 0);
    QVERIFY(moved != original);
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(f.view->undo());
    QCOMPARE(pictura::paths_active(*f.view), saved);
    QVERIFY(!pictura::path_target_is_layer(*f.view));
    QCOMPARE(anchor(f, 0, 0), original);
    QVERIFY(f.view->redo());
    QCOMPARE(pictura::paths_active(*f.view), saved);
    QCOMPARE(anchor(f, 0, 0), moved);
    window->selectLayerPath(upper);
    QCOMPARE(window->layerAnchor(), upper);
    QCOMPARE(pictura::paths_active(*f.view), -2);
    QVERIFY(pictura::path_target_is_layer(*f.view));
    click(f, {70, 70});
    QCOMPARE(window->layerAnchor(), upper);
    panel->refresh();
    list->setCurrentRow(row);
    QCOMPARE(pictura::paths_active(*f.view), saved);
    QCOMPARE(anchor(f, 0, 0), moved);
}

void PathSelectionOptionsTest::openLineHitPrecedence()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_open_hit"));
    QVERIFY(f.ok());
    const int saved = pictura::paths_new(*f.view, QStringLiteral("Open over closed"));
    QVERIFY(saved >= 0);
    rust::Vec<double> outline;
    rectangle(outline, 5, 5, 90, 90);
    outline.push_back(std::numeric_limits<double>::quiet_NaN());
    for (double n : {0.0, 0.0, 0.0, 0.0, 0.0}) outline.push_back(n);
    for (QPointF point : {QPointF(10, 10), QPointF(80, 10), QPointF(80, 80)})
        for (double n : {point.x(), point.y(), point.x(), point.y(), point.x(), point.y()})
            outline.push_back(n);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {65, 25});
    QCOMPARE(f.canvas->pathOverlaySelectedAnchorCountForTest(), 4);
    click(f, {45, 10});
    QCOMPARE(f.canvas->pathOverlaySelectedAnchorCountForTest(), 3);
}

void PathSelectionOptionsTest::focusedLayerCommands()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    QImage exactSeed(64, 64, QImage::Format_RGB32);
    exactSeed.fill(Qt::white);
    Fixture f(*window, exactSeed, QStringLiteral("path_options_focused"));
    QVERIFY(f.ok());
    const QString lower = addShape(f, 5, 5, 45, 45);
    window->selectLayerPath(lower);
    rust::Vec<double> paths;
    rectangle(paths, 5, 5, 30, 30);
    rectangle(paths, 20, 20, 45, 45);
    QVERIFY(pictura::shape_replace_active_outline(*f.view, {paths.data(), paths.size()}));
    const QString upper = addShape(f, 55, 55, 90, 90);
    window->selectLayerPath(upper);
    QVERIFY(pictura::shape_replace_active_outline(*f.view, {paths.data(), paths.size()}));
    window->setActiveTool(pictura::ToolId::PathSelection);
    auto* scope = window->findChild<QComboBox*>(QStringLiteral("optionsPathScope"));
    QVERIFY(scope);
    scope->setCurrentIndex(1);
    click(f, {10, 10});
    QCOMPARE(window->layerAnchor(), upper);
    window->selectLayerPath(lower);
    click(f, {10, 10}, Qt::ShiftModifier);
    QCOMPARE(window->layerAnchor(), upper);
    QVERIFY(window->selectedLayerPaths().contains(lower));
    const QRgb upperOnly = f.view->sample_argb(10, 10);
    const QRgb overlap = f.view->sample_argb(25, 25);
    const QRgb otherPart = f.view->sample_argb(40, 40);
    QCOMPARE(pictura::path_point_count(*f.view, 0), 4);
    const int before = f.view->history_index();
    auto* merge = pathAction(f, "optionsPathOperations", "optionsMergeShapeComponents");
    QVERIFY(merge && merge->isEnabled());
    merge->trigger();
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(pictura::path_point_count(*f.view, 0) > 4);
    QCOMPARE(f.view->sample_argb(10, 10), upperOnly);
    QCOMPARE(f.view->sample_argb(25, 25), overlap);
    QCOMPARE(f.view->sample_argb(40, 40), otherPart);
    window->selectLayerPath(lower);
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    window->selectLayerPath(upper);
    QVERIFY(f.view->undo());
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(f.view->redo());
    QCOMPARE(window->layerAnchor(), upper);
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(pictura::path_point_count(*f.view, 0) > 4);
    click(f, {10, 10});
    const QPointF original = anchor(f, 0, 0);
    const int transformBefore = f.view->history_index();
    QVERIFY(window->registry()->dispatch(QStringLiteral("edit.transform.path.scale")));
    QVERIFY(pictura::path_transform_active(*f.view));
    QVERIFY(f.tools->setTransformWidth(150.0, false));
    f.tools->commitFreeTransform();
    QVERIFY(anchor(f, 0, 0) != original);
    QCOMPARE(f.view->history_index(), transformBefore + 1);
    window->selectLayerPath(lower);
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(maskPointNear(anchor(f, 0, 0), QPointF(5, 5)));
    window->selectLayerPath(upper);
    QVERIFY(f.view->undo());
    QCOMPARE(anchor(f, 0, 0), original);
}

void PathSelectionOptionsTest::pathOperationsMenu()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_menu"));
    QVERIFY(f.ok());
    f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->set({});
    window->setActiveTool(pictura::ToolId::PathSelection);
    auto* button = window->findChild<QToolButton*>(QStringLiteral("optionsPathOperations"));
    QVERIFY(button && button->menu());
    const QList<QAction*> actions = button->menu()->actions();
    QCOMPARE(actions.size(), 7);
    const QStringList labels = {QStringLiteral("New Layer"), QStringLiteral("Combine Shapes"),
        QStringLiteral("Subtract Front Shape"), QStringLiteral("Intersect Shape Areas"),
        QStringLiteral("Exclude Overlapping Shapes")};
    for (int i = 0; i < labels.size(); ++i) {
        QCOMPARE(actions[i]->text(), labels[i]);
        QVERIFY(actions[i]->isCheckable());
        QVERIFY(!actions[i]->icon().isNull());
        QVERIFY(!actions[i]->toolTip().isEmpty());
    }
    QVERIFY(actions[5]->isSeparator());
    QCOMPARE(actions[6]->text(), QStringLiteral("Merge Shape Components"));
    QCOMPARE(actions[6]->objectName(), QStringLiteral("optionsMergeShapeComponents"));
    QVERIFY(!actions[6]->icon().isNull());
    QVERIFY(actions[0]->isChecked());
    QMetaObject::invokeMethod(button->menu(), "aboutToShow");
    QVERIFY(!actions[6]->isEnabled());
    actions[2]->trigger();
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().pathOperation, 2);
    QVERIFY(actions[2]->isChecked());
    actions[0]->trigger();
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().pathOperation, 0);
    QVERIFY(actions[0]->isChecked());

    rust::Vec<double> paths;
    rectangle(paths, 5, 5, 30, 30);
    rectangle(paths, 20, 20, 45, 45);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {paths.data(), paths.size()}));
    QMetaObject::invokeMethod(button->menu(), "aboutToShow");
    QVERIFY(actions[6]->isEnabled());
}

void PathSelectionOptionsTest::selectedShapeOutlines()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("selected_shape_outlines"));
    QVERIFY(f.ok());
    const QString left = addShape(f, 10, 10, 30, 30);
    const QString right = addShape(f, 60, 55, 85, 80);
    QVERIFY(!left.isEmpty() && !right.isEmpty());
    window->setActiveTool(pictura::ToolId::Move);
    const int history = f.view->history_index();
    selectLayerRows(f, {right, left});
    QCOMPARE(window->layerAnchor(), left);
    QCOMPARE(pictura::paths_active(*f.view), -2);
    const auto spansBothShapes = [](const QRectF& bounds) {
        return maskPointNear(bounds.topLeft(), {10, 10})
            && maskPointNear(bounds.bottomRight(), {85, 80});
    };

    for (const auto tool : {pictura::ToolId::Move, pictura::ToolId::Rectangle}) {
        window->setActiveTool(tool);
        QVERIFY(f.canvas->targetPathVisibleForTest());
        QVERIFY(spansBothShapes(f.canvas->targetPathCurveForTest().boundingRect()));
    }
    const auto targetPath = QString::fromLatin1(pictura::command_ids::ViewShowTargetPath);
    window->setActiveTool(pictura::ToolId::Move);
    QVERIFY(window->registry()->dispatch(targetPath));
    QVERIFY(!f.canvas->targetPathVisibleForTest());
    QVERIFY(window->registry()->dispatch(targetPath));
    QVERIFY(f.canvas->targetPathVisibleForTest());
    QVERIFY(spansBothShapes(f.canvas->targetPathCurveForTest().boundingRect()));

    for (const auto tool : {pictura::ToolId::PathSelection, pictura::ToolId::DirectSelection}) {
        window->setActiveTool(tool);
        const QRectF focused = f.canvas->pathOverlayCurveBoundsForTest();
        const QRectF passive = f.canvas->visiblePassivePathBoundsForTest();
        QVERIFY(maskPointNear(focused.topLeft(), {10, 10}));
        QVERIFY(maskPointNear(focused.bottomRight(), {30, 30}));
        QVERIFY(maskPointNear(passive.topLeft(), {60, 55}));
        QVERIFY(maskPointNear(passive.bottomRight(), {85, 80}));
        QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
        QCOMPARE(window->layerAnchor(), left);
    }
    const QRectF focused = f.canvas->pathOverlayCurveBoundsForTest();
    const QRectF passive = f.canvas->visiblePassivePathBoundsForTest();
    QVERIFY(window->registry()->dispatch(targetPath));
    QVERIFY(f.canvas->visiblePassivePathBoundsForTest().isEmpty());
    QVERIFY(f.canvas->pathOverlayVisibleForTest());
    QCOMPARE(f.canvas->pathOverlayCurveBoundsForTest(), focused);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
    QVERIFY(window->registry()->dispatch(targetPath));
    QCOMPARE(f.canvas->visiblePassivePathBoundsForTest(), passive);

    const auto extras = QString::fromLatin1(pictura::command_ids::ViewExtras);
    QVERIFY(window->registry()->dispatch(extras));
    QVERIFY(!f.canvas->pathOverlayVisibleForTest());
    QVERIFY(f.canvas->visiblePassivePathBoundsForTest().isEmpty());
    QVERIFY(window->registry()->dispatch(extras));
    QVERIFY(f.canvas->pathOverlayVisibleForTest());
    QCOMPARE(f.canvas->visiblePassivePathBoundsForTest(), passive);
    QCOMPARE(f.view->history_index(), history);

    const int saved = pictura::paths_new(*f.view, QStringLiteral("Explicit geometry"));
    QVERIFY(saved >= 0);
    QVERIFY(pictura::paths_set_active(*f.view, saved));
    rust::Vec<double> outline;
    rectangle(outline, 40, 35, 55, 45);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    QCOMPARE(pictura::paths_active(*f.view), saved);
    QCOMPARE(window->selectedLayerPaths().size(), 2);
    QCOMPARE(f.canvas->pathOverlayCurveBoundsForTest(), QRectF(40, 35, 15, 10));
    QVERIFY(f.canvas->visiblePassivePathBoundsForTest().isEmpty());
    window->setActiveTool(pictura::ToolId::Move);
    QVERIFY(f.canvas->targetPathVisibleForTest());
    QCOMPARE(f.canvas->targetPathCurveForTest().boundingRect(), QRectF(40, 35, 15, 10));
}

void PathSelectionOptionsTest::componentPathOperations_data()
{
    QTest::addColumn<int>("operation");
    QTest::addColumn<bool>("shapeLayer");
    QTest::addColumn<bool>("disjoint");
    QTest::addColumn<bool>("allComponents");
    QTest::addColumn<bool>("backFill");
    QTest::addColumn<bool>("overlapFill");
    QTest::addColumn<bool>("frontFill");
    QTest::newRow("combine") << 1 << true << false << false << true << true << true;
    QTest::newRow("combine-three") << 1 << true << false << true << true << true << true;
    QTest::newRow("subtract") << 2 << true << false << false << true << false << false;
    QTest::newRow("intersect") << 3 << true << false << false << false << true << false;
    QTest::newRow("exclude-work-path") << 4 << false << false << false << true << false << true;
    QTest::newRow("empty-intersection") << 3 << true << true << false << false << false << false;
}

void PathSelectionOptionsTest::componentPathOperations()
{
    QFETCH(int, operation);
    QFETCH(bool, shapeLayer);
    QFETCH(bool, disjoint);
    QFETCH(bool, allComponents);
    QFETCH(bool, backFill);
    QFETCH(bool, overlapFill);
    QFETCH(bool, frontFill);
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("component_path_operations"));
    QVERIFY(f.ok());
    f.canvas->setZoom(2.0, f.canvas->rect().center());
    const QString background = f.view->active_layer_path();
    QVERIFY(!addShape(f, 75, 75, 95, 95).isEmpty());
    rust::Vec<double> outline;
    rectangle(outline, 10, 10, 40, 40);
    rectangle(outline, disjoint ? 48 : 25, 10, 65, 40);
    if (allComponents) {
        rectangle(outline, 58, 10, 85, 40);
    }
    if (shapeLayer) {
        QVERIFY(!addShape(f, 10, 10, 40, 40).isEmpty());
        QVERIFY(pictura::shape_replace_active_outline(*f.view, {outline.data(), outline.size()}));
    } else {
        window->selectLayerPath(background);
        QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    }
    window->setActiveTool(pictura::ToolId::PathSelection);
    const int componentCount = allComponents ? 3 : 2;
    QCOMPARE(pictura::path_subpath_count(*f.view), componentCount);
    const auto beforePixel = f.view->sample_argb(15, 25);
    const auto untouched = f.view->sample_argb(85, 85);
    const int before = f.view->history_index();
    if (allComponents) {
        click(f, {15, 25});
        click(f, {48, 25}, Qt::ShiftModifier);
        click(f, {76, 25}, Qt::ShiftModifier);
    } else {
        click(f, {55, 25});
    }
    QCOMPARE(f.tools->pathSelectedComponentCount(), allComponents ? 3 : 1);
    auto* button = window->findChild<QToolButton*>(QStringLiteral("optionsPathOperations"));
    QVERIFY(button && button->menu());
    QMetaObject::invokeMethod(button->menu(), "aboutToShow");
    auto* action = button->menu()->actions().at(operation);
    action->trigger();
    QVERIFY(action->isChecked());
    QVERIFY(f.committedOnce(before, "Path Operation"));

    if (shapeLayer) {
        constexpr quint32 white = 0xffffffffu;
        QVERIFY(beforePixel != white);
        QCOMPARE(f.view->sample_argb(15, 25) != white, backFill);
        QCOMPARE(f.view->sample_argb(30, 25) != white, overlapFill);
        QCOMPARE(f.view->sample_argb(allComponents ? 62 : 55, 25) != white, frontFill);
    } else {
        auto result = pictura::workPathOverlay(*f.view, -2).curve;
        result.setFillRule(Qt::WindingFill);
        QCOMPARE(result.contains({15, 25}), backFill);
        QCOMPARE(result.contains({30, 25}), overlapFill);
        QCOMPARE(result.contains({55, 25}), frontFill);
    }
    QCOMPARE(f.view->sample_argb(85, 85), untouched);
    QVERIFY(f.view->undo());
    QCOMPARE(pictura::path_subpath_count(*f.view), componentCount);
    QCOMPARE(f.view->sample_argb(15, 25), beforePixel);
}

void PathSelectionOptionsTest::selectedShapeLayerOperations_data()
{
    QTest::addColumn<int>("operation");
    QTest::addColumn<bool>("disjoint");
    QTest::addColumn<bool>("backFill");
    QTest::addColumn<bool>("overlapFill");
    QTest::addColumn<bool>("frontFill");
    QTest::newRow("combine") << 1 << false << true << true << true;
    QTest::newRow("subtract-front") << 2 << false << true << false << false;
    QTest::newRow("intersect") << 3 << false << false << true << false;
    QTest::newRow("exclude") << 4 << false << true << false << true;
    QTest::newRow("empty-intersection") << 3 << true << false << false << false;
}

void PathSelectionOptionsTest::selectedShapeLayerOperations()
{
    QFETCH(int, operation);
    QFETCH(bool, disjoint);
    QFETCH(bool, backFill);
    QFETCH(bool, overlapFill);
    QFETCH(bool, frontFill);
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("selected_shape_layer_operations"));
    QVERIFY(f.ok());
    constexpr QRgb backColor = 0xffcc2233u;
    constexpr QRgb frontColor = 0xff2244ccu;
    constexpr QRgb otherColor = 0xff118844u;
    constexpr QRgb white = 0xffffffffu;
    const QString back = addShape(f, 10, 10, 40, 40, false, backColor);
    const QString other = addShape(f, 75, 75, 95, 95, false, otherColor);
    const QString front = addShape(f, disjoint ? 48 : 25, 10, 65, 40, true, frontColor);
    QVERIFY(!back.isEmpty() && !front.isEmpty() && !other.isEmpty());
    window->setActiveTool(pictura::ToolId::PathSelection);
    window->selectLayerPath(front);
    const auto frontStyle = pictura::shape_active_style(*f.view);
    // Pick the top layer first so the last clicked row does not choose styling.
    selectLayerRows(f, {front, back});
    QCOMPARE(f.tools->pathSelectedComponentCount(), 0);
    const int count = f.view->layer_count();
    const int before = f.view->history_index();
    const QByteArray id = QStringLiteral("optionsPathOperations%1").arg(operation).toLatin1();
    auto* action = pathAction(f, "optionsPathOperations", id.constData());
    QVERIFY(action && action->isEnabled());
    action->trigger();

    QVERIFY(f.committedOnce(before, "Path Operation"));
    QCOMPARE(f.view->layer_count(), count - 1);
    const QString result = QString::number(front.toInt() - 1);
    const auto verifyResult = [&]() {
        QCOMPARE(window->selectedLayerPaths(), QStringList{result});
        QVERIFY(pictura::shape_is_shape(*f.view, result));
        QCOMPARE(pictura::shape_active_style(*f.view), frontStyle);
        QCOMPARE(f.view->sample_argb(15, 25), backFill ? frontColor : white);
        QCOMPARE(f.view->sample_argb(32, 25), overlapFill ? frontColor : white);
        QCOMPARE(f.view->sample_argb(55, 25), frontFill ? frontColor : white);
        QCOMPARE(f.view->sample_argb(85, 85), otherColor);
    };
    verifyResult();
    QVERIFY(f.view->undo());
    QCOMPARE(window->selectedLayerPaths().size(), 2);
    QVERIFY(window->selectedLayerPaths().contains(front));
    QVERIFY(window->selectedLayerPaths().contains(back));
    QCOMPARE(f.view->layer_count(), count);
    QCOMPARE(f.view->sample_argb(15, 25), backColor);
    QCOMPARE(f.view->sample_argb(55, 25), frontColor);
    QCOMPARE(f.view->sample_argb(85, 85), otherColor);
    QVERIFY(f.view->redo());
    QCOMPARE(f.view->layer_count(), count - 1);
    verifyResult();
}

void PathSelectionOptionsTest::ineligibleShapeLayerOperations_data()
{
    QTest::addColumn<bool>("locked");
    QTest::newRow("raster") << false;
    QTest::newRow("locked-shape") << true;
}

void PathSelectionOptionsTest::ineligibleShapeLayerOperations()
{
    QFETCH(bool, locked);
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("ineligible_shape_layer_operations"));
    QVERIFY(f.ok());
    QString other = f.view->active_layer_path();
    if (locked) {
        other = addShape(f, 10, 10, 40, 40);
        QVERIFY(!other.isEmpty());
        QVERIFY(f.view->set_layers_lock({other}, QStringLiteral("position"), true) > 0);
    }
    const QString shape = addShape(f, 25, 10, 65, 40);
    QVERIFY(!shape.isEmpty());
    window->setActiveTool(pictura::ToolId::PathSelection);
    selectLayerRows(f, {shape, other});
    const int before = f.view->history_index();
    const int count = f.view->layer_count();
    const QRgb sample = f.view->sample_argb(50, 25);
    for (int i = 1; i <= 4; ++i) {
        const QByteArray id = QStringLiteral("optionsPathOperations%1").arg(i).toLatin1();
        auto* action = pathAction(f, "optionsPathOperations", id.constData());
        QVERIFY(action && !action->isEnabled());
    }
    QCOMPARE(f.view->history_index(), before);
    QCOMPARE(f.view->layer_count(), count);
    QCOMPARE(f.view->sample_argb(50, 25), sample);
}

void PathSelectionOptionsTest::explicitPathKeepsShapeLayers()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("explicit_path_keeps_shape_layers"));
    QVERIFY(f.ok());
    const QString back = addShape(f, 70, 65, 90, 85);
    const QString front = addShape(f, 75, 75, 95, 95);
    QVERIFY(!back.isEmpty() && !front.isEmpty());
    selectLayerRows(f, {front, back});
    rust::Vec<double> outline;
    rectangle(outline, 10, 10, 40, 40);
    rectangle(outline, 25, 10, 65, 40);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    window->setActiveTool(pictura::ToolId::PathSelection);
    QCOMPARE(pictura::paths_active(*f.view), -1);
    f.canvas->setZoom(2.0, f.canvas->rect().center());
    click(f, {55, 25});
    QCOMPARE(f.tools->pathSelectedComponentCount(), 1);
    const int count = f.view->layer_count();
    const int before = f.view->history_index();
    auto* action = pathAction(f, "optionsPathOperations", "optionsPathOperations2");
    QVERIFY(action && action->isEnabled());
    action->trigger();
    QVERIFY(f.committedOnce(before, "Path Operation"));
    QCOMPARE(f.view->layer_count(), count);
    QCOMPARE(window->selectedLayerPaths().size(), 2);
    QCOMPARE(pictura::paths_active(*f.view), -1);
    const auto result = pictura::workPathOverlay(*f.view, -2).curve;
    QVERIFY(result.contains({15, 25}));
    QVERIFY(!result.contains({32, 25}));
    QVERIFY(!result.contains({55, 25}));
}

void PathSelectionOptionsTest::arrangementAndDisplay()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_arrange"));
    QVERIFY(f.ok());
    const QString shape = addShape(f, 5, 5, 20, 20);
    window->selectLayerPath(shape);
    rust::Vec<double> paths;
    rectangle(paths, 5, 10, 15, 20);
    rectangle(paths, 30, 30, 40, 40);
    rectangle(paths, 75, 50, 85, 60);
    QVERIFY(pictura::shape_replace_active_outline(*f.view, {paths.data(), paths.size()}));
    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {10, 15});
    click(f, {35, 35}, Qt::ShiftModifier);
    click(f, {80, 55}, Qt::ShiftModifier);
    QCOMPARE(f.canvas->pathOverlaySelectedAnchorCountForTest(), 12);
    int before = f.view->history_index();
    auto* distribute = pathAction(f, "optionsPathArrangement", "optionsPathArrange6");
    QVERIFY(distribute && distribute->isEnabled());
    distribute->trigger();
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(40, 30)));
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(f.view->undo());
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(30, 30)));
    QVERIFY(f.view->redo());
    click(f, {10, 15});
    click(f, {45, 35}, Qt::ShiftModifier);
    click(f, {80, 55}, Qt::ShiftModifier);
    before = f.view->history_index();
    auto* align = pathAction(f, "optionsPathArrangement", "optionsPathArrange3");
    QVERIFY(align && align->isEnabled());
    align->trigger();
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(40, 10)));
    QVERIFY(maskPointNear(anchor(f, 2, 0), QPointF(75, 10)));
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(f.view->undo());
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(40, 30)));
    auto* box = pathAction(f, "optionsPathDisplay", "optionsPathShowBoundingBox");
    QVERIFY(box && box->isCheckable());
    before = f.view->history_index();
    box->setChecked(!box->isChecked());
    QCOMPARE(f.view->history_index(), before);
}

void PathSelectionOptionsTest::layerEligibility()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_eligible"));
    QVERIFY(f.ok());
    const QString lower = addShape(f, 10, 10, 60, 60);
    const QString upper = addShape(f, 20, 20, 70, 70);
    QVERIFY(!lower.isEmpty() && !upper.isEmpty());
    window->setActiveTool(pictura::ToolId::PathSelection);
    auto* scope = window->findChild<QComboBox*>(QStringLiteral("optionsPathScope"));
    QVERIFY(scope);
    scope->setCurrentIndex(1);
    f.view->set_layers_visible({upper}, false);
    window->selectLayerPath(lower);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), lower);
    f.view->set_layers_visible({upper}, true);
    f.view->set_layers_lock({upper}, QStringLiteral("position"), true);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), lower);
    f.view->set_layers_lock({upper}, QStringLiteral("position"), false);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), upper);

    const QString inner = f.view->group_layers({upper});
    QVERIFY(!inner.isEmpty());
    const QString outer = f.view->group_layers({inner});
    QVERIFY(!outer.isEmpty());
    const QString nestedGroup = outer + QStringLiteral("/0");
    const QString nestedShape = nestedGroup + QStringLiteral("/0");
    window->selectLayerPath(lower);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), nestedShape);
    f.view->set_layers_visible({outer}, false);
    window->selectLayerPath(lower);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), lower);
    f.view->set_layers_visible({outer}, true);
    f.view->set_layers_visible({nestedGroup}, false);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), lower);
    f.view->set_layers_visible({nestedGroup}, true);
    click(f, {35, 35});
    QCOMPARE(window->layerAnchor(), nestedShape);

    const QString raster = f.view->add_solid_fill(0xff2244aau);
    QVERIFY(!raster.isEmpty());
    pictura::layer_mask_delete_path(*f.view, raster);
    QVERIFY(f.view->rasterize_fill_content(raster));
    window->selectLayerPath(raster);
    QVERIFY(pictura::vector_mask_add(*f.view, QStringLiteral("reveal-all")));
    auto* panel = window->findChild<pictura::PathsPanel*>(QStringLiteral("pathsPanel"));
    QVERIFY(panel);
    panel->refresh();
    auto* list = panel->listForTest();
    QVERIFY(list);
    bool selected = false;
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i)->data(Qt::UserRole).toInt() == -4) {
            list->setCurrentRow(i);
            selected = true;
            break;
        }
    }
    QVERIFY(selected);
    QCOMPARE(pictura::paths_active(*f.view), -4);
    window->setActiveTool(pictura::ToolId::DirectSelection);
    const QPointF maskAnchor = anchor(f, 0, 0);
    const int maskHistory = f.view->history_index();
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget(maskAnchor).toPoint());
    QTest::mouseMove(f.canvas, f.canvas->imageToWidget(maskAnchor + QPointF(10, 10)).toPoint());
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget(maskAnchor + QPointF(10, 10)).toPoint());
    QVERIFY(maskPointNear(anchor(f, 0, 0), maskAnchor + QPointF(10, 10)));
    QCOMPARE(f.view->history_index(), maskHistory + 1);
    QVERIFY(f.view->undo());
    QCOMPARE(anchor(f, 0, 0), maskAnchor);
}

void PathSelectionOptionsTest::shapeControls()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_shape"));
    QVERIFY(f.ok());
    const QString shape = addShape(f, 10, 10, 50, 30, true);
    QVERIFY(!shape.isEmpty());
    window->selectLayerPath(shape);
    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {25, 20});
    pictura::NumericField* width = nullptr;
    pictura::NumericField* height = nullptr;
    QToolButton* link = nullptr;
    for (auto* w : window->findChildren<pictura::NumericField*>(QStringLiteral("optionsShapeWidth")))
        if (w->isVisible()) width = w;
    for (auto* h : window->findChildren<pictura::NumericField*>(QStringLiteral("optionsShapeHeight")))
        if (h->isVisible()) height = h;
    for (auto* b : window->findChildren<QToolButton*>(QStringLiteral("optionsShapeLinkSize")))
        if (b->isVisible()) link = b;
    QVERIFY(width && height && link && width->isEnabled() && height->isEnabled());
    QToolButton* fill = nullptr;
    for (auto* b : window->findChildren<QToolButton*>(QStringLiteral("optionsShapeFill")))
        if (b->isVisible()) fill = b;
    QVERIFY(fill && fill->menu());
    auto* noFill = fill->menu()->findChild<QAction*>(QStringLiteral("optionsShapeFillNone"));
    QVERIFY(noFill);
    const QRgb filled = f.view->sample_argb(25, 20);
    const int fillBefore = f.view->history_index();
    noFill->trigger();
    QCOMPARE(f.view->history_index(), fillBefore + 1);
    QVERIFY(f.view->sample_argb(25, 20) != filled);
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->sample_argb(25, 20), filled);
    QToolButton* stroke = nullptr;
    for (auto* b : window->findChildren<QToolButton*>(QStringLiteral("optionsShapeStroke")))
        if (b->isVisible()) stroke = b;
    QVERIFY(stroke && stroke->menu());
    auto* noStroke = stroke->menu()->findChild<QAction*>(QStringLiteral("optionsShapeStrokeNone"));
    QVERIFY(noStroke);
    const auto style = pictura::shape_active_style(*f.view);
    const int strokeBefore = f.view->history_index();
    noStroke->trigger();
    QCOMPARE(f.view->history_index(), strokeBefore + 1);
    QVERIFY(pictura::shape_active_style(*f.view) != style);
    QVERIFY(f.view->undo());
    QCOMPARE(pictura::shape_active_style(*f.view), style);
    QCOMPARE(width->value(), 40.0);
    QCOMPARE(height->value(), 20.0);
    link->setChecked(true);
    const int before = f.view->history_index();
    emit width->valueCommitted(60.0);
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(width->value(), 60.0);
    QCOMPARE(height->value(), 30.0);
    QVERIFY(f.view->undo());
    QCOMPARE(width->value(), 40.0);
    QCOMPARE(height->value(), 20.0);
    auto* paths = window->findChild<pictura::PathsPanel*>(QStringLiteral("pathsPanel"));
    QVERIFY(paths);
    const int empty = pictura::paths_new(*f.view, QStringLiteral("Geometry"));
    QVERIFY(empty >= 0);
    paths->refresh();
    auto* list = paths->listForTest();
    QVERIFY(list);
    bool selected = false;
    for (int i = 0; i < list->count(); ++i) {
        if (list->item(i)->data(Qt::UserRole).toInt() == empty) {
            list->setCurrentRow(i);
            selected = true;
            break;
        }
    }
    QVERIFY(selected);
    QVERIFY(!pictura::path_target_is_layer(*f.view));
    QVERIFY(!width->isEnabled());
    QVERIFY(!height->isEnabled());
}

void PathSelectionOptionsTest::targetChangeCancelsGestureAndTransform()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_cancel"));
    QVERIFY(f.ok());
    const QString first = addShape(f, 10, 10, 40, 40);
    const QString second = addShape(f, 60, 60, 90, 90);
    QVERIFY(!first.isEmpty() && !second.isEmpty());
    window->selectLayerPath(first);
    window->setActiveTool(pictura::ToolId::PathSelection);
    QVERIFY2(pictura::path_target_is_live_shape(*f.view), "initial rectangle must be live");
    click(f, {25, 25});
    const QPointF before = anchor(f, 0, 0);
    const int history = f.view->history_index();
    const QPoint start = f.canvas->imageToWidget({25, 25}).toPoint();
    const QPoint end = f.canvas->imageToWidget({30, 30}).toPoint();
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(f.canvas, end);
    window->selectLayerPath(second);
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier, end);
    QCOMPARE(f.view->history_index(), history);
    window->selectLayerPath(first);
    QCOMPARE(anchor(f, 0, 0), before);
    QVERIFY2(pictura::path_target_is_live_shape(*f.view), "gesture cancellation lost live metadata");

    click(f, {25, 25});
    QVERIFY(window->registry()->dispatch(QStringLiteral("edit.transform.path.scale")));
    QVERIFY(pictura::path_transform_active(*f.view));
    QVERIFY(f.tools->setTransformWidth(150.0, false));
    window->selectLayerPath(second);
    QVERIFY(!pictura::path_transform_active(*f.view));
    QCOMPARE(f.view->history_index(), history);
    window->selectLayerPath(first);
    QCOMPARE(anchor(f, 0, 0), before);
    QVERIFY2(pictura::path_target_is_live_shape(*f.view), "transform cancellation lost live metadata");
}

void PathSelectionOptionsTest::liveShapeRetarget()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_live_retarget"));
    QVERIFY(f.ok());
    const QString first = addShape(f, 10, 10, 40, 40);
    const QString second = addShape(f, 60, 60, 90, 90);
    QVERIFY(!first.isEmpty() && !second.isEmpty());
    window->selectLayerPath(first);
    window->setActiveTool(pictura::ToolId::DirectSelection);
    QVERIFY2(pictura::path_target_is_live_shape(*f.view), "fresh rectangle must be live");
    const QPointF before = anchor(f, 0, 0);
    const int history = f.view->history_index();
    int prompts = 0;
    QTimer timer;
    timer.setInterval(5);
    connect(&timer, &QTimer::timeout, window.get(), [&]() {
        auto* dialog = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QStringLiteral("liveShapeToPathPrompt")) return;
        timer.stop();
        ++prompts;
        window->selectLayerPath(second);
        dialog->done(QMessageBox::Yes);
    });
    timer.start();
    const QPoint corner = f.canvas->imageToWidget(before).toPoint();
    const QPoint movedCorner = f.canvas->imageToWidget(before + QPointF(5, 5)).toPoint();
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier, corner);
    QTest::mouseMove(f.canvas, movedCorner);
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier, movedCorner);
    timer.stop();
    QCOMPARE(prompts, 1);
    QCOMPARE(window->layerAnchor(), second);
    QCOMPARE(f.view->history_index(), history);
    QVERIFY(pictura::path_target_is_live_shape(*f.view));
    window->selectLayerPath(first);
    QVERIFY(pictura::path_target_is_live_shape(*f.view));
    QCOMPARE(anchor(f, 0, 0), before);
}

void PathSelectionOptionsTest::curvedEdgeSnap()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_curve_snap"));
    QVERIFY(f.ok());
    const QString shape = addShape(f, 10, 10, 50, 50);
    window->selectLayerPath(shape);
    rust::Vec<double> outline;
    outline.push_back(std::numeric_limits<double>::quiet_NaN());
    for (double n : {1.0, 0.0, 0.0, 0.0, 0.0}) outline.push_back(n);
    for (double n : {10.4, 10.4, 5.4, 14.4, 10.4, 10.4,
                     50.4, 10.4, 50.4, 10.4, 55.4, 14.4,
                     50.4, 50.4, 50.4, 50.4, 50.4, 50.4,
                     10.4, 50.4, 10.4, 50.4, 10.4, 50.4}) outline.push_back(n);
    QVERIFY(pictura::shape_replace_active_outline(*f.view, {outline.data(), outline.size()}));
    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {30, 25});
    const auto first = pictura::path_point(*f.view, 0, 0);
    const auto second = pictura::path_point(*f.view, 0, 1);
    QVERIFY(first.size() == 9 && second.size() == 9);
    const int before = f.view->history_index();
    auto* snap = pathAction(f, "optionsPathArrangement", "optionsPathAlignEdges");
    QVERIFY(snap && snap->isEnabled());
    snap->trigger();
    QCOMPARE(f.view->history_index(), before + 1);
    const auto snappedFirst = pictura::path_point(*f.view, 0, 0);
    const auto snappedSecond = pictura::path_point(*f.view, 0, 1);
    for (const auto* pair : {&first, &second}) {
        const auto& after = pair == &first ? snappedFirst : snappedSecond;
        const double dx = after[0] - (*pair)[0];
        const double dy = after[1] - (*pair)[1];
        QVERIFY(std::abs(dy + 0.4) <= kMaskTolerance);
        for (int handle : {3, 6}) {
            QVERIFY(std::abs((after[handle] - (*pair)[handle]) - dx) <= kMaskTolerance);
            QVERIFY(std::abs((after[handle + 1] - (*pair)[handle + 1]) - dy) <= kMaskTolerance);
        }
    }
    snap->trigger();
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(f.view->undo());
    const auto restoredFirst = pictura::path_point(*f.view, 0, 0);
    const auto restoredSecond = pictura::path_point(*f.view, 0, 1);
    for (size_t i = 0; i < first.size(); ++i) {
        QCOMPARE(restoredFirst[i], first[i]);
        QCOMPARE(restoredSecond[i], second[i]);
    }
}

void PathSelectionOptionsTest::edgeSnapAndConstrainedDrag()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("path_options_constrain"));
    QVERIFY(f.ok());
    const QString shape = addShape(f, 10.4, 10.4, 50.4, 50.4);
    QVERIFY(!shape.isEmpty());
    window->selectLayerPath(shape);
    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {30, 30});
    const QPointF fractional = anchor(f, 0, 0);
    const int snapBefore = f.view->history_index();
    auto* snap = pathAction(f, "optionsPathArrangement", "optionsPathAlignEdges");
    QVERIFY(snap && snap->isEnabled());
    snap->trigger();
    QVERIFY(maskPointNear(anchor(f, 0, 0), QPointF(10, 10)));
    QCOMPARE(f.view->history_index(), snapBefore + 1);
    snap->trigger();
    QCOMPARE(f.view->history_index(), snapBefore + 1);
    QVERIFY(f.view->undo());
    QCOMPARE(anchor(f, 0, 0), fractional);
    QVERIFY(f.view->redo());
    if (pictura::path_target_is_live_shape(*f.view)) {
        QVERIFY(pictura::path_convert_live_shape(*f.view));
    }
    auto* first = window->findChild<QCheckBox*>(QStringLiteral("optionsPathConstrainDragging"));
    QVERIFY(first);
    QVERIFY(!first->isChecked());
    first->setChecked(true);
    window->setActiveTool(pictura::ToolId::DirectSelection);
    auto boxes = window->findChildren<QCheckBox*>(QStringLiteral("optionsPathConstrainDragging"));
    QCheckBox* direct = nullptr;
    for (auto* box : boxes) if (box->isVisible()) direct = box;
    QVERIFY(direct && direct->isChecked());
    const int before = f.view->history_index();
    click(f, {30, 10});
    const QPointF left = anchor(f, 0, 0);
    const QPointF right = anchor(f, 0, 1);
    const QPointF otherA = anchor(f, 0, 2);
    const QPointF otherB = anchor(f, 0, 3);
    const auto firstPoint = pictura::path_point(*f.view, 0, 0);
    const auto secondPoint = pictura::path_point(*f.view, 0, 1);
    QVERIFY(firstPoint.size() == 9 && secondPoint.size() == 9);
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget({30, 10}).toPoint());
    QTest::mouseMove(f.canvas, f.canvas->imageToWidget({30, 16}).toPoint());
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget({30, 16}).toPoint());
    QCOMPARE(anchor(f, 0, 0), left);
    QCOMPARE(anchor(f, 0, 1), right);
    QCOMPARE(anchor(f, 0, 2), otherA);
    QCOMPARE(anchor(f, 0, 3), otherB);
    const auto constrainedFirst = pictura::path_point(*f.view, 0, 0);
    const auto constrainedSecond = pictura::path_point(*f.view, 0, 1);
    QVERIFY(constrainedFirst[7] != firstPoint[7]);
    QVERIFY(constrainedSecond[4] != secondPoint[4]);
    QCOMPARE(constrainedFirst[3], firstPoint[3]);
    QCOMPARE(constrainedFirst[4], firstPoint[4]);
    QCOMPARE(constrainedSecond[6], secondPoint[6]);
    QCOMPARE(constrainedSecond[7], secondPoint[7]);
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(f.view->undo());
    if (pictura::path_target_is_live_shape(*f.view)) {
        QVERIFY(pictura::path_convert_live_shape(*f.view));
    }
    direct->setChecked(false);
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget({30, 10}).toPoint());
    QTest::mouseMove(f.canvas, f.canvas->imageToWidget({30, 16}).toPoint());
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget({30, 16}).toPoint());
    const QPointF delta = anchor(f, 0, 0) - left;
    QVERIFY(!delta.isNull());
    QVERIFY(maskPointNear(anchor(f, 0, 1) - right, delta));
    QCOMPARE(anchor(f, 0, 2), otherA);
    QCOMPARE(anchor(f, 0, 3), otherB);
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(f.view->undo());
    QCOMPARE(anchor(f, 0, 0), left);
    QCOMPARE(anchor(f, 0, 1), right);
    window->setActiveTool(pictura::ToolId::PathSelection);
    QVERIFY(!first->isChecked());
}

PICTURA_QT_TEST_MAIN(PathSelectionOptionsTest)
#include "tst_path_selection_options.moc"
