// The canvas right-click context menus: routing to the active tool, the
// pasteboard fallback, and each tool's menu contents.

#include <QtTest/QtTest>

#include "selftest_paint_fixture.h"
#include "qt_test_support.h"

#include "command_ids.h"
#include "panels/brush_preset_picker.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QTimer>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

namespace {

using paint_fixture::Fixture;

QAction* actionNamed(QMenu* menu, const QString& text)
{
    for (QAction* action : menu->actions()) {
        if (!action->isSeparator() && action->text() == text) {
            return action;
        }
    }
    for (QAction* action : menu->actions()) {
        if (!action->isSeparator() && action->text().contains(text)) {
            return action;
        }
    }
    return nullptr;
}

int nonSeparatorActions(QMenu* menu)
{
    int count = 0;
    for (QAction* action : menu->actions()) {
        if (!action->isSeparator()) {
            ++count;
        }
    }
    return count;
}

QImage seedImage()
{
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(Qt::green);
    return seed;
}

} // namespace

class CanvasContextMenusTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void handOpensNothing();
    void handRoutesNoMenu();
    void moveListsLayers();
    void moveChooseSelects();
    void multiDocumentTargetsClicked();
    void moveIsolation();
    void eyeDropperMenuOpens();
    void eyeDropperSize();
    void eyeDropperScope();
    void cropNoBoxHasNoMenu();
    void cropToggleDelete();
    void cropReset();
    void selectionMenuOpensForEverySelectionTool();
    void selectionMenuRunsCommandsOnClickedDocument();
    void selectionMenuNeedsASelection();
    void requestCommandDispatches();
    void pasteboardBackgroundMenu();
    void backgroundColour();
    void brushPickerOpens();
    void backgroundEraserPickerRoutes();
    void backgroundEraserPickerGeometry();
    void backgroundEraserPickerScope();
    void brushPresetApplies();
    void brushPickerIsNotACapturingPopup();
    void brushPickerKeepsBrushHover();
    void brushPickerDismissesOnOutsidePress();
    void stampToolsOpenBrushPicker();
    void stampPresetApplies();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void CanvasContextMenusTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void CanvasContextMenusTest::handOpensNothing()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_hand"));
    QVERIFY2(f.ok(), "hand fixture");
    f.frame.setActiveTool(pictura::ToolId::Hand);
    const QPointF over = f.canvas->widgetToImage(
        QPointF(f.canvas->width() / 2.0, f.canvas->height() / 2.0));
    QVERIFY(f.tools->contextMenuForTest(f.canvas, over) == nullptr);
}

void CanvasContextMenusTest::handRoutesNoMenu()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_hand_route"));
    QVERIFY2(f.ok(), "hand fixture");
    f.frame.setActiveTool(pictura::ToolId::Hand);
    // A menu-less tool returns false, so the frame falls back to the pasteboard
    // colour menu (a pasteboard right-click with Hand must still show it).
    QVERIFY(!f.tools->routeCanvasContextMenu(f.canvas, QPointF(-10, -10), QPoint(0, 0)));
}

void CanvasContextMenusTest::moveListsLayers()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_move_list"));
    QVERIFY2(f.ok(), "move fixture");
    f.frame.setActiveTool(pictura::ToolId::Move);
    QVERIFY(f.view->duplicate_layer(0) >= 0);
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QVERIFY(nonSeparatorActions(menu) >= 3); // two layers + Isolation Mode
    QVERIFY(actionNamed(menu, QStringLiteral("Isolation Mode")) != nullptr);
    delete menu;
}

void CanvasContextMenusTest::moveChooseSelects()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_move_choose"));
    QVERIFY2(f.ok(), "move fixture");
    f.frame.setActiveTool(pictura::ToolId::Move);
    QVERIFY(f.view->duplicate_layer(0) >= 0);
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    // The copy (layer 1) is topmost; its row is listed first.
    const QString topName = f.view->layer_name(1);
    QAction* top = actionNamed(menu, topName);
    QVERIFY(top != nullptr);
    top->trigger();
    QCOMPARE(f.view->active_layer_path(), QStringLiteral("1"));
    delete menu;
}

