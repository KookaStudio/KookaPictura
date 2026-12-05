#include <QtTest/QtTest>

#include "api/layers_bridge.h"
#include "commands.h"
#include "api/transform_bridge.h"
#include "panels/layers_panel.h"
#include "panels/numeric_field.h"
#include "panels/paths_panel.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"

#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QMenu>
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

QString addShape(Fixture& f, double left, double top, double right, double bottom, bool stroke = false)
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
    return pictura::shape_add_layer(*f.view, spec, 0xffcc2233u);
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
    void selectedShapeOverlays();
    void pathsRowRouting();
    void pathOperationMenu();
    void changeAndArrangeOperations();
    void openLineHitPrecedence();
    void shapeControls();
    void focusedLayerCommands();
    void arrangementAndDisplay();
    void spacingAndStacking();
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
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 8);
    click(f, {15, 15});
    QCOMPARE(window->layerAnchor(), lower);
    QCOMPARE(window->selectedLayerPaths(), QStringList{lower});
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
}

void PathSelectionOptionsTest::selectedShapeOverlays()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("multiple_shape_overlays"));
    QVERIFY(f.ok());
    const QString lower = addShape(f, 10, 10, 35, 35);
    const QString upper = addShape(f, 60, 60, 85, 85);
    QVERIFY(!lower.isEmpty() && !upper.isEmpty());
    auto* layers = window->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers);
    window->selectLayerPath(lower);
    window->setActiveTool(pictura::ToolId::Rectangle);
    const int history = f.view->history_index();
    layers->selectPaths({lower, upper}, lower);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 8);
    QVERIFY(f.canvas->pathOverlayCurveBoundsForTest().contains(QPointF(84, 84)));
    layers->selectPaths({lower}, lower);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
    QCOMPARE(f.view->history_index(), history);

    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {22, 22});
    layers->selectPaths({lower, upper}, lower);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 8);
    QCOMPARE(f.canvas->pathOverlaySelectedAnchorCountForTest(), 4);
    QVERIFY(f.canvas->pathOverlayCurveBoundsForTest().contains(QPointF(84, 84)));
    QCOMPARE(window->layerAnchor(), lower);

    window->setActiveTool(pictura::ToolId::DirectSelection);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 8);
    QCOMPARE(f.canvas->pathOverlaySelectedAnchorCountForTest(), 0);
    layers->selectPaths({lower}, lower);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
    QVERIFY(!f.canvas->pathOverlayCurveBoundsForTest().contains(QPointF(84, 84)));
    QCOMPARE(f.view->history_index(), history);

    layers->selectPaths({lower, upper}, lower);
    f.view->set_layers_visible({upper}, false);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
    f.view->set_layers_visible({upper}, true);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 8);
    f.view->set_layers_lock({upper}, QStringLiteral("position"), true);
    QCOMPARE(f.canvas->pathOverlayAnchorCountForTest(), 4);
}

void PathSelectionOptionsTest::pathOperationMenu()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->setActiveTool(pictura::ToolId::PathSelection);
    auto* button = window->findChild<QToolButton*>(QStringLiteral("optionsPathOperations"));
    QVERIFY(button && button->menu());
    QVERIFY(!button->icon().isNull());
    const auto actions = button->menu()->actions();
    const QStringList labels{QStringLiteral("New Layer"), QStringLiteral("Combine Shapes"),
        QStringLiteral("Subtract Front Shape"), QStringLiteral("Intersect Shape Areas"),
        QStringLiteral("Exclude Overlapping Shapes")};
    QCOMPARE(actions.size(), 7);
    for (qsizetype i = 0; i < labels.size(); ++i) {
        QCOMPARE(actions[i]->text(), labels[i]);
        QVERIFY(!actions[i]->icon().isNull());
        QVERIFY(!actions[i]->isEnabled());
    }
    QVERIFY(actions[5]->isSeparator());
    auto* merge = actions[6];
    QCOMPARE(merge->text(), QStringLiteral("Merge Shape Components"));
    QVERIFY(!merge->icon().isNull());
    QVERIFY(QMetaObject::invokeMethod(button->menu(), "aboutToShow"));
    QVERIFY(!merge->isEnabled());
}

