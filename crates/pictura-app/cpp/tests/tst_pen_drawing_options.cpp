#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_bridge.h"
#include "commands.h"
#include "color_picker_dialog.h"
#include "panels/numeric_field.h"
#include "panels/paths_panel.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>

#include <cmath>
#include <limits>

namespace {
using paint_fixture::Fixture;

template <typename T>
T* visible(pictura::PicturaMainWindow& window, const char* name)
{
    for (auto* object : window.findChildren<T*>(QString::fromLatin1(name))) {
        if (object->isVisible()) return object;
    }
    return nullptr;
}

QImage seed()
{
    QImage image(128, 128, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

void click(Fixture& f, QPointF pos, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QTest::mouseClick(f.canvas, Qt::LeftButton, mods,
                      f.canvas->imageToWidget(pos).toPoint());
}

void move(Fixture& f, QPointF pos)
{
    QTest::mouseMove(f.canvas, f.canvas->imageToWidget(pos).toPoint());
}

void drawSquare(Fixture& f)
{
    for (const QPointF p : {QPointF(16, 16), QPointF(64, 16), QPointF(64, 64),
                            QPointF(16, 64), QPointF(16, 16)}) click(f, p);
}

void freeformLoop(Fixture& f)
{
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget({16, 16}).toPoint());
    for (int i = 0; i <= 48; i += 4) move(f, {16.0 + i, 16});
    for (int i = 0; i <= 48; i += 4) move(f, {64, 16.0 + i});
    for (int i = 0; i <= 48; i += 4) move(f, {64.0 - i, 64});
    for (int i = 0; i <= 48; i += 4) move(f, {16, 64.0 - i});
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget({16, 16}).toPoint());
}

void magneticLoop(Fixture& f, QPointF origin)
{
    click(f, origin);
    click(f, origin + QPointF(48, 0), Qt::AltModifier);
    click(f, origin + QPointF(48, 48), Qt::AltModifier);
    click(f, origin + QPointF(0, 48), Qt::AltModifier);
    click(f, origin, Qt::AltModifier);
    click(f, origin, Qt::AltModifier);
}

QAction* menuAction(pictura::PicturaMainWindow& window, const char* buttonName,
                    const char* actionName)
{
    auto* button = visible<QToolButton>(window, buttonName);
    if (!button || !button->menu()) return nullptr;
    QMetaObject::invokeMethod(button->menu(), "aboutToShow");
    return button->menu()->findChild<QAction*>(QString::fromLatin1(actionName));
}

bool chooseSolid(pictura::PicturaMainWindow& window, const char* button, const char* action,
                 const QColor& color)
{
    QAction* solid = menuAction(window, button, action);
    if (!solid || !solid->isEnabled()) return false;
    bool picked = false;
    const auto belongsToWindow = [&window](QWidget* widget) {
        for (QWidget* parent = widget; parent; parent = parent->parentWidget()) {
            if (parent == &window) return true;
        }
        return false;
    };
    QTimer timer;
    QElapsedTimer elapsed;
    timer.setInterval(5);
    QObject::connect(&timer, &QTimer::timeout, &window, [&]() {
        for (auto* widget : QApplication::allWidgets()) {
            auto* dialog = qobject_cast<pictura::ColorPickerDialog*>(widget);
            if (!dialog || !dialog->isVisible() || !belongsToWindow(dialog)) continue;
            auto* picker = dialog->findChild<pictura::ColorPicker*>();
            if (!picker) { timer.stop(); dialog->reject(); return; }
            picker->setColor(color);
            picked = true;
            timer.stop();
            dialog->accept();
            return;
        }
        if (elapsed.elapsed() >= 5000) {
            timer.stop();
            for (auto* widget : QApplication::allWidgets()) {
                auto* dialog = qobject_cast<QDialog*>(widget);
                if (dialog && dialog->isVisible() && belongsToWindow(dialog)) dialog->reject();
            }
        }
    });
    pictura::ColorPickerDialog::setPickerPreference(0);
    elapsed.start();
    timer.start();
    solid->trigger();
    timer.stop();
    return picked;
}

constexpr QRgb kShapeRed = 0xffff0000u;

void setSolidShapeFill(Fixture& f)
{
    auto* group = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
    pictura::ShapeOptions options = group->get();
    options.fillEnabled = true;
    options.fillKind = 1;
    options.fillColor = QColor::fromRgba(kShapeRed);
    options.strokeEnabled = false;
    group->set(options);
}

void rectangle(rust::Vec<double>& paths, double x, double y,
               double width = 32, double height = 32)
{
    paths.push_back(std::numeric_limits<double>::quiet_NaN());
    for (double n : {1.0, 0.0, 0.0, 0.0, 0.0}) paths.push_back(n);
    for (QPointF p : {QPointF(x, y), QPointF(x + width, y),
                      QPointF(x + width, y + height), QPointF(x, y + height)}) {
        for (double n : {p.x(), p.y(), p.x(), p.y(), p.x(), p.y()}) paths.push_back(n);
    }
}

bool samePath(const rust::Vec<double>& a, const rust::Vec<double>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i] && !(std::isnan(a[i]) && std::isnan(b[i]))) return false;
    }
    return true;
}