void CanvasContextMenusTest::multiDocumentTargetsClicked()
{
    Fixture a(*window_, seedImage(), QStringLiteral("ccm_multi_a"));
    QVERIFY2(a.ok(), "first fixture");
    Fixture b(*window_, seedImage(), QStringLiteral("ccm_multi_b"));
    QVERIFY2(b.ok(), "second fixture");
    QVERIFY(a.doc != b.doc);
    QVERIFY(a.view->duplicate_layer(0) >= 0); // first document has two layers
    QCOMPARE(b.frame.activeDocumentIndex(), b.doc);
    b.frame.setActiveTool(pictura::ToolId::Move);
    // Right-click the first document's canvas: it becomes the active document.
    b.tools->routeCanvasContextMenu(a.canvas, QPointF(2, 2), QPoint(0, 0));
    QCOMPARE(b.frame.activeDocumentIndex(), a.doc);
    QCOMPARE(b.frame.activeView(), a.view);
    // The menu describes the clicked document (two layers + Isolation Mode),
    // not the previously active one.
    QMenu* menu = b.tools->contextMenuForTest(a.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QCOMPARE(nonSeparatorActions(menu), 3);
    delete menu;
}

void CanvasContextMenusTest::moveIsolation()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_move_iso"));
    QVERIFY2(f.ok(), "move fixture");
    f.frame.setActiveTool(pictura::ToolId::Move);
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QAction* isolate = actionNamed(menu, QStringLiteral("Isolation Mode"));
    QVERIFY(isolate != nullptr);
    QSignalSpy spy(f.tools, &pictura::ToolController::isolationModeRequested);
    isolate->trigger();
    QCOMPARE(spy.count(), 1);
    delete menu;
}

void CanvasContextMenusTest::eyeDropperMenuOpens()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_eyedropper"));
    QVERIFY2(f.ok(), "eyedropper fixture");
    f.frame.setActiveTool(pictura::ToolId::Eyedropper);
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QCOMPARE(nonSeparatorActions(menu), 2);
    QVERIFY(actionNamed(menu, QStringLiteral("Sample Size")) != nullptr);
    QVERIFY(actionNamed(menu, QStringLiteral("Sample")) != nullptr);
    delete menu;
}

void CanvasContextMenusTest::eyeDropperSize()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_eyedropper_size"));
    QVERIFY2(f.ok(), "eyedropper fixture");
    f.frame.setActiveTool(pictura::ToolId::Eyedropper);
    auto* options = f.tools->optionsFor<pictura::EyedropperGroup>(pictura::ToolId::Eyedropper);
    QVERIFY(options != nullptr);
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QMenu* sizeMenu = actionNamed(menu, QStringLiteral("Sample Size"))->menu();
    QVERIFY(sizeMenu != nullptr);
    QAction* five = actionNamed(sizeMenu, QStringLiteral("5 by 5"));
    QVERIFY(five != nullptr);
    five->trigger();
    QCOMPARE(options->get().sampleSize, 5);
    auto* combo = window_->findChild<QComboBox*>(QStringLiteral("optionsEyedropperSize"));
    QVERIFY(combo != nullptr);
    QCOMPARE(combo->currentData().toInt(), 5);
    delete menu;
}

void CanvasContextMenusTest::eyeDropperScope()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_eyedropper_scope"));
    QVERIFY2(f.ok(), "eyedropper fixture");
    f.frame.setActiveTool(pictura::ToolId::Eyedropper);
    auto* options = f.tools->optionsFor<pictura::EyedropperGroup>(pictura::ToolId::Eyedropper);
    QVERIFY(options != nullptr);
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QMenu* sampleMenu = actionNamed(menu, QStringLiteral("Sample"))->menu();
    QVERIFY(sampleMenu != nullptr);
    QAction* current = actionNamed(sampleMenu, QStringLiteral("Current Layer"));
    QVERIFY(current != nullptr);
    current->trigger();
    QCOMPARE(options->get().scope, 0);
    auto* combo = window_->findChild<QComboBox*>(QStringLiteral("optionsEyedropperSample"));
    QVERIFY(combo != nullptr);
    QCOMPARE(combo->currentIndex(), 0);
    delete menu;
}

void CanvasContextMenusTest::cropNoBoxHasNoMenu()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_crop_none"));
    QVERIFY2(f.ok(), "crop fixture");
    f.frame.setActiveTool(pictura::ToolId::Crop);
    // Only the preview box exists; the crop menu is active-box only, so the tool
    // reports no menu and a right-click falls through (no leaking, no swallow).
    QVERIFY(f.tools->contextMenuForTest(f.canvas, QPointF(30, 30)) == nullptr);
    QVERIFY(!f.tools->routeCanvasContextMenu(f.canvas, QPointF(-10, -10), QPoint(0, 0)));
}