void PathSelectionOptionsTest::changeAndArrangeOperations()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    Fixture f(*window, seed(), QStringLiteral("change_arrange_path_operations"));
    QVERIFY(f.ok());
    QVERIFY(!addShape(f, 5, 5, 40, 40).isEmpty());
    pictura::ShapeSpec spec{};
    spec.boxed = true;
    spec.path_operation = 1;
    spec.x0 = 25; spec.y0 = 15; spec.x1 = 65; spec.y1 = 85;
    QVERIFY(pictura::shape_append_active_path(*f.view, spec));
    spec.x0 = 50; spec.y0 = 5; spec.x1 = 88; spec.y1 = 40;
    QVERIFY(pictura::shape_append_active_path(*f.view, spec));
    window->setActiveTool(pictura::ToolId::PathSelection);
    QCOMPARE(pictura::path_subpath_count(*f.view), 3);
    const QPointF middleEdge(45, 85);
    QCOMPARE(pictura::path_selection_hit(*f.view, middleEdge.x(), middleEdge.y(),
                                        8.0 / f.canvas->zoom()), 1);
    f.drag({middleEdge});
    QCOMPARE(f.tools->pathSelectedComponentCount(), 1);
    auto* subtract = pathAction(f, "optionsPathOperations", "optionsPathOperation2");
    QVERIFY(subtract && subtract->isEnabled());
    QCOMPARE(f.view->sample_argb(30, 25), 0xffcc2233u);

    const int beforeOperation = f.view->history_index();
    subtract->trigger();
    QVERIFY(f.committedOnce(beforeOperation, "Path Operation"));
    QCOMPARE(pictura::path_component_operation(*f.view, 0), 1);
    QCOMPARE(pictura::path_component_operation(*f.view, 1), 2);
    QCOMPARE(pictura::path_component_operation(*f.view, 2), 1);
    QCOMPARE(f.view->sample_argb(30, 25), 0xffffffffu);
    QCOMPARE(f.view->sample_argb(55, 25), 0xffcc2233u);

    const int beforeStacking = f.view->history_index();
    QVERIFY(f.tools->arrangeSelectedPathComponents(12));
    QVERIFY(f.committedOnce(beforeStacking, "Reorder Path Components"));
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(50, 5)));
    QVERIFY(maskPointNear(anchor(f, 2, 0), QPointF(25, 15)));
    QCOMPARE(pictura::path_component_operation(*f.view, 2), 2);
    QCOMPARE(f.view->sample_argb(55, 25), 0xffffffffu);

    QVERIFY(f.view->undo());
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(25, 15)));
    QCOMPARE(pictura::path_component_operation(*f.view, 1), 2);
    QCOMPARE(f.view->sample_argb(55, 25), 0xffcc2233u);
    QVERIFY(f.view->undo());
    QCOMPARE(pictura::path_component_operation(*f.view, 1), 1);
    QCOMPARE(f.view->sample_argb(30, 25), 0xffcc2233u);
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
    auto* layers = window->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers);
    layers->selectPaths({lower, upper}, lower);
    QCOMPARE(window->layerAnchor(), lower);
    QCOMPARE(window->selectedLayerPaths().size(), 2);
    QCOMPARE(pictura::paths_active(*f.view), saved);
    QVERIFY(!pictura::path_target_is_layer(*f.view));
    QVERIFY(f.canvas->pathOverlayCurveBoundsForTest().contains(QPointF(25, 25)));
    QVERIFY(!f.canvas->pathOverlayCurveBoundsForTest().contains(QPointF(70, 70)));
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

void PathSelectionOptionsTest::spacingAndStacking()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("component_spacing_stacking"));
    QVERIFY(f.ok());
    const QString shape = addShape(f, 5, 10, 15, 20);
    QVERIFY(!shape.isEmpty());
    window->selectLayerPath(shape);
    rust::Vec<double> paths;
    rectangle(paths, 5, 10, 15, 20);
    rectangle(paths, 25, 30, 45, 40);
    rectangle(paths, 75, 50, 85, 60);
    QVERIFY(pictura::shape_replace_active_outline(*f.view, {paths.data(), paths.size()}));
    window->setActiveTool(pictura::ToolId::PathSelection);
    click(f, {10, 15});
    click(f, {35, 35}, Qt::ShiftModifier);
    click(f, {80, 55}, Qt::ShiftModifier);
    auto* spacing = pathAction(f, "optionsPathArrangement", "optionsPathArrange16");
    QVERIFY(spacing && spacing->isEnabled());
    int before = f.view->history_index();
    spacing->trigger();
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(35, 30)));
    QVERIFY(f.view->undo());
    QVERIFY(maskPointNear(anchor(f, 1, 0), QPointF(25, 30)));

    click(f, {10, 15});
    auto* front = pathAction(f, "optionsPathStack", "optionsPathStack0");
    QVERIFY(front && front->isEnabled());
    before = f.view->history_index();
    front->trigger();
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(maskPointNear(anchor(f, 2, 0), QPointF(5, 10)));
    QVERIFY(f.view->undo());
    QVERIFY(maskPointNear(anchor(f, 0, 0), QPointF(5, 10)));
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