bool selectPathRow(Fixture& f, int target)
{
    auto* panel = f.frame.findChild<pictura::PathsPanel*>(QStringLiteral("pathsPanel"));
    if (!panel) return false;
    panel->refresh();
    auto* list = panel->listForTest();
    if (!list) return false;
    for (int row = 0; row < list->count(); ++row) {
        if (list->item(row)->data(Qt::UserRole).toInt() == target) {
            list->setCurrentRow(row);
            return true;
        }
    }
    return false;
}
} // namespace

class PenDrawingOptionsTest : public QObject {
    Q_OBJECT
private slots:
    void penShapeAppearanceOptions();
    void freeformShapeAppearanceOptions();
    void penPathOperationsMenu();
    void penPathOperationsSubtract();
    void penShapeBooleanRejectsLockedTarget_data();
    void penShapeBooleanRejectsLockedTarget();
    void penShapeBooleanCommitsEmpty_data();
    void penShapeBooleanCommitsEmpty();
    void penComponentHandoff();
    void penOtherTargetHandoffs();
    void penShapePatternFailure();
    void freeformShapePatternFailure();
    void magneticShapeAppearanceOptions();
    void magneticExplicitPathTargets();
    void penHandoffRequiresIdle();
    void penHandoffRevalidatesTarget();
    void penHandoffRejectsSameRowReplacement();
    void penHandoffRejectsDocumentReplacement();
private:
    pictura::test::ScopedStateHome stateHome_;
};

void PenDrawingOptionsTest::penShapeAppearanceOptions()
{
    QVERIFY(stateHome_.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_shape"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(0);
    auto* noFill = menuAction(*window, "optionsShapeFill", "optionsShapeFillNone");
    QVERIFY(noFill && noFill->isEnabled());
    noFill->trigger();
    QVERIFY(chooseSolid(*window, "optionsShapeStroke", "optionsShapeStrokeSolid", Qt::black));
    auto* snap = visible<QCheckBox>(*window, "optionsPenAlignEdges");
    QVERIFY(snap);
    snap->setChecked(true);
    auto* strokeWidth = visible<pictura::NumericField>(*window, "optionsShapeStrokeWidth");
    QVERIFY(strokeWidth && strokeWidth->isEnabled());
    auto* strokeEdit = strokeWidth->findChild<QLineEdit*>();
    QVERIFY(strokeEdit);
    strokeEdit->setFocus();
    strokeEdit->selectAll();
    QTest::keyClicks(strokeEdit, QStringLiteral("4"));
    QTest::keyClick(strokeEdit, Qt::Key_Return);
    f.canvas->setZoom(2.0, f.canvas->rect().center());
    QPoint start = f.canvas->imageToWidget({16, 16}).toPoint();
    QPointF input = f.canvas->widgetToImage(start);
    if (std::abs(input.x() - std::round(input.x())) < 0.1) start.rx() += 1;
    if (std::abs(input.y() - std::round(input.y())) < 0.1) start.ry() += 1;
    input = f.canvas->widgetToImage(start);
    QVERIFY(std::abs(input.x() - std::round(input.x())) > 0.1);
    QVERIFY(std::abs(input.y() - std::round(input.y())) > 0.1);
    const int layers = f.view->layer_count();
    for (QPoint delta : {QPoint(0, 0), QPoint(96, 0), QPoint(96, 96),
                         QPoint(0, 96), QPoint(0, 0)}) {
        QTest::mouseClick(f.canvas, Qt::LeftButton, Qt::NoModifier, start + delta);
    }
    QCOMPARE(f.view->layer_count(), layers + 1);
    QCOMPARE(f.view->history_label(f.view->history_index()), QStringLiteral("Pen Tool"));
    QCOMPARE(f.view->sample_argb(40, 40), QColor(Qt::white).rgba());
    QVERIFY(f.view->sample_argb(16, 40) != QColor(Qt::white).rgba());
    const auto style = QJsonDocument::fromJson(pictura::shape_active_style(*f.view).toUtf8()).object();
    QCOMPARE(style.value(QStringLiteral("fill")).toObject().value(QStringLiteral("kind")).toInt(), 0);
    const auto stroke = style.value(QStringLiteral("stroke")).toObject();
    QCOMPARE(stroke.value(QStringLiteral("kind")).toInt(), 1);
    QCOMPARE(stroke.value(QStringLiteral("width")).toDouble(), 4.0);
    const auto outline = pictura::shape_active_outline(*f.view);
    QVERIFY(outline.size() >= 12 && std::isnan(outline[0]));
    QVERIFY(std::abs(outline[6] - std::round(outline[6])) <= 128.0 / (1u << 24));
    QVERIFY(std::abs(outline[7] - std::round(outline[7])) <= 128.0 / (1u << 24));
    auto* width = visible<pictura::NumericField>(*window, "optionsShapeWidth");
    auto* height = visible<pictura::NumericField>(*window, "optionsShapeHeight");
    auto* link = visible<QToolButton>(*window, "optionsShapeLinkSize");
    QVERIFY(width && height && link && width->isEnabled() && height->isEnabled());
    const double originalWidth = width->value();
    const double originalHeight = height->value();
    link->setChecked(true);
    const int before = f.view->history_index();
    auto* widthEdit = width->findChild<QLineEdit*>();
    QVERIFY(widthEdit);
    widthEdit->setFocus();
    widthEdit->selectAll();
    QTest::keyClicks(widthEdit, QString::number(originalWidth * 1.5));
    QTest::keyClick(widthEdit, Qt::Key_Return);
    QCOMPARE(f.view->history_index(), before + 1);
    QVERIFY(std::abs(width->value() - originalWidth * 1.5) < 0.01);
    QVERIFY(std::abs(height->value() - originalHeight * 1.5) < 0.01);
    QVERIFY(f.view->undo());
    QVERIFY(std::abs(width->value() - originalWidth) < 0.01);
    QVERIFY(std::abs(height->value() - originalHeight) < 0.01);
    const int fillBefore = f.view->history_index();
    QVERIFY(chooseSolid(*window, "optionsShapeFill", "optionsShapeFillSolid", Qt::red));
    QCOMPARE(f.view->history_index(), fillBefore + 1);
    QCOMPARE(f.view->sample_argb(40, 40), QColor(Qt::red).rgba());
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->sample_argb(40, 40), QColor(Qt::white).rgba());
}