void CanvasContextMenusTest::cropToggleDelete()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_crop_delete"));
    QVERIFY2(f.ok(), "crop fixture");
    f.frame.setActiveTool(pictura::ToolId::Crop);
    // Draw an active box (the tool starts with only a preview box).
    f.drag({QPointF(40, 40), QPointF(20, 20)});
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(30, 30));
    QVERIFY(menu != nullptr);
    QAction* del = actionNamed(menu, QStringLiteral("Delete Cropped Pixels"));
    QVERIFY(del != nullptr);
    QVERIFY(del->isCheckable());
    const bool before = del->isChecked();
    del->trigger();
    QCOMPARE(del->isChecked(), !before);
    auto* checkbox = window_->findChild<QCheckBox*>(QStringLiteral("optionsCropDelete"));
    QVERIFY(checkbox != nullptr);
    QCOMPARE(checkbox->isChecked(), !before);
    delete menu;
}

void CanvasContextMenusTest::cropReset()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_crop_reset"));
    QVERIFY2(f.ok(), "crop fixture");
    f.frame.setActiveTool(pictura::ToolId::Crop);
    f.drag({QPointF(40, 40), QPointF(20, 20)});
    QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(30, 30));
    QVERIFY(menu != nullptr);
    QAction* reset = actionNamed(menu, QStringLiteral("Reset Crop"));
    QVERIFY(reset != nullptr);
    reset->trigger();
    // Reset returns the box to the whole canvas.
    auto* session = f.tools->cropBoxSession();
    QVERIFY(session != nullptr);
    QCOMPARE(session->pendingCropRect(), QRect(0, 0, 64, 64));
    delete menu;
}

void CanvasContextMenusTest::selectionMenuOpensForEverySelectionTool()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_selection_menu"));
    QVERIFY2(f.ok(), "selection menu fixture");
    f.view->select_all();
    QVERIFY(f.view->has_selection());

    const QList<pictura::ToolId> tools{
        pictura::ToolId::Marquee,       pictura::ToolId::EllipticalMarquee,
        pictura::ToolId::Lasso,         pictura::ToolId::PolygonalLasso,
        pictura::ToolId::MagneticLasso, pictura::ToolId::MagicWand,
        pictura::ToolId::QuickSelection};
    for (pictura::ToolId id : tools) {
        f.frame.setActiveTool(id);
        QMenu* menu = f.tools->contextMenuForTest(f.canvas, QPointF(2, 2));
        QVERIFY2(menu != nullptr, qPrintable(QStringLiteral("no menu for tool %1").arg(int(id))));
        QCOMPARE(nonSeparatorActions(menu), 4);
        QVERIFY(actionNamed(menu, QStringLiteral("Deselect")) != nullptr);
        QVERIFY(actionNamed(menu, QStringLiteral("Inverse")) != nullptr);
        QVERIFY(actionNamed(menu, QStringLiteral("Feather…")) != nullptr);
        QVERIFY(actionNamed(menu, QStringLiteral("Refine Edge…")) != nullptr);
        delete menu;
    }
}

void CanvasContextMenusTest::selectionMenuNeedsASelection()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_selection_gate"));
    QVERIFY2(f.ok(), "selection gate fixture");
    f.frame.setActiveTool(pictura::ToolId::Marquee);
    QVERIFY(!f.view->has_selection());
    QVERIFY(f.tools->contextMenuForTest(f.canvas, QPointF(2, 2)) == nullptr);
    QVERIFY(!f.tools->routeCanvasContextMenu(f.canvas, QPointF(-10, -10), QPoint(0, 0)));
    QMenu* background = window_->canvasBackgroundMenuForTest();
    QVERIFY(background != nullptr);
    delete background;
}

void CanvasContextMenusTest::requestCommandDispatches()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_selection_command"));
    QVERIFY2(f.ok(), "selection command fixture");
    f.view->select_all();
    QVERIFY(f.view->has_selection());
    f.tools->requestCommand(QString::fromLatin1(pictura::command_ids::SelectDeselect));
    QVERIFY(!f.view->has_selection());
}