void PenDrawingOptionsTest::freeformShapeAppearanceOptions()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_freeform"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::FreeformPen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(0);
    auto* noFill = menuAction(*window, "optionsShapeFill", "optionsShapeFillNone");
    QVERIFY(noFill);
    noFill->trigger();
    QVERIFY(chooseSolid(*window, "optionsShapeStroke", "optionsShapeStrokeSolid", Qt::black));
    const int layers = f.view->layer_count();
    const int before = f.view->history_index();
    freeformLoop(f);
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(f.view->layer_count(), layers + 1);
    QCOMPARE(f.view->sample_argb(40, 40), QColor(Qt::white).rgba());
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->layer_count(), layers);
    QVERIFY(f.view->redo());
    QCOMPARE(f.view->layer_count(), layers + 1);
    auto* fill = visible<QToolButton>(*window, "optionsShapeFill");
    QVERIFY(fill);
    mode->setCurrentIndex(1);
    QVERIFY(!fill->isVisible() || !fill->isEnabled());
    freeformLoop(f);
    QVERIFY(pictura::paths_has_work_path(*f.view));
    mode->setCurrentIndex(2);
    QVERIFY(!fill->isVisible() || !fill->isEnabled());
    window->selectLayerPath(QStringLiteral("0"));
    f.tools->setForeground(Qt::black);
    const int pixelLayers = f.view->layer_count();
    const QRgb pixelBefore = f.view->sample_argb(96, 100);
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier,
                      f.canvas->imageToWidget({80, 100}).toPoint());
    for (int x = 84; x <= 112; x += 4) move(f, {double(x), 100});
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget({112, 100}).toPoint());
    QCOMPARE(f.view->layer_count(), pixelLayers);
    QVERIFY(f.view->sample_argb(96, 100) != pixelBefore);
    mode->setCurrentIndex(0);
    const int saved = pictura::paths_new(*f.view, QStringLiteral("Geometry"));
    QVERIFY(saved >= 0 && selectPathRow(f, saved));
    QVERIFY(!fill->isVisible() || !fill->isEnabled());
}

void PenDrawingOptionsTest::penPathOperationsMenu()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_path_ops_menu"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(0);
    setSolidShapeFill(f);
    auto* pathOps = visible<QToolButton>(*window, "optionsPenPathOperations");
    QVERIFY(pathOps && pathOps->menu());
    const QList<QAction*> actions = pathOps->menu()->actions();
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
    QCOMPARE(actions[6]->objectName(), QStringLiteral("optionsPenMergeShapeComponents"));
    QVERIFY(!actions[6]->icon().isNull());
    QVERIFY(!actions[6]->toolTip().isEmpty());
    QVERIFY(actions[0]->isChecked());
    QMetaObject::invokeMethod(pathOps->menu(), "aboutToShow");
    QVERIFY(!actions[6]->isEnabled());

    actions[2]->trigger();
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().pathOperation, 2);
    QVERIFY(actions[2]->isChecked());
    actions[0]->trigger();
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().pathOperation, 0);
    QVERIFY(actions[0]->isChecked());

    drawSquare(f);
    auto* merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    QVERIFY(merge && !merge->isEnabled());
    rust::Vec<double> contours;
    // The overlap meets the right edge, so even-odd fill leaves one notched contour.
    rectangle(contours, 16, 16);
    rectangle(contours, 32, 24, 16, 16);
    QVERIFY(pictura::shape_replace_active_outline(*f.view, {contours.data(), contours.size()}));
    QCOMPARE(f.view->sample_argb(24, 32), kShapeRed);
    QCOMPARE(f.view->sample_argb(40, 32), QColor(Qt::white).rgba());
    merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    QVERIFY(merge && merge->isEnabled());
    const int before = f.view->history_index();
    merge->trigger();
    QCOMPARE(window->activeTool(), pictura::ToolId::PathSelection);
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(f.view->history_label(f.view->history_index()), QStringLiteral("Merge Shape Components"));
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QCOMPARE(f.view->sample_argb(24, 32), kShapeRed);
    QCOMPARE(f.view->sample_argb(40, 32), QColor(Qt::white).rgba());
}