void CanvasContextMenusTest::selectionMenuRunsCommandsOnClickedDocument()
{
    Fixture a(*window_, seedImage(), QStringLiteral("ccm_selection_cmd_a"));
    Fixture b(*window_, seedImage(), QStringLiteral("ccm_selection_cmd_b"));
    QVERIFY2(a.ok() && b.ok(), "two selection fixtures");
    QVERIFY(a.doc != b.doc);
    a.view->select_all();
    b.view->select_all();
    QVERIFY(a.view->has_selection() && b.view->has_selection());
    const int bHistory = b.view->history_count();
    QCOMPARE(b.frame.activeDocumentIndex(), b.doc);
    b.frame.setActiveTool(pictura::ToolId::Marquee);

    // The menu activates the clicked document; the command then runs on it.
    QMenu* menu = b.tools->contextMenuForTest(a.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QVERIFY(b.frame.activeView() == a.view);
    QAction* deselect = actionNamed(menu, QStringLiteral("Deselect"));
    QVERIFY(deselect != nullptr);
    deselect->trigger();
    QVERIFY(!a.view->has_selection());
    QVERIFY(b.view->has_selection());
    QCOMPARE(b.view->history_count(), bHistory);
    delete menu;

    QVERIFY(a.view->select_rect(0, 0, 10, 10, QStringLiteral("new"), 0.0));
    menu = b.tools->contextMenuForTest(a.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QAction* inverse = actionNamed(menu, QStringLiteral("Inverse"));
    QVERIFY(inverse != nullptr);
    inverse->trigger();
    QCOMPARE(a.view->selection_coverage(2, 2), 0);
    QVERIFY(a.view->selection_coverage(32, 32) > 0);
    QVERIFY(b.view->selection_coverage(2, 2) > 0);
    QCOMPARE(b.view->history_count(), bHistory);
    delete menu;

    QVERIFY(a.view->select_rect(0, 0, 10, 10, QStringLiteral("new"), 0.0));
    const int beforeFeather = a.view->history_count();
    menu = b.tools->contextMenuForTest(a.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QAction* feather = actionNamed(menu, QStringLiteral("Feather…"));
    QVERIFY(feather != nullptr);
    QTimer::singleShot(0, []() {
        if (auto* dialog = qobject_cast<QInputDialog*>(QApplication::activeModalWidget())) {
            dialog->accept();
        }
    });
    feather->trigger();
    QCOMPARE(a.view->history_count(), beforeFeather + 1);
    QVERIFY(b.view->selection_coverage(2, 2) > 0);
    QCOMPARE(b.view->history_count(), bHistory);
    delete menu;

    QVERIFY(a.view->select_rect(0, 0, 10, 10, QStringLiteral("new"), 0.0));
    const int beforeRefine = a.view->history_count();
    menu = b.tools->contextMenuForTest(a.canvas, QPointF(2, 2));
    QVERIFY(menu != nullptr);
    QAction* refine = actionNamed(menu, QStringLiteral("Refine Edge…"));
    QVERIFY(refine != nullptr);
    QTimer::singleShot(0, [this]() {
        if (auto* dialog = window_->findChild<QDialog*>(QStringLiteral("refineEdgeDialog"))) {
            dialog->accept();
        }
    });
    refine->trigger();
    QCOMPARE(a.view->history_count(), beforeRefine + 1);
    QVERIFY(b.view->selection_coverage(2, 2) > 0);
    QCOMPARE(b.view->history_count(), bHistory);
    delete menu;
}

void CanvasContextMenusTest::pasteboardBackgroundMenu()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_background"));
    QVERIFY2(f.ok(), "background fixture");
    QMenu* menu = window_->canvasBackgroundMenuForTest();
    QVERIFY(menu != nullptr);
    QCOMPARE(nonSeparatorActions(menu), 4);
    delete menu;
}

void CanvasContextMenusTest::backgroundColour()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_background_pick"));
    QVERIFY2(f.ok(), "background fixture");
    QMenu* menu = window_->canvasBackgroundMenuForTest();
    QVERIFY(menu != nullptr);
    QAction* second = menu->actions().at(1);
    second->trigger();
    QCOMPARE(window_->canvasColorIndex(), 1);
    delete menu;
}

void CanvasContextMenusTest::brushPickerOpens()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_brush"));
    QVERIFY2(f.ok(), "brush fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    QSignalSpy spy(f.tools, &pictura::ToolController::brushPickerRequested);
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10));
    QCOMPARE(spy.count(), 1);
}