void PenDrawingOptionsTest::penPathOperationsSubtract()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_path_ops_subtract"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(0);
    setSolidShapeFill(f);
    auto* newLayer = menuAction(*window, "optionsPenPathOperations", "optionsPenPathOperations0");
    QVERIFY(newLayer);
    newLayer->trigger();
    const int before = f.view->layer_count();
    drawSquare(f);
    const int layers = f.view->layer_count();
    QCOMPARE(layers, before + 1);
    QCOMPARE(f.view->sample_argb(24, 24), kShapeRed);
    QCOMPARE(f.view->sample_argb(48, 48), kShapeRed);
    auto* operations = visible<QToolButton>(*window, "optionsPenPathOperations");
    QVERIFY(operations && operations->menu());
    auto* subtract = operations->menu()->findChild<QAction*>(QStringLiteral("optionsPenPathOperations2"));
    QVERIFY(subtract);
    subtract->trigger();
    QCOMPARE(f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle)->get().pathOperation, 2);
    for (const QPointF p : {QPointF(32, 32), QPointF(80, 32), QPointF(80, 80),
                            QPointF(32, 80), QPointF(32, 32)}) {
        click(f, p);
    }
    QCOMPARE(f.view->layer_count(), layers);
    QCOMPARE(f.view->sample_argb(24, 24), kShapeRed);
    QCOMPARE(f.view->sample_argb(48, 48), QColor(Qt::white).rgba());
    QCOMPARE(f.view->sample_argb(72, 72), QColor(Qt::white).rgba());
    QVERIFY(!pictura::paths_has_work_path(*f.view));
    QCOMPARE(f.view->history_label(f.view->history_index()), QStringLiteral("Path Operation"));
}

void PenDrawingOptionsTest::penShapeBooleanRejectsLockedTarget_data()
{
    QTest::addColumn<QString>("lock");
    QTest::newRow("position") << QStringLiteral("position");
    QTest::newRow("all") << QStringLiteral("all");
}

void PenDrawingOptionsTest::penShapeBooleanRejectsLockedTarget()
{
    QFETCH(QString, lock);
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_shape_boolean_locked"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(0);
    auto* newLayer = menuAction(*window, "optionsPenPathOperations", "optionsPenPathOperations0");
    QVERIFY(newLayer);
    newLayer->trigger();
    drawSquare(f);

    const QString target = f.view->active_layer_path();
    const auto outline = pictura::shape_active_outline(*f.view);
    QVERIFY(!outline.empty());
    const int layers = f.view->layer_count();
    QVERIFY(f.view->set_layers_lock({target}, lock, true) > 0);
    auto* combine = menuAction(*window, "optionsPenPathOperations", "optionsPenPathOperations1");
    QVERIFY(combine);
    combine->trigger();
    for (const QPointF p : {QPointF(32, 32), QPointF(80, 32), QPointF(80, 80),
                            QPointF(32, 80), QPointF(32, 32)}) {
        click(f, p);
    }
    QCOMPARE(f.view->active_layer_path(), target);
    QCOMPARE(f.view->layer_count(), layers);
    QVERIFY(samePath(pictura::shape_active_outline(*f.view), outline));
    QVERIFY(pictura::paths_has_work_path(*f.view));
    QCOMPARE(pictura::path_editing_subpath(*f.view), -1);
    QVERIFY(f.view->history_label(f.view->history_index()) != QStringLiteral("Path Operation"));
}

void PenDrawingOptionsTest::penShapeBooleanCommitsEmpty_data()
{
    QTest::addColumn<int>("operation");
    QTest::newRow("disjoint-intersection") << 3;
    QTest::newRow("covering-subtraction") << 2;
}

void PenDrawingOptionsTest::penShapeBooleanCommitsEmpty()
{
    QFETCH(int, operation);
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_shape_boolean_empty"));
    QVERIFY(f.ok());
    // Snapping both axes to the document corner can move the first point outside the close radius.
    pictura::SnapSettings snap = f.tools->snapSettings();
    snap.enabled = false;
    f.tools->setSnapSettings(snap);
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(0);
    setSolidShapeFill(f);
    auto* newLayer = menuAction(*window, "optionsPenPathOperations", "optionsPenPathOperations0");
    QVERIFY(newLayer);
    newLayer->trigger();
    const int before = f.view->layer_count();
    drawSquare(f);

    const QString target = f.view->active_layer_path();
    const int layers = f.view->layer_count();
    QCOMPARE(layers, before + 1);
    const QRgb white = QColor(Qt::white).rgba();
    QCOMPARE(f.view->sample_argb(24, 24), kShapeRed);
    const QByteArray actionName = QStringLiteral("optionsPenPathOperations%1").arg(operation).toLatin1();
    auto* action = menuAction(*window, "optionsPenPathOperations", actionName.constData());
    QVERIFY(action);
    action->trigger();
    const QRectF drawn = operation == 3 ? QRectF(80, 80, 32, 32) : QRectF(8, 8, 72, 72);
    for (const QPointF p : {drawn.topLeft(), drawn.topRight(), drawn.bottomRight(), drawn.bottomLeft()}) {
        click(f, p);
    }
    const int subpath = pictura::path_editing_subpath(*f.view);
    QVERIFY(subpath >= 0);
    QCOMPARE(pictura::path_point_count(*f.view, subpath), 4);
    click(f, drawn.topLeft());

    QCOMPARE(f.view->history_label(f.view->history_index()), QStringLiteral("Path Operation"));
    QVERIFY(!pictura::paths_has_work_path(*f.view));
    QVERIFY(pictura::shape_active_outline(*f.view).empty());
    QCOMPARE(f.view->layer_count(), layers);
    QCOMPARE(f.view->sample_argb(24, 24), white);
    QCOMPARE(f.view->sample_argb(120, 120), white);
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->sample_argb(24, 24), kShapeRed);
    QVERIFY(f.view->redo());
    QCOMPARE(f.view->sample_argb(24, 24), white);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString psd = directory.filePath(QStringLiteral("empty-shape.psd"));
    QVERIFY(f.view->save(psd));
    QVERIFY(f.view->open(psd));
    f.view->set_active_layer(target);
    QCOMPARE(f.view->layer_count(), layers);
    QVERIFY(pictura::shape_is_shape(*f.view, target));
    QVERIFY(pictura::shape_active_outline(*f.view).empty());
    QCOMPARE(f.view->sample_argb(24, 24), white);
    QCOMPARE(f.view->sample_argb(120, 120), white);

    auto* combine = menuAction(*window, "optionsPenPathOperations", "optionsPenPathOperations1");
    QVERIFY(combine);
    combine->trigger();
    drawSquare(f);
    QCOMPARE(f.view->layer_count(), layers);
    QCOMPARE(f.view->sample_argb(24, 24), kShapeRed);
    QCOMPARE(f.view->history_label(f.view->history_index()), QStringLiteral("Path Operation"));
}

void PenDrawingOptionsTest::penComponentHandoff()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_handoff"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(1);
    drawSquare(f);
    QVERIFY(pictura::paths_set_active(*f.view, -1));
    rust::Vec<double> outline;
    rectangle(outline, 16, 16);
    rectangle(outline, 32, 32);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    const int before = f.view->history_index();
    auto* merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    QVERIFY(merge && merge->isEnabled());
    merge->trigger();
    QCOMPARE(window->activeTool(), pictura::ToolId::PathSelection);
    QCOMPARE(pictura::paths_active(*f.view), -1);
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(pictura::path_subpath_count(*f.view), 1);
    QVERIFY(f.view->undo());
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    const int saved = pictura::paths_save_work(*f.view, QStringLiteral("Handoff"));
    QVERIFY(saved >= 0 && selectPathRow(f, saved));
    window->setActiveTool(pictura::ToolId::Pen);
    auto* select = menuAction(*window, "optionsPenPathArrangement", "optionsPenSelectComponents");
    QVERIFY(select && select->isEnabled());
    select->trigger();
    QCOMPARE(window->activeTool(), pictura::ToolId::PathSelection);
    QCOMPARE(pictura::paths_active(*f.view), saved);
    click(f, {22, 22});
    QCOMPARE(f.canvas->pathOverlaySelectedAnchorCountForTest(), 4);
    QVERIFY(window->registry()->dispatch(QStringLiteral("edit.transform.path.scale")));
    QVERIFY(pictura::path_transform_active(*f.view));
    f.tools->cancelFreeTransform();
}

void PenDrawingOptionsTest::penOtherTargetHandoffs()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    for (bool mask : {false, true}) {
        Fixture f(*window, seed(), QStringLiteral("pen_handoff_other_%1").arg(mask));
        QVERIFY(f.ok());
        if (mask) {
            const QString raster = f.view->add_solid_fill(0xff2244aau);
            QVERIFY(!raster.isEmpty());
            pictura::layer_mask_delete_path(*f.view, raster);
            QVERIFY(f.view->rasterize_fill_content(raster));
            window->selectLayerPath(raster);
            QVERIFY(pictura::vector_mask_add(*f.view, QStringLiteral("reveal-all")));
            QVERIFY(selectPathRow(f, -4));
        } else {
            pictura::ShapeSpec shape{};
            shape.kind = 0;
            shape.boxed = true;
            shape.x0 = 16; shape.y0 = 16; shape.x1 = 64; shape.y1 = 64;
            const QString layer = pictura::shape_add_layer(*f.view, shape, 0xff2244aau);
            QVERIFY(!layer.isEmpty());
            window->selectLayerPath(layer);
            QVERIFY(pictura::paths_set_active(*f.view, -2));
        }
        const int expectedTarget = mask ? -4 : -2;
        QCOMPARE(pictura::paths_active(*f.view), expectedTarget);
        const int before = f.view->history_index();
        window->setActiveTool(pictura::ToolId::Pen);
        auto* mode = visible<QComboBox>(*window, "optionsPenMode");
        QVERIFY(mode);
        mode->setCurrentIndex(0);

        auto* select = menuAction(*window, "optionsPenPathArrangement", "optionsPenSelectComponents");
        QVERIFY(select && select->isEnabled());
        select->trigger();
        QCOMPARE(window->activeTool(), pictura::ToolId::PathSelection);
        QCOMPARE(pictura::paths_active(*f.view), expectedTarget);
        QCOMPARE(pictura::path_subpath_count(*f.view), 1);
        QCOMPARE(f.view->history_index(), before);
        click(f, mask ? QPointF(0, 0) : QPointF(32, 32));
        QVERIFY(f.canvas->pathOverlaySelectedAnchorCountForTest() > 0);
    }
}