void CanvasContextMenusTest::backgroundEraserPickerRoutes()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_background_eraser"));
    QVERIFY(f.ok());
    window_->show();
    f.frame.setActiveTool(pictura::ToolId::BackgroundEraser);
    QSignalSpy requested(f.tools, &pictura::ToolController::brushPickerRequested);
    const QPointF point(12, 12);
    f.canvas->mouseMoved(point);
    f.tools->routeCanvasContextMenu(f.canvas, point, f.canvas->mapToGlobal(QPoint(90, 90)));
    QCOMPARE(requested.count(), 1);
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker && picker->isVisible());
    const QString screenshot = qEnvironmentVariable("PICTURA_BG_ERASER_SCREENSHOT");
    if (!screenshot.isEmpty()) {
        QVERIFY(window_->grab().save(screenshot));
    }
    const QPoint outside =
        picker->mapToGlobal(QPoint(picker->width() + 40, picker->height() + 40));
    QMouseEvent press(QEvent::MouseButtonPress, f.canvas->mapFromGlobal(outside), outside,
                      Qt::RightButton, Qt::RightButton, Qt::NoModifier);
    QCoreApplication::sendEvent(f.canvas, &press);
    QVERIFY(!picker->isVisible());

    const auto buttons = window_->findChildren<QToolButton*>(QStringLiteral("optionsBrushTip"));
    for (auto* button : buttons) {
        if (button->isVisible()) {
            button->click();
            break;
        }
    }
    QVERIFY(picker->isVisible());
    QCOMPARE(window_->findChildren<pictura::BrushPresetPicker*>().size(), 1);
    picker->hide();
}

void CanvasContextMenusTest::backgroundEraserPickerGeometry()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_background_eraser_geometry"));
    QVERIFY(f.ok());
    window_->show();
    f.frame.setActiveTool(pictura::ToolId::BackgroundEraser);
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(12, 12), QPoint(10, 10));
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint);
    auto* size = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerSize"));
    auto* hardness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"));
    auto* spacing = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserSpacing"));
    auto* angle = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserAngle"));
    auto* roundness = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserRoundness"));
    QVERIFY(size && hardness && spacing && angle && roundness);
    size->setValue(28);
    hardness->setValue(67);
    spacing->setValue(39);
    angle->setValue(-42);
    roundness->setValue(51);
    QCOMPARE(paint->size(), 28);
    QCOMPARE(paint->hardness(), 67);
    QCOMPARE(paint->spacing(), 39);
    QCOMPARE(paint->tipAngle(), -42);
    QCOMPARE(paint->roundness(), 51);
    paint->setSpacing(18);
    paint->setTipAngle(63);
    paint->setRoundness(85);
    QCOMPARE(spacing->value(), 18);
    QCOMPARE(angle->value(), 63);
    QCOMPARE(roundness->value(), 85);

    hardness->setValue(100);
    spacing->setValue(100);
    angle->setValue(90);
    roundness->setValue(24);
    auto* group = f.tools->optionsFor<pictura::BackgroundEraseGroup>(pictura::ToolId::BackgroundEraser);
    QVERIFY(group);
    group->set(pictura::BackgroundEraseOptions{});
    picker->hide();
    f.drag({QPointF(32.5, 32.5)});
    QCOMPARE(qAlpha(f.view->sample_argb(32, 40)), 0);
    QCOMPARE(qAlpha(f.view->sample_argb(40, 32)), 255);
}

void CanvasContextMenusTest::backgroundEraserPickerScope()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_background_eraser_scope"));
    QVERIFY(f.ok());
    window_->show();
    f.frame.setActiveTool(pictura::ToolId::BackgroundEraser);
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(12, 12), QPoint(10, 10));
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker);
    auto* spacing = picker->findChild<QSpinBox*>(QStringLiteral("brushPickerEraserSpacing"));
    QVERIFY(spacing && spacing->isVisible());
    f.frame.setActiveTool(pictura::ToolId::Brush);
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(12, 12), QPoint(10, 10));
    QVERIFY(picker->isVisible());
    QVERIFY(!spacing->isVisible());
    picker->hide();
}

void CanvasContextMenusTest::brushPresetApplies()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_brush_apply"));
    QVERIFY2(f.ok(), "brush fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    // The options bar builds the picker lazily; drive the real request path so
    // this test stands alone.
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10));
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker != nullptr);
    QVERIFY(picker->presetCount() > 0);
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint != nullptr);
    // Force a differing size so applying a preset is observable.
    paint->setSize(paint->size() == 7 ? 8 : 7);
    QSignalSpy tipSpy(f.tools, &pictura::ToolController::brushTipChanged);
    QSignalSpy sizeSpy(f.tools, &pictura::ToolController::brushSizeChanged);
    picker->choosePresetForTest(0);
    QVERIFY(tipSpy.count() + sizeSpy.count() > 0);
}