void PenDrawingOptionsTest::penShapePatternFailure()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    for (bool stroke : {false, true}) {
        Fixture f(*window, seed(), QStringLiteral("pen_invalid_pattern_%1").arg(stroke));
        QVERIFY(f.ok());
        window->setActiveTool(pictura::ToolId::Pen);
        auto* mode = visible<QComboBox>(*window, "optionsPenMode");
        QVERIFY(mode);
        mode->setCurrentIndex(0);
        auto* shapes = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
        pictura::ShapeOptions o{};
        if (stroke) {
            o.strokeEnabled = true;
            o.strokeKind = 3;
            o.strokePattern = QStringLiteral("missing-pattern|100|1|0|0");
        } else {
            o.fillKind = 3;
            o.fillPattern = QStringLiteral("missing-pattern|100|1|0|0");
        }
        shapes->set(o);
        const int layers = f.view->layer_count();
        const auto ids = pictura::document_pattern_ids(*f.view);
        const QString anchor = window->layerAnchor();
        click(f, {16, 16});
        click(f, {64, 16});
        click(f, {64, 64});
        click(f, {16, 64});
        QVERIFY(f.view->undo());
        const int before = f.view->history_index();
        const int historyCount = f.view->history_count();
        const auto work = pictura::paths_outline(*f.view, -1);
        QVERIFY(pictura::path_editing_subpath(*f.view) >= 0);
        QTest::mouseClick(f.canvas, Qt::LeftButton, Qt::ControlModifier,
                          f.canvas->imageToWidget({110, 110}).toPoint());
        QCOMPARE(f.view->layer_count(), layers);
        QCOMPARE(pictura::document_pattern_ids(*f.view), ids);
        QCOMPARE(window->layerAnchor(), anchor);
        QCOMPARE(f.view->history_index(), before);
        QCOMPARE(f.view->history_count(), historyCount);
        QVERIFY(samePath(pictura::paths_outline(*f.view, -1), work));
        QVERIFY(f.view->redo());
        QCOMPARE(f.view->layer_count(), layers);
        QCOMPARE(pictura::document_pattern_ids(*f.view), ids);
        QCOMPARE(pictura::path_point_count(*f.view, 0), 4);
        shapes->set({});
    }
}

void PenDrawingOptionsTest::freeformShapePatternFailure()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    for (bool stroke : {false, true}) {
        Fixture f(*window, seed(), QStringLiteral("freeform_invalid_pattern_%1").arg(stroke));
        QVERIFY(f.ok());
        window->setActiveTool(pictura::ToolId::FreeformPen);
        auto* mode = visible<QComboBox>(*window, "optionsPenMode");
        QVERIFY(mode);
        mode->setCurrentIndex(0);
        auto* shapes = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
        pictura::ShapeOptions o{};
        if (stroke) {
            o.strokeEnabled = true;
            o.strokeKind = 3;
            o.strokePattern = QStringLiteral("missing-pattern|100|1|0|0");
        } else {
            o.fillKind = 3;
            o.fillPattern = QStringLiteral("missing-pattern|100|1|0|0");
        }
        shapes->set(o);
        QVERIFY(f.view->set_layer_name_path(QStringLiteral("0"), QStringLiteral("Redo marker")));
        QVERIFY(f.view->undo());
        const int before = f.view->history_index();
        const int historyCount = f.view->history_count();
        const int layers = f.view->layer_count();
        const QString anchor = window->layerAnchor();
        const auto ids = pictura::document_pattern_ids(*f.view);
        const auto work = pictura::paths_outline(*f.view, -1);
        freeformLoop(f);
        QCOMPARE(f.view->history_index(), before);
        QCOMPARE(f.view->history_count(), historyCount);
        QCOMPARE(f.view->layer_count(), layers);
        QCOMPARE(window->layerAnchor(), anchor);
        QCOMPARE(pictura::document_pattern_ids(*f.view), ids);
        QVERIFY(samePath(pictura::paths_outline(*f.view, -1), work));
        QVERIFY(f.view->redo());
        QCOMPARE(f.view->layer_name(0), QStringLiteral("Redo marker"));
        shapes->set({});
    }
}

void PenDrawingOptionsTest::magneticShapeAppearanceOptions()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_magnetic"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::FreeformPen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    auto* magnetic = visible<QCheckBox>(*window, "optionsFreeformPenMagnetic");
    auto* snap = visible<QCheckBox>(*window, "optionsPenAlignEdges");
    QVERIFY(mode && magnetic && snap);
    mode->setCurrentIndex(0);
    magnetic->setChecked(true);
    snap->setChecked(true);
    auto* noFill = menuAction(*window, "optionsShapeFill", "optionsShapeFillNone");
    QVERIFY(noFill);
    noFill->trigger();
    QVERIFY(chooseSolid(*window, "optionsShapeStroke", "optionsShapeStrokeSolid", Qt::black));
    f.canvas->setZoom(2.0, f.canvas->rect().center());
    QPoint start = f.canvas->imageToWidget({16, 16}).toPoint();
    QPointF origin = f.canvas->widgetToImage(start);
    if (std::abs(origin.x() - std::round(origin.x())) < 0.1) start.rx() += 1;
    if (std::abs(origin.y() - std::round(origin.y())) < 0.1) start.ry() += 1;
    origin = f.canvas->widgetToImage(start);
    QVERIFY(std::abs(origin.x() - std::round(origin.x())) > 0.1);
    QVERIFY(std::abs(origin.y() - std::round(origin.y())) > 0.1);
    const int before = f.view->history_index();
    const int layers = f.view->layer_count();
    magneticLoop(f, origin);
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(f.view->layer_count(), layers + 1);
    QCOMPARE(f.view->sample_argb(40, 40), QColor(Qt::white).rgba());
    const auto style = QJsonDocument::fromJson(pictura::shape_active_style(*f.view).toUtf8()).object();
    QCOMPARE(style.value(QStringLiteral("fill")).toObject().value(QStringLiteral("kind")).toInt(), 0);
    QCOMPARE(style.value(QStringLiteral("stroke")).toObject().value(QStringLiteral("kind")).toInt(), 1);
    const auto outline = pictura::shape_active_outline(*f.view);
    QVERIFY(outline.size() >= 12 && std::isnan(outline[0]));
    QVERIFY(std::abs(outline[6] - std::round(outline[6])) <= 128.0 / (1u << 24));
    QVERIFY(std::abs(outline[7] - std::round(outline[7])) <= 128.0 / (1u << 24));
    QVERIFY(f.view->undo());
    QCOMPARE(f.view->layer_count(), layers);
    QVERIFY(f.view->redo());
    QCOMPARE(f.view->layer_count(), layers + 1);
}

void PenDrawingOptionsTest::magneticExplicitPathTargets()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    for (bool mask : {false, true}) {
        Fixture f(*window, seed(), QStringLiteral("pen_magnetic_explicit_%1").arg(mask));
        QVERIFY(f.ok());
        int target = -1;
        if (mask) {
            const QString raster = f.view->add_solid_fill(0xff2244aau);
            QVERIFY(!raster.isEmpty());
            pictura::layer_mask_delete_path(*f.view, raster);
            QVERIFY(f.view->rasterize_fill_content(raster));
            window->selectLayerPath(raster);
            QVERIFY(pictura::vector_mask_add(*f.view, QStringLiteral("reveal-all")));
            target = -4;
        } else {
            target = pictura::paths_new(*f.view, QStringLiteral("Saved magnetic"));
            QVERIFY(target >= 0);
        }
        QVERIFY(selectPathRow(f, target));
        QCOMPARE(pictura::paths_active(*f.view), target);
        window->setActiveTool(pictura::ToolId::FreeformPen);
        auto* mode = visible<QComboBox>(*window, "optionsPenMode");
        auto* magnetic = visible<QCheckBox>(*window, "optionsFreeformPenMagnetic");
        QVERIFY(mode && magnetic);
        mode->setCurrentIndex(0);
        magnetic->setChecked(true);
        const int before = f.view->history_index();
        const int layers = f.view->layer_count();
        const int subpaths = pictura::path_subpath_count(*f.view);
        const QRgb pixel = f.view->sample_argb(100, 100);
        click(f, {16, 16});
        click(f, {64, 16});
        QVERIFY(f.canvas->pathOverlayHasPreviewForTest());
        QCOMPARE(pictura::paths_active(*f.view), target);
        f.canvas->setFocus();
        QTest::keyClick(f.canvas, Qt::Key_Return);
        QCOMPARE(pictura::paths_active(*f.view), target);
        QCOMPARE(f.view->layer_count(), layers);
        QCOMPARE(f.view->sample_argb(100, 100), pixel);
        QCOMPARE(f.view->history_index(), before + 1);
        QCOMPARE(pictura::path_subpath_count(*f.view), subpaths + 1);
        QVERIFY(f.view->undo());
        QCOMPARE(pictura::path_subpath_count(*f.view), subpaths);
    }
}

void PenDrawingOptionsTest::penHandoffRequiresIdle()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_busy"));
    QVERIFY(f.ok());
    window->setActiveTool(pictura::ToolId::Pen);
    auto* mode = visible<QComboBox>(*window, "optionsPenMode");
    QVERIFY(mode);
    mode->setCurrentIndex(1);
    const QPoint start = f.canvas->imageToWidget({16, 16}).toPoint();
    QTest::mousePress(f.canvas, Qt::LeftButton, Qt::NoModifier, start);
    move(f, {24, 16});
    auto* merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    auto* select = menuAction(*window, "optionsPenPathArrangement", "optionsPenSelectComponents");
    QVERIFY(merge && select && !merge->isEnabled() && !select->isEnabled());
    QTest::mouseRelease(f.canvas, Qt::LeftButton, Qt::NoModifier,
                        f.canvas->imageToWidget({24, 16}).toPoint());
    click(f, {64, 16});
    QVERIFY(pictura::path_editing_subpath(*f.view) >= 0);
    merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    select = menuAction(*window, "optionsPenPathArrangement", "optionsPenSelectComponents");
    QVERIFY(merge && select && !merge->isEnabled() && !select->isEnabled());
    f.canvas->setFocus();
    QTest::keyClick(f.canvas, Qt::Key_Escape);
    select = menuAction(*window, "optionsPenPathArrangement", "optionsPenSelectComponents");
    QVERIFY(select && select->isEnabled());
    const int history = f.view->history_index();
    window->setActiveTool(pictura::ToolId::FreeformPen);
    auto* magnetic = visible<QCheckBox>(*window, "optionsFreeformPenMagnetic");
    QVERIFY(magnetic);
    magnetic->setChecked(true);
    click(f, {16, 80});
    move(f, {64, 80});
    QVERIFY(f.canvas->pathOverlayHasPreviewForTest());
    merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    select = menuAction(*window, "optionsPenPathArrangement", "optionsPenSelectComponents");
    QVERIFY(merge && select && !merge->isEnabled() && !select->isEnabled());
    QCOMPARE(window->activeTool(), pictura::ToolId::FreeformPen);
    QCOMPARE(f.view->history_index(), history);
    f.canvas->setFocus();
    QTest::keyClick(f.canvas, Qt::Key_Escape);
}