void CanvasContextMenusTest::brushPickerIsNotACapturingPopup()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_brush_nograb"));
    QVERIFY2(f.ok(), "brush fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10));
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker != nullptr);
    // A non-grabbing in-window overlay, not a Qt::Popup: no implicit pointer
    // grab, so the canvas keeps receiving hover and the first press paints.
    QVERIFY(!picker->isWindow());
    QVERIFY(!picker->windowFlags().testFlag(Qt::Popup));
    picker->hide();
}

void CanvasContextMenusTest::brushPickerKeepsBrushHover()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_brush_hover"));
    QVERIFY2(f.ok(), "brush fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10));
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker != nullptr);
    // With the picker open the canvas still resolves hover to the brush ring.
    f.canvas->mouseMoved(QPointF(12, 12));
    QVERIFY(f.canvas->hasBrushOutline());
    picker->hide();
}

void CanvasContextMenusTest::brushPickerDismissesOnOutsidePress()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_brush_dismiss"));
    QVERIFY2(f.ok(), "brush fixture");
    f.frame.setActiveTool(pictura::ToolId::Brush);
    window_->show();
    QCoreApplication::processEvents();
    f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10));
    auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
    QVERIFY(picker != nullptr);
    QVERIFY(picker->isVisible());
    // A press well outside the overlay, delivered to the canvas: the overlay
    // dismisses itself without consuming the press, so the canvas still gets it.
    const QPoint outside =
        picker->mapToGlobal(QPoint(picker->width() + 40, picker->height() + 40));
    QMouseEvent press(QEvent::MouseButtonPress, f.canvas->mapFromGlobal(outside), outside,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QSignalSpy pressSpy(f.canvas, &pictura::ImageView::mousePressed);
    QCoreApplication::sendEvent(f.canvas, &press);
    QCOMPARE(pressSpy.count(), 1);
    QVERIFY(!picker->isVisible());
    // Complete the gesture: the press started a brush stroke, so release it or
    // the open stroke is torn down after the document, crashing at exit.
    QMouseEvent release(QEvent::MouseButtonRelease, f.canvas->mapFromGlobal(outside), outside,
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(f.canvas, &release);
}

void CanvasContextMenusTest::stampToolsOpenBrushPicker()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_stamp_open"));
    QVERIFY2(f.ok(), "stamp fixture");
    const pictura::ToolId stamps[] = {pictura::ToolId::CloneStamp,
                                      pictura::ToolId::PatternStamp,
                                      pictura::ToolId::HistoryBrush,
                                      pictura::ToolId::ArtHistoryBrush};
    for (pictura::ToolId id : stamps) {
        f.frame.setActiveTool(id);
        QSignalSpy spy(f.tools, &pictura::ToolController::brushPickerRequested);
        QVERIFY(f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10)));
        QCOMPARE(spy.count(), 1);
    }
}

void CanvasContextMenusTest::stampPresetApplies()
{
    Fixture f(*window_, seedImage(), QStringLiteral("ccm_stamp_apply"));
    QVERIFY2(f.ok(), "stamp fixture");
    const pictura::ToolId stamps[] = {pictura::ToolId::CloneStamp,
                                      pictura::ToolId::PatternStamp,
                                      pictura::ToolId::HistoryBrush,
                                      pictura::ToolId::ArtHistoryBrush};
    for (pictura::ToolId id : stamps) {
        f.frame.setActiveTool(id);
        f.tools->routeCanvasContextMenu(f.canvas, QPointF(2, 2), QPoint(10, 10));
        auto* picker = window_->findChild<pictura::BrushPresetPicker*>();
        QVERIFY(picker != nullptr);
        auto* paint = f.tools->optionsFor<pictura::PaintOptions>(id);
        QVERIFY(paint != nullptr);
        // Force a differing size so applying a preset is observable.
        paint->setSize(paint->size() == 7 ? 8 : 7);
        QSignalSpy sizeSpy(f.tools, &pictura::ToolController::brushSizeChanged);
        picker->choosePresetForTest(0);
        QVERIFY(sizeSpy.count() > 0);
        QCOMPARE(paint->size(), 5);
    }
}

PICTURA_QT_TEST_MAIN(CanvasContextMenusTest)
#include "tst_canvas_context_menus.moc"