void PenDrawingOptionsTest::penHandoffRevalidatesTarget()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_retarget"));
    QVERIFY(f.ok());
    const int first = pictura::paths_new(*f.view, QStringLiteral("First"));
    QVERIFY(first >= 0);
    rust::Vec<double> outline;
    rectangle(outline, 16, 16);
    rectangle(outline, 32, 32);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    const int second = pictura::paths_new(*f.view, QStringLiteral("Second"));
    QVERIFY(second >= 0);
    rust::Vec<double> other;
    rectangle(other, 80, 80);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {other.data(), other.size()}));
    QVERIFY(selectPathRow(f, first));
    window->setActiveTool(pictura::ToolId::Pen);
    const auto firstBefore = pictura::paths_outline(*f.view, first);
    const auto secondBefore = pictura::paths_outline(*f.view, second);
    const int before = f.view->history_index();
    bool changed = false;
    connect(f.tools, &pictura::ToolController::activeToolChanged, window.get(),
            [&](pictura::ToolId tool) {
        if (tool == pictura::ToolId::PathSelection && !changed) {
            changed = true;
            pictura::paths_set_active(*f.view, second);
        }
    });
    auto* merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    QVERIFY(merge && merge->isEnabled());
    merge->trigger();
    QVERIFY(changed);
    QCOMPARE(pictura::paths_active(*f.view), second);
    QCOMPARE(f.view->history_index(), before);
    QVERIFY(samePath(pictura::paths_outline(*f.view, first), firstBefore));
    QVERIFY(samePath(pictura::paths_outline(*f.view, second), secondBefore));
}

void PenDrawingOptionsTest::penHandoffRejectsSameRowReplacement()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_same_row"));
    QVERIFY(f.ok());
    const int row = pictura::paths_new(*f.view, QStringLiteral("Replace target"));
    QVERIFY(row >= 0);
    rust::Vec<double> original;
    rectangle(original, 16, 16);
    rectangle(original, 32, 32);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {original.data(), original.size()}));
    QVERIFY(selectPathRow(f, row));
    window->setActiveTool(pictura::ToolId::Pen);
    rust::Vec<double> replacement;
    rectangle(replacement, 48, 48);
    rectangle(replacement, 64, 64);
    bool replaced = false;
    connect(f.tools, &pictura::ToolController::activeToolChanged, window.get(),
            [&](pictura::ToolId tool) {
        if (tool == pictura::ToolId::PathSelection && !replaced) {
            replaced = pictura::path_replace_target_outline(*f.view,
                {replacement.data(), replacement.size()});
        }
    });
    const int before = f.view->history_index();
    auto* merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    QVERIFY(merge && merge->isEnabled());
    merge->trigger();
    QVERIFY(replaced);
    QCOMPARE(pictura::paths_active(*f.view), row);
    QCOMPARE(f.view->history_index(), before + 1);
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(samePath(pictura::path_target_outline(*f.view), replacement));
}


void PenDrawingOptionsTest::penHandoffRejectsDocumentReplacement()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1800, 900);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    Fixture f(*window, seed(), QStringLiteral("pen_options_document_replacement"));
    QVERIFY(f.ok());
    QVERIFY(f.view->new_document(128, 128, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    const int row = pictura::paths_new(*f.view, QStringLiteral("Same target"));
    QVERIFY(row >= 0);
    rust::Vec<double> outline;
    rectangle(outline, 16, 16);
    rectangle(outline, 32, 32);
    QVERIFY(pictura::path_replace_target_outline(*f.view, {outline.data(), outline.size()}));
    QVERIFY(selectPathRow(f, row));
    window->setActiveTool(pictura::ToolId::Pen);
    const auto generation = f.view->document_generation();
    const int history = f.view->history_index();
    bool attempted = false;
    bool recreated = false;
    int replacementRow = -1;
    int replacementHistory = -1;
    connect(f.tools, &pictura::ToolController::activeToolChanged, window.get(),
            [&](pictura::ToolId tool) {
        if (tool != pictura::ToolId::PathSelection || attempted) return;
        attempted = true;
        if (!f.view->new_document(128, 128, QStringLiteral("rgb"), 8, QStringLiteral("white"))) return;
        replacementRow = pictura::paths_new(*f.view, QStringLiteral("Same target"));
        if (replacementRow < 0 || !pictura::path_replace_target_outline(
                *f.view, {outline.data(), outline.size()})) return;
        if (!pictura::paths_set_active(*f.view, replacementRow)) return;
        replacementHistory = f.view->history_index();
        recreated = true;
    });
    auto* merge = menuAction(*window, "optionsPenPathOperations", "optionsPenMergeShapeComponents");
    QVERIFY(merge && merge->isEnabled());
    merge->trigger();
    QVERIFY(attempted && recreated);
    QVERIFY(f.view->document_generation() != generation);
    QCOMPARE(replacementRow, row);
    QCOMPARE(replacementHistory, history);
    QCOMPARE(f.view->history_index(), replacementHistory);
    QCOMPARE(pictura::paths_active(*f.view), replacementRow);
    QCOMPARE(pictura::path_subpath_count(*f.view), 2);
    QVERIFY(samePath(pictura::path_target_outline(*f.view), outline));
}

PICTURA_QT_TEST_MAIN(PenDrawingOptionsTest)
#include "tst_pen_drawing_options.moc"
