// View menu view-state wiring: Extras, Show, Show Extra Options, grid, pixel
// grid, layer edges, target path, selection edges, color samplers, slice
// commands and the View zoom presets.

#include <QtTest/QtTest>

#include "canvas_range.h"
#include "canvas_scrollbars.h"
#include "commands.h"
#include "image_view.h"
#include "options_bar.h"
#include "panels/numeric_field.h"
#include "panels/layers_panel.h"
#include "preferences_dialog.h"
#include "session.h"
#include "show_extras_dialog.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/selection_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"

#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QAction>
#include <QtGui/QScreen>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>

#include "frame.h"
#include "qt_test_support.h"

namespace {

using pictura::DocWindow;
using pictura::ImageView;
using pictura::PicturaMainWindow;
using pictura::PictureView;
using pictura::ShowExtrasDialog;

QAction* action(PicturaMainWindow& window, const char* id)
{
    window.registry()->refresh();
    return window.registry()->action(QString::fromLatin1(id));
}

bool dispatch(PicturaMainWindow& window, const char* id)
{
    return window.registry()->dispatch(QString::fromLatin1(id));
}

QList<ImageView*> canvases(PicturaMainWindow& window)
{
    QList<ImageView*> out;
    for (ImageView* canvas : window.findChildren<ImageView*>()) {
        if (canvas->hasDocument()) {
            out.append(canvas);
        }
    }
    return out;
}

pictura::CanvasScrollBars* hostOf(PicturaMainWindow& window, ImageView* view)
{
    for (auto* host : window.findChildren<pictura::CanvasScrollBars*>()) {
        if (host->view() == view) {
            return host;
        }
    }
    return nullptr;
}

bool openExtrasDialog(PicturaMainWindow& window,
                      const std::function<void(ShowExtrasDialog*)>& edit)
{
    bool opened = false;
    QTimer::singleShot(0, [&window, &opened, edit]() {
        auto* dialog = window.findChild<ShowExtrasDialog*>();
        if (!dialog) {
            return;
        }
        opened = true;
        edit(dialog);
    });
    return dispatch(window, pictura::command_ids::ViewShowExtraOptions) && opened;
}

void activateCombo(QComboBox* combo, int index)
{
    combo->setCurrentIndex(index);
    combo->activated(index);
}

QImage rotatedGridSample(bool pixelGrid, bool visible)
{
    ImageView canvas;
    canvas.resize(480, 240);
    canvas.show();
    QCoreApplication::processEvents();
    QImage image(480, 480, QImage::Format_RGB32);
    image.fill(Qt::white);
    canvas.setImage(image);
    const QPointF centre(240, 120);
    const double zoom = pixelGrid ? 6.0 : 1.0;
    canvas.setZoom(zoom, centre);
    canvas.setOffset(centre - QPointF(240, 240) * zoom);
    canvas.setRotation(90);
    canvas.setPixelGridVisible(pixelGrid && visible);
    canvas.setGrid(!pixelGrid && visible, Qt::black, 0, 24.0, 24.0, 1);
    // This strip maps outside the unrotated viewport but inside the document.
    return canvas.grab().toImage().copy(QRect(16, 16, 40, 120));
}

class ViewMenuTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void init();
    void cleanup();

    void defaultsAndPersistence();
    void extrasMembership();
    void extrasOptionsWindow();
    void selectionEdgesScope();
    void colorSamplers();
    void globalCommands();
    void gridOverlay();
    void gridPreferences();
    void pixelGrid();
    void rotatedGrids();
    void layerEdges();
    void targetPath();
    void shapeTargetPathFollowsMove();
    void shapeTargetPathFollowsActiveShape();
    void contentMoveLeavesOverlays();
    void slicesHiddenByDefault();
    void sliceVisibility();
    void sliceToolbarStyles();
    void sliceToolbarGuides();
    void sliceLock();
    void clearSlices();
    void countVisibility();
    void noteVisibility();
    void smartGuidesExtras();
    void guidesExtras();
    void zoomPresets();
    void printSizeMeasurements();

private:
    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
    std::unique_ptr<PicturaMainWindow> window_;
};

void ViewMenuTest::initTestCase()
{
    qputenv("PICTURA_EDITION", "extended");
}

void ViewMenuTest::cleanupTestCase()
{
    qunsetenv("PICTURA_EDITION");
}

void ViewMenuTest::init()
{
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->newDocument(QStringLiteral("ViewMenu"), 100, 100,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    window_->show();
    QCoreApplication::processEvents();
    window_->registry()->refresh();
}

void ViewMenuTest::cleanup()
{
    window_.reset();
    stateHome_.reset();
}

void ViewMenuTest::defaultsAndPersistence()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);

    QVERIFY(action(*window_, pictura::command_ids::ViewShowTargetPath)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowGrid)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowSlices)->isChecked());
    QVERIFY(action(*window_, pictura::command_ids::ViewExtras)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewLockSlices)->isChecked());
    QVERIFY(action(*window_, pictura::command_ids::View200)->isEnabled());
    QVERIFY(!action(*window_, "view.align"));
    QVERIFY(!action(*window_, "view.align.to"));

    QVERIFY(window_->newDocument(QStringLiteral("Second"), 50, 50,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    QCoreApplication::processEvents();
    const QList<ImageView*> all = canvases(*window_);
    QVERIFY(all.size() >= 2);
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowLayerEdges));
    for (ImageView* item : all) {
        QVERIFY(!item->layerEdgesVisibleForTest());
    }

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowSlices));
    for (ImageView* item : all) {
        QVERIFY(item->slicesVisibleForTest());
    }

    const int historyBefore = window_->activeView()->history_index();
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowGuides));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowGrid));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewExtras));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowSlices));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowNotes));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowCount));
    for (ImageView* item : all) {
        QVERIFY(!item->slicesVisibleForTest());
        QVERIFY(!item->notesVisibleForTest());
        QVERIFY(!item->countVisibleForTest());
    }
    QCOMPARE(window_->activeView()->history_index(), historyBefore);

    window_->saveSession();
    const pictura::SessionState stored = pictura::loadSession();
    QVERIFY(!stored.showLayerEdges);
    QVERIFY(!stored.guidesVisible);
    QVERIFY(stored.showGrid);
    QVERIFY(!stored.extras);
    QVERIFY(!stored.showSlices);
    QVERIFY(!stored.showNotes);
    QVERIFY(!stored.showCount);

    // A fresh window against the same state home is the restart.
    window_.reset();
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    window_->registry()->refresh();
    QVERIFY(action(*window_, pictura::command_ids::ViewShowGrid)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewExtras)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowSlices)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowNotes)->isChecked());
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowCount)->isChecked());
    QVERIFY(action(*window_, pictura::command_ids::ViewShowTargetPath)->isChecked());

    while (window_->documentCount() > 0) {
        QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));
    }
    window_->registry()->refresh();
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowGrid)->isEnabled());
    QVERIFY(!action(*window_, pictura::command_ids::View200)->isEnabled());
    const bool before = action(*window_, pictura::command_ids::ViewExtras)->isChecked();
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QCOMPARE(action(*window_, pictura::command_ids::ViewExtras)->isChecked(), before);

    QVERIFY(window_->newDocument(QStringLiteral("Later"), 40, 40,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    QCoreApplication::processEvents();
    QVERIFY(action(*window_, pictura::command_ids::ViewShowTargetPath)->isChecked());
    QVERIFY(!window_->imageView()->targetPathVisibleForTest()); // Extras is still off

    // Restore visible extras so the grid is a positive check on the new doc.
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewExtras));

    // A document held in flight receives the state when its canvas is built.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage seed(8, 8, QImage::Format_RGB32);
    seed.fill(Qt::red);
    const QString path = dir.filePath(QStringLiteral("late.png"));
    QVERIFY(seed.save(path));
    QVERIFY(window_->closeDocument(0, false));
    window_->setOpenDelayForTest(100);
    bool sawLoading = false;
    QObject alive;
    QTimer::singleShot(20, &alive, [&]() {
        if (window_->documentCount() > 0) {
            sawLoading = window_->isLoadingDocument(window_->documentCount() - 1);
            action(*window_, pictura::command_ids::ViewShowTargetPath)->trigger();
        }
    });
    QVERIFY(window_->openImagePath(path));
    QVERIFY(sawLoading);
    QTRY_VERIFY_WITH_TIMEOUT(window_->imageView() != nullptr, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(window_->imageView()->gridVisibleForTest(), 5000);
    QVERIFY(!window_->imageView()->targetPathVisibleForTest());
}

void ViewMenuTest::extrasMembership()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    bool gridFound = false;
    QVERIFY(openExtrasDialog(*window_, [&gridFound](ShowExtrasDialog* dialog) {
        auto* grid = dialog->findChild<QCheckBox*>(
            QStringLiteral("extrasOption_view.show.grid"));
        gridFound = grid != nullptr;
        if (grid) {
            grid->setChecked(false);
        }
        dialog->accept();
    }));
    QVERIFY(gridFound);

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowGrid));
    QVERIFY(canvas->gridVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(action(*window_, pictura::command_ids::ViewShowGuides)->isChecked());
    QVERIFY(!canvas->guidesVisible());
    QVERIFY(canvas->gridVisibleForTest());

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowAll));
    QVERIFY(action(*window_, pictura::command_ids::ViewExtras)->isChecked());
    QVERIFY(action(*window_, pictura::command_ids::ViewShowGrid)->isChecked());
    QVERIFY(canvas->gridVisibleForTest());

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowNone));
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowGrid)->isChecked());
    QVERIFY(!canvas->gridVisibleForTest());
    QVERIFY(!canvas->samplersVisibleForTest());
}

void ViewMenuTest::extrasOptionsWindow()
{
    QVERIFY(window_->registry()->isModal(
        QString::fromLatin1(pictura::command_ids::ViewShowExtraOptions)));
    int boxes = -1;
    bool gridFound = false;
    QVERIFY(openExtrasDialog(*window_, [&boxes, &gridFound](ShowExtrasDialog* dialog) {
        boxes = int(dialog->findChildren<QCheckBox*>().size());
        auto* grid = dialog->findChild<QCheckBox*>(
            QStringLiteral("extrasOption_view.show.grid"));
        gridFound = grid != nullptr;
        if (grid) {
            grid->setChecked(false);
        }
        dialog->accept();
    }));
    QCOMPARE(boxes, 10);
    QVERIFY(gridFound);
    window_->saveSession();
    QVERIFY(!pictura::loadSession().extrasMembers.contains(
        QString::fromLatin1(pictura::command_ids::ViewShowGrid)));

    bool slicesFound = false;
    QVERIFY(openExtrasDialog(*window_, [&slicesFound](ShowExtrasDialog* dialog) {
        auto* slices = dialog->findChild<QCheckBox*>(
            QStringLiteral("extrasOption_view.show.slices"));
        slicesFound = slices != nullptr;
        if (slices) {
            slices->setChecked(false);
        }
        dialog->reject();
    }));
    QVERIFY(slicesFound);
    window_->saveSession();
    QVERIFY(pictura::loadSession().extrasMembers.contains(
        QString::fromLatin1(pictura::command_ids::ViewShowSlices)));
}

void ViewMenuTest::selectionEdgesScope()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(view->select_rect(10, 10, 40, 40, QStringLiteral("new"), 0.0));
    window_->refresh();
    QVERIFY(canvas->selectionEdgesVisible());

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowSelectionEdges));
    QVERIFY(!canvas->selectionEdgesVisible());

    QVERIFY(pictura::begin_selection_move(*view));
    QVERIFY(pictura::preview_selection_move(*view, 4, 3));
    QVERIFY(pictura::commit_selection_move(*view));
    QVERIFY(!canvas->selectionEdgesVisible());
    QVERIFY(view->undo());
    QVERIFY(view->redo());
    QVERIFY(!canvas->selectionEdgesVisible());
    QVERIFY(view->select_rect(60, 60, 5, 5, QStringLiteral("add"), 0.0));
    QVERIFY(!canvas->selectionEdgesVisible());

    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools && tools->beginTransformSelection());
    QVERIFY(canvas->hasSelectionPreviewForTest());
    QVERIFY(!canvas->selectionPreviewVisible());
    tools->cancelFreeTransform();

    QVERIFY(pictura::quick_mask_set(*view, true));
    QVERIFY(!canvas->selectionEdgesVisible());
    QVERIFY(pictura::quick_mask_set(*view, false));
    QVERIFY(!canvas->selectionEdgesVisible());
    QVERIFY(view->invert_selection());
    QVERIFY(!canvas->selectionEdgesVisible());

    QVERIFY(view->modify_selection(QStringLiteral("expand"), 1.0));
    window_->refresh();
    QVERIFY(!canvas->selectionEdgesVisible());

    pictura::add_user_slice(*view, 0, 0, 10, 10);
    view->undo();
    window_->refresh();
    QVERIFY(!canvas->selectionEdgesVisible());

    view->deselect();
    QVERIFY(!canvas->selectionEdgesVisible());
    view->select_all();
    window_->refresh();
    QVERIFY(canvas->selectionEdgesVisible());

    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->selectionEdgesVisible());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->selectionEdgesVisible());

    QVERIFY(window_->newDocument(QStringLiteral("Second"), 40, 40,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    PictureView* second = window_->activeView();
    second->select_all();
    window_->refresh();
    dispatch(*window_, pictura::command_ids::ViewShowSelectionEdges);
    QVERIFY(!window_->imageView()->selectionEdgesVisible());
    window_->setActiveDocumentIndex(0);
    QVERIFY(!window_->imageView()->selectionEdgesVisible());
    window_->setActiveDocumentIndex(1);
    QVERIFY(!window_->imageView()->selectionEdgesVisible());
    QVERIFY(view->select_rect(15, 15, 35, 35, QStringLiteral("new"), 0.0));
    for (ImageView* item : canvases(*window_)) {
        QVERIFY(item->selectionEdgesVisible());
    }
}

void ViewMenuTest::colorSamplers()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(pictura::add_marker(*view, 0, 10, 10) >= 0);
    QVERIFY(pictura::add_marker(*view, 0, 20, 20) >= 0);
    window_->refresh();
    QCOMPARE(canvas->samplerOverlayCountForTest(), 2);

    dispatch(*window_, pictura::command_ids::ViewShowNone);
    QVERIFY(!canvas->samplersVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewShowAll);
    QVERIFY(canvas->samplersVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->samplersVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->samplersVisibleForTest());
}

void ViewMenuTest::globalCommands()
{
    {
        pictura::test::ScopedStateHome legacyHome;
        QVERIFY(legacyHome.isValid());
        QVERIFY(pictura::saveSession(pictura::SessionState{}));
        QVERIFY(!pictura::loadSession().extrasMembersSet);
    }
    while (window_->documentCount() > 0) {
        QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));
    }
    window_->registry()->refresh();
    QVERIFY(action(*window_, pictura::command_ids::ViewShowExtraOptions)->isEnabled());
    QVERIFY(action(*window_, pictura::command_ids::ViewLockSlices)->isEnabled());
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowGrid)->isEnabled());

    bool opened = false;
    QTimer::singleShot(0, [&]() {
        if (auto* dialog = window_->findChild<ShowExtrasDialog*>()) {
            opened = true;
            dialog->reject();
        }
    });
    dispatch(*window_, pictura::command_ids::ViewShowExtraOptions);
    QVERIFY(opened);

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    QVERIFY(action(*window_, pictura::command_ids::ViewLockSlices)->isChecked());
    if (auto* tools = window_->findChild<pictura::ToolController*>()) {
        QVERIFY(tools->slicesLockedForTest());
    }
    window_->saveSession();
    QVERIFY(pictura::loadSession().lockSlices);
}

void ViewMenuTest::gridOverlay()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(std::abs(pictura::document_ppi(*view) - 72.0) < 0.01);
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowGrid));
    QVERIFY(canvas->gridVisibleForTest());
    QVERIFY(std::abs(canvas->gridEveryXForTest() - 72.0) < 0.01);
    QVERIFY(std::abs(canvas->gridEveryYForTest() - 72.0) < 0.01);
    QCOMPARE(canvas->gridSubdivisionsForTest(), 4);
    QCOMPARE(canvas->gridStyleForTest(), 0);
    QVERIFY(pictura::image_size_apply(*view, QString(), 100, 100, 144.0, false));
    QCOMPARE(canvas->gridEveryXForTest(), 144.0);

    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->gridVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->gridVisibleForTest());
    QVERIFY(window_->newDocument(QStringLiteral("Later"), 100, 60,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    QVERIFY(window_->imageView()->gridVisibleForTest());
    QCOMPARE(window_->imageView()->gridEveryXForTest(), 72.0);
}

void ViewMenuTest::gridPreferences()
{
    window_->showPreferences(pictura::PreferencesDialog::kGuides);
    QCoreApplication::processEvents();
    auto* dialog = window_->findChild<pictura::PreferencesDialog*>();
    QVERIFY(dialog != nullptr);
    auto* color = dialog->findChild<QComboBox*>(QStringLiteral("preferencesGridColor"));
    auto* style = dialog->findChild<QComboBox*>(QStringLiteral("preferencesGridStyle"));
    auto* unit = dialog->findChild<QComboBox*>(QStringLiteral("preferencesGridUnit"));
    auto* every = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("preferencesGridEvery"));
    auto* subdivisions =
        dialog->findChild<QSpinBox*>(QStringLiteral("preferencesGridSubdivisions"));
    QVERIFY(color && style && unit && every && subdivisions);
    QVERIFY(color->isEnabled());
    QVERIFY(style->isEnabled());
    QVERIFY(unit->isEnabled());
    QVERIFY(every->isEnabled());
    QVERIFY(subdivisions->isEnabled());

    activateCombo(color, 5); // Magenta
    QTimer::singleShot(0, dialog, []() {
        if (auto* picker = qobject_cast<QColorDialog*>(QApplication::activeModalWidget())) {
            picker->reject();
        }
    });
    activateCombo(color, color->count() - 1);
    QCOMPARE(color->currentIndex(), 5);
    activateCombo(style, 2); // Dots
    activateCombo(unit, 6);  // Percent
    every->setValue(25.0);
    subdivisions->setValue(5);
    window_->saveSession();
    const pictura::SessionState state = pictura::loadSession();
    QCOMPARE(state.gridStyle, 2);
    QCOMPARE(state.gridUnit, 6);
    QVERIFY(std::abs(state.gridEvery - 25.0) < 0.01);
    QCOMPARE(state.gridSubdivisions, 5);
    QCOMPARE(state.gridColor, QStringLiteral("#ff4aff"));

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowGrid));
    ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    QVERIFY(std::abs(canvas->gridEveryXForTest() - 25.0) < 0.01);
    QVERIFY(std::abs(canvas->gridEveryYForTest() - 25.0) < 0.01);
    QCOMPARE(canvas->gridStyleForTest(), 2);
    QVERIFY(window_->activeView()->resize_image(QStringLiteral("nearest"), 400, 200));
    QCOMPARE(canvas->gridEveryXForTest(), 100.0);
    QCOMPARE(canvas->gridEveryYForTest(), 50.0);
}

void ViewMenuTest::pixelGrid()
{
    ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    canvas->setZoom(5.0, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    QVERIFY(!canvas->pixelGridShownForTest());
    canvas->setZoom(6.0, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    QVERIFY(canvas->pixelGridShownForTest());

    dispatch(*window_, pictura::command_ids::ViewShowPixelGrid);
    QVERIFY(!canvas->pixelGridShownForTest());
    dispatch(*window_, pictura::command_ids::ViewShowPixelGrid);
    QVERIFY(canvas->pixelGridShownForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->pixelGridShownForTest());
}

void ViewMenuTest::rotatedGrids()
{
    QVERIFY(rotatedGridSample(false, true) != rotatedGridSample(false, false));
    QVERIFY(rotatedGridSample(true, true) != rotatedGridSample(true, false));
}

void ViewMenuTest::layerEdges()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    window_->refresh();
    QVERIFY(canvas->layerEdgesForTest().width() > 0);

    const int added = view->add_layer(0);
    QVERIFY(added >= 0);
    view->set_active_layer(QString::number(added));
    window_->refresh();
    QVERIFY(canvas->layerEdgesForTest().isEmpty());
    QVERIFY(view->begin_paint(0xffff0000u, 0xffffffffu, 8, 100, 100, 0, 100, 100, 25,
                              QStringLiteral("normal"), false, false));
    QVERIFY(view->paint_dab(30, 40, 1.0));
    QVERIFY(view->end_paint());
    const QRectF painted = canvas->layerEdgesForTest();
    QVERIFY(painted.contains(QPointF(30, 40)));
    QVERIFY(painted.width() < view->document_width());

    view->set_active_layer(QStringLiteral("0"));
    window_->refresh();
    QVERIFY(canvas->layerEdgesForTest().width() > 0);

    pictura::add_user_slice(*view, 0, 0, 10, 10);
    window_->refresh();
    QVERIFY(canvas->layerEdgesForTest().width() > 0);

    // A shape layer's edge follows the outline when the Move tool moves it.
    pictura::ShapeSpec shape{};
    shape.kind = 0;
    shape.boxed = true;
    shape.x0 = 10;
    shape.y0 = 10;
    shape.x1 = 30;
    shape.y1 = 30;
    const QString shapePath = pictura::shape_add_layer(*view, shape, 0xffff0000u);
    QVERIFY(!shapePath.isEmpty());
    view->set_active_layer(shapePath);
    window_->refresh();
    const QRectF before = canvas->layerEdgesForTest();
    QVERIFY(before.contains(QPointF(20, 20)));
    QVERIFY(view->begin_move_preview());
    canvas->beginMovePreview(QImage(), QImage(), QPointF(), 1.0, std::nullopt, 1, QImage(),
                             std::nullopt, 1, true);
    canvas->setMovePreviewDelta(QPointF(40, 20));
    QCOMPARE(canvas->layerEdgesForTest().topLeft(), before.topLeft() + QPointF(40, 20));
    // A deferred commit keeps the preview after the document moved; the outline
    // refresh lands at the old outline plus the delta and must not add it again.
    canvas->setLayerEdges(before.translated(QPointF(40, 20)));
    QCOMPARE(canvas->layerEdgesForTest().topLeft(), before.topLeft() + QPointF(40, 20));
    canvas->endMovePreview();
    QVERIFY(view->commit_move(40, 20));
    QCoreApplication::processEvents();
    window_->refresh();
    QCOMPARE(canvas->layerEdgesForTest().topLeft(), before.topLeft() + QPointF(40, 20));
}

void ViewMenuTest::targetPath()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    pictura::path_append_corner(*view, 10, 10, false);
    pictura::path_commit_anchor(*view);
    pictura::path_append_corner(*view, 50, 10, false);
    pictura::path_commit_anchor(*view);
    pictura::path_finish(*view);
    window_->refresh();
    QVERIFY(!canvas->targetPathOverlayForTest().curve.isEmpty());
    QCOMPARE(canvas->pathOverlayAnchorCountForTest(), 0);
    const QPainterPath original = canvas->targetPathOverlayForTest().curve;
    const int originalPath = pictura::paths_save_work(*view, QStringLiteral("Original"));
    QVERIFY(originalPath >= 0);
    QVERIFY(pictura::paths_new(*view, QStringLiteral("Other")) >= 0);
    QVERIFY(canvas->targetPathOverlayForTest().curve.isEmpty());
    QVERIFY(pictura::path_append_corner(*view, 15, 30, false));
    pictura::path_commit_anchor(*view);
    QVERIFY(pictura::path_append_corner(*view, 40, 50, false));
    pictura::path_commit_anchor(*view);
    pictura::path_finish(*view);
    const QPainterPath other = canvas->targetPathOverlayForTest().curve;
    QVERIFY(!other.isEmpty() && other != original);
    QVERIFY(pictura::paths_set_active(*view, originalPath));
    QCOMPARE(canvas->targetPathOverlayForTest().curve, original);

    dispatch(*window_, pictura::command_ids::ViewShowTargetPath);
    QVERIFY(!canvas->targetPathVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewShowTargetPath);
    QVERIFY(canvas->targetPathVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->targetPathVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);

    window_->setActiveTool(pictura::ToolId::Pen);
    QCoreApplication::processEvents();
    QVERIFY(!canvas->targetPathVisibleForTest());
    QCOMPARE(canvas->pathOverlayAnchorCountForTest(), 2);
    QVERIFY(dispatch(*window_, "window.arrange.new.window.for.file"));
    const int document = window_->activeDocumentIndex();
    QCOMPARE(window_->windowCountForTest(document), 2);
    ImageView* second = window_->windowCanvasForTest(document, 1);
    QVERIFY(second && second != canvas);
    for (ImageView* item : {canvas, second}) {
        QCOMPARE(item->targetPathVisibleForTest(), item != window_->imageView());
    }
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewExtras));
    for (ImageView* item : {canvas, second}) {
        QVERIFY(!item->targetPathVisibleForTest());
        QVERIFY(!item->pathOverlayVisibleForTest());
    }
}

void ViewMenuTest::shapeTargetPathFollowsMove()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);

    pictura::ShapeSpec spec{};
    spec.kind = 0;
    spec.boxed = true;
    spec.x0 = 10;
    spec.y0 = 10;
    spec.x1 = 30;
    spec.y1 = 30;
    const QString path = pictura::shape_add_layer(*view, spec, 0xffff0000u);
    QVERIFY(!path.isEmpty());
    view->set_active_layer(path);
    window_->refresh();
    QVERIFY(!canvas->targetPathOverlayForTest().curve.isEmpty());
    const QRectF before = canvas->targetPathOverlayForTest().curve.boundingRect();
    QVERIFY(before.contains(QPointF(20, 20)));

    QVERIFY(view->begin_move_preview());
    canvas->beginMovePreview(QImage(), QImage(), QPointF(), 1.0, std::nullopt, 1, QImage(),
                             std::nullopt, 1, true);
    canvas->setMovePreviewDelta(QPointF(40, 20));
    const QPointF expected = before.topLeft() + QPointF(40, 20);
    const auto near = [](const QPointF& actual, const QPointF& want) {
        return qAbs(actual.x() - want.x()) < 0.01 && qAbs(actual.y() - want.y()) < 0.01;
    };
    const QPointF during = canvas->targetPathCurveForTest().boundingRect().topLeft();
    QVERIFY2(near(during, expected),
             qPrintable(QStringLiteral("during %1,%2 expected %3,%4")
                            .arg(during.x())
                            .arg(during.y())
                            .arg(expected.x())
                            .arg(expected.y())));
    canvas->endMovePreview();
    QVERIFY(view->commit_move(40, 20));
    QCoreApplication::processEvents();
    const QPointF moved = canvas->targetPathOverlayForTest().curve.boundingRect().topLeft();
    QVERIFY2(near(moved, expected),
             qPrintable(QStringLiteral("moved %1,%2 expected %3,%4")
                            .arg(moved.x())
                            .arg(moved.y())
                            .arg(expected.x())
                            .arg(expected.y())));
}

void ViewMenuTest::shapeTargetPathFollowsActiveShape()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view && canvas && panel);

    const auto addShape = [view](int x, int y) {
        pictura::ShapeSpec spec{};
        spec.kind = 0;
        spec.boxed = true;
        spec.x0 = x;
        spec.y0 = y;
        spec.x1 = x + 20;
        spec.y1 = y + 20;
        return pictura::shape_add_layer(*view, spec, 0xffff0000u);
    };
    const QString first = addShape(10, 10);
    const QString second = addShape(60, 60);
    QVERIFY(!first.isEmpty() && !second.isEmpty());
    QCoreApplication::processEvents();

    const auto near = [](const QPointF& actual, const QPointF& want) {
        return qAbs(actual.x() - want.x()) < 0.01 && qAbs(actual.y() - want.y()) < 0.01;
    };

    panel->selectPaths({first}, first);
    window_->refresh();
    QVERIFY(near(canvas->targetPathOverlayForTest().curve.boundingRect().topLeft(),
                 QPointF(10, 10)));
    QVERIFY(near(canvas->layerEdgesForTest().topLeft(), QPointF(10, 10)));

    // Selecting another shape moves the target path and layer edges before any
    // document edit.
    panel->selectPaths({second}, second);
    QCoreApplication::processEvents();
    QVERIFY2(near(canvas->targetPathOverlayForTest().curve.boundingRect().topLeft(),
                  QPointF(60, 60)),
             "the target path follows the active shape");
    QVERIFY2(near(canvas->layerEdgesForTest().topLeft(), QPointF(60, 60)),
             "the layer edges follow the active shape");

    // A drag of that shape carries its own path and edges, not the previous
    // layer's.
    QVERIFY(view->begin_move_preview());
    canvas->beginMovePreview(QImage(), QImage(), QPointF(), 1.0, std::nullopt, 1, QImage(),
                             std::nullopt, 1, true);
    canvas->setMovePreviewDelta(QPointF(-10, 5));
    QVERIFY2(near(canvas->targetPathCurveForTest().boundingRect().topLeft(), QPointF(50, 65)),
             "the dragged shape's target path follows the preview");
    QVERIFY2(near(canvas->layerEdgesForTest().topLeft(), QPointF(50, 65)),
             "the dragged shape's layer edges follow the preview");
    canvas->endMovePreview();
    view->end_move_preview();
}

void ViewMenuTest::contentMoveLeavesOverlays()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);

    pictura::ShapeSpec spec{};
    spec.kind = 0;
    spec.boxed = true;
    spec.x0 = 10;
    spec.y0 = 10;
    spec.x1 = 30;
    spec.y1 = 30;
    const QString path = pictura::shape_add_layer(*view, spec, 0xffff0000u);
    QVERIFY(!path.isEmpty());
    view->set_active_layer(path);
    window_->refresh();
    const QRectF edges = canvas->layerEdgesForTest();
    const QRectF target = canvas->targetPathOverlayForTest().curve.boundingRect();
    QVERIFY(!edges.isNull() && !target.isNull());

    // The selection-content move preview uses the default (movesLayer false),
    // so the document overlays stay at their committed positions.
    canvas->beginMovePreview(QImage(), QImage(), QPointF(), 1.0, std::nullopt, 1, QImage(),
                             std::nullopt, 1);
    canvas->setMovePreviewDelta(QPointF(40, 20));
    QCOMPARE(canvas->layerEdgesForTest(), edges);
    QCOMPARE(canvas->targetPathCurveForTest().boundingRect().topLeft(), target.topLeft());
    canvas->endMovePreview();
}

void ViewMenuTest::slicesHiddenByDefault()
{
    ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    window_->setActiveTool(pictura::ToolId::Move);
    window_->refresh();
    QVERIFY(!action(*window_, pictura::command_ids::ViewShowSlices)->isChecked());
    QVERIFY(!canvas->slicesVisibleForTest());

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowSlices));
    QVERIFY(action(*window_, pictura::command_ids::ViewShowSlices)->isChecked());
    QVERIFY(canvas->slicesVisibleForTest());
    QCOMPARE(canvas->sliceOverlayCountForTest(), 1);
}

void ViewMenuTest::sliceVisibility()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(pictura::add_user_slice(*view, 0, 0, 32, 24) >= 0);
    window_->setActiveTool(pictura::ToolId::Move);
    window_->refresh();
    QVERIFY(!canvas->slicesVisibleForTest());
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewShowSlices));
    QVERIFY(canvas->slicesVisibleForTest());
    QVERIFY(canvas->sliceOverlayCountForTest() > 0);

    dispatch(*window_, pictura::command_ids::ViewShowSlices);
    QVERIFY(!canvas->slicesVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewShowSlices);
    QVERIFY(canvas->slicesVisibleForTest());

    dispatch(*window_, pictura::command_ids::ViewShowSlices);
    window_->setActiveTool(pictura::ToolId::Slice);
    QCoreApplication::processEvents();
    QVERIFY(canvas->slicesVisibleForTest());
    window_->setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    QVERIFY(!canvas->slicesVisibleForTest());
    window_->saveSession();
    QVERIFY(!pictura::loadSession().showSlices);
}

void ViewMenuTest::sliceToolbarStyles()
{
    window_->setActiveTool(pictura::ToolId::Slice);
    auto* options = window_->findChild<pictura::OptionsBar*>();
    auto* canvas = window_->imageView();
    auto* view = window_->activeView();
    QVERIFY(options && canvas && view);
    auto* page = options->pageForTest(pictura::ToolId::Slice);
    QVERIFY(page);
    auto* style = page->findChild<QComboBox*>(QStringLiteral("optionsSliceStyle"));
    auto* ratioW = page->findChild<pictura::NumericField*>(QStringLiteral("optionsSliceRatioWidth"));
    auto* width = page->findChild<pictura::NumericField*>(QStringLiteral("optionsSliceWidth"));
    auto* height = page->findChild<pictura::NumericField*>(QStringLiteral("optionsSliceHeight"));
    QVERIFY(style && ratioW && width && height);
    QCOMPARE(style->currentText(), QStringLiteral("Normal"));
    QVERIFY(!width->isEnabled());
    if (action(*window_, pictura::command_ids::ViewSnap)->isChecked()) {
        QVERIFY(dispatch(*window_, pictura::command_ids::ViewSnap));
    }
    const auto drag = [canvas](const QPointF& from, const QPointF& to) {
        canvas->mousePressed(from, Qt::LeftButton, Qt::NoModifier);
        canvas->mouseMoved(to);
        canvas->mouseReleased(to);
    };
    const auto rectAt = [view](int index) {
        const auto fields = pictura::resolved_slice_fields(*view);
        for (std::size_t offset = 0; offset + 5 < fields.size(); offset += 6) {
            if (fields[offset + 5] == index) {
                return QRect(fields[offset], fields[offset + 1], fields[offset + 2], fields[offset + 3]);
            }
        }
        return QRect();
    };
    const int history = view->history_index();
    drag(QPointF(12, 12), QPointF(34, 30));
    QCOMPARE(rectAt(0), QRect(12, 12, 22, 18));
    QCOMPARE(view->history_index(), history + 1);
    drag(QPointF(42, 42), QPointF(42, 42));
    QCOMPARE(view->history_index(), history + 1);
    QVERIFY(view->undo());
    QCOMPARE(pictura::user_slice_count(*view), 0);
    drag(QPointF(12, 12), QPointF(34, 30));

    const auto enterDimension = [](pictura::NumericField* field, int value) {
        auto* editor = field->findChild<QLineEdit*>();
        if (!editor || !editor->isEnabled()) {
            return false;
        }
        editor->clear();
        QTest::keyClicks(editor, QString::number(value));
        QTest::keyClick(editor, Qt::Key_Return);
        return field->value() == value;
    };

    style->setCurrentIndex(1);
    QVERIFY(ratioW->isEnabled());
    QVERIFY(enterDimension(ratioW, 2));
    drag(QPointF(50, 20), QPointF(70, 32));
    QCOMPARE(rectAt(1), QRect(50, 20, 24, 12));

    style->setCurrentIndex(2);
    QVERIFY(enterDimension(width, 18));
    QVERIFY(enterDimension(height, 23));
    drag(QPointF(25, 55), QPointF(25, 55));
    QCOMPARE(rectAt(2), QRect(25, 55, 18, 23));
}

void ViewMenuTest::sliceToolbarGuides()
{
    auto* view = window_->activeView();
    auto* options = window_->findChild<pictura::OptionsBar*>();
    QVERIFY(view && options);
    window_->setActiveTool(pictura::ToolId::Slice);
    auto* button = options->findChild<QPushButton*>(QStringLiteral("optionsSlicesFromGuides"));
    QVERIFY(button);
    QVERIFY(!button->isEnabled());
    QVERIFY(pictura::add_user_slice(*view, 10, 10, 15, 20) >= 0);
    QVERIFY(pictura::add_guide(*view, true, 30.0) >= 0);
    QVERIFY(pictura::add_guide(*view, false, 60.0) >= 0);
    window_->refresh();
    QVERIFY(button->isEnabled());
    const int history = view->history_index();
    const auto previous = pictura::resolved_slice_fields(*view);
    button->click();
    QCOMPARE(view->history_index(), history + 1);
    QCOMPARE(pictura::user_slice_count(*view), 4);
    const auto grid = pictura::resolved_slice_fields(*view);
    QCOMPARE(grid.size(), std::size_t(24));
    QCOMPARE(QRect(grid[0], grid[1], grid[2], grid[3]), QRect(0, 0, 30, 60));
    QCOMPARE(QRect(grid[18], grid[19], grid[20], grid[21]), QRect(30, 60, 70, 40));
    QVERIFY(view->undo());
    QCOMPARE(pictura::user_slice_count(*view), 1);
    const auto restored = pictura::resolved_slice_fields(*view);
    QVERIFY(std::equal(restored.begin(), restored.end(), previous.begin(), previous.end()));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    QVERIFY(!button->isEnabled());
}

void ViewMenuTest::sliceLock()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(pictura::add_user_slice(*view, 0, 0, 32, 24) >= 0);
    window_->setActiveTool(pictura::ToolId::SliceSelect);
    canvas->mousePressed(QPointF(16, 12), Qt::LeftButton, 0);
    canvas->mouseReleased(QPointF(16, 12));
    QVERIFY(canvas->sliceOverlayHasSelectionForTest());
    const auto beforeDrag = pictura::resolved_slice_fields(*view);
    const int history = view->history_index();
    canvas->mousePressed(QPointF(16, 12), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(27, 31));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    canvas->mouseReleased(QPointF(27, 31));
    canvas->mousePressed(QPointF(16, 12), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(27, 31));
    canvas->mouseReleased(QPointF(27, 31));
    canvas->mousePressed(QPointF(32, 12), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(40, 12));
    canvas->mouseReleased(QPointF(40, 12));
    QTest::keyClick(canvas, Qt::Key_Delete);
    const auto afterDrag = pictura::resolved_slice_fields(*view);
    QCOMPARE(afterDrag.size(), beforeDrag.size());
    QVERIFY(std::equal(afterDrag.begin(), afterDrag.end(), beforeDrag.begin()));
    QCOMPARE(view->history_index(), history);
    QVERIFY(canvas->slicesVisibleForTest());
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    canvas->mousePressed(QPointF(32, 12), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(40, 12));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    canvas->mouseReleased(QPointF(40, 12));
    QCOMPARE(view->history_index(), history);
    window_->setActiveTool(pictura::ToolId::Slice);
    const int beforeCount = pictura::user_slice_count(*view);
    const int beforeHistory = view->history_index();

    canvas->mousePressed(QPointF(60, 60), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(80, 80));
    QVERIFY(canvas->sliceDragVisibleForTest());
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewLockSlices));
    QVERIFY(!canvas->sliceDragVisibleForTest());
    canvas->mouseReleased(QPointF(80, 80));
    canvas->mousePressed(QPointF(60, 60), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(80, 80));
    canvas->mouseReleased(QPointF(80, 80));
    QCOMPARE(pictura::user_slice_count(*view), beforeCount);
    QCOMPARE(view->history_index(), beforeHistory);

    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    using Phase = pictura::ToolController::CanvasBrushPhase;
    QList<Phase> phases;
    tools->setCanvasBrush([&phases](Phase phase, const QPointF&, Qt::KeyboardModifiers) {
        phases.append(phase);
    });
    canvas->mousePressed(QPointF(60, 60), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(80, 80));
    canvas->mouseReleased(QPointF(80, 80));
    tools->setCanvasBrush({});
    QVERIFY((phases == QList<Phase>{Phase::Press, Phase::Drag, Phase::Release}));

    dispatch(*window_, pictura::command_ids::ViewLockSlices);
    canvas->mousePressed(QPointF(60, 60), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(80, 80));
    canvas->mouseReleased(QPointF(80, 80));
    QVERIFY(pictura::user_slice_count(*view) > beforeCount);
    QVERIFY(view->history_index() > beforeHistory);

    dispatch(*window_, pictura::command_ids::ViewLockSlices);
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewClearSlices));
    QCOMPARE(pictura::user_slice_count(*view), 0);
    window_->saveSession();
    QVERIFY(pictura::loadSession().lockSlices);
    window_.reset();
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ && window_->newDocument(QStringLiteral("Restart"), 100, 100,
                                            QStringLiteral("rgb"), 8, QStringLiteral("white")));
    QVERIFY(action(*window_, pictura::command_ids::ViewLockSlices)->isChecked());
    window_->setActiveTool(pictura::ToolId::Slice);
    canvas = window_->imageView();
    QVERIFY(canvas);
    canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(25, 25));
    canvas->mouseReleased(QPointF(25, 25));
    QCOMPARE(pictura::user_slice_count(*window_->activeView()), 0);
}

void ViewMenuTest::clearSlices()
{
    PictureView* view = window_->activeView();
    QVERIFY(view);
    QVERIFY(pictura::add_user_slice(*view, 0, 0, 20, 20) >= 0);
    QVERIFY(pictura::add_user_slice(*view, 30, 30, 20, 20) >= 0);
    QCOMPARE(pictura::user_slice_count(*view), 2);
    const int before = view->history_index();

    QVERIFY(dispatch(*window_, pictura::command_ids::ViewClearSlices));
    QCOMPARE(pictura::user_slice_count(*view), 0);
    QCOMPARE(view->history_index(), before + 1);
    QCOMPARE(view->history_label(before + 1), QStringLiteral("Clear Slices"));
    QCOMPARE(pictura::slice_count(*view), 1);
    QVERIFY(!action(*window_, pictura::command_ids::ViewClearSlices)->isEnabled());

    QVERIFY(view->undo());
    QCOMPARE(pictura::user_slice_count(*view), 2);

    while (window_->documentCount() > 0) {
        QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));
    }
    window_->registry()->refresh();
    QVERIFY(!action(*window_, pictura::command_ids::ViewClearSlices)->isEnabled());
}

void ViewMenuTest::countVisibility()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(pictura::count_add_mark(*view, 10, 10) >= 0);
    window_->setActiveTool(pictura::ToolId::Move);
    window_->refresh();
    QVERIFY(canvas->countVisibleForTest());
    QVERIFY(canvas->countOverlayCountForTest() > 0);

    dispatch(*window_, pictura::command_ids::ViewShowCount);
    QVERIFY(!canvas->countVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewShowCount);
    QVERIFY(canvas->countVisibleForTest());

    window_->setActiveTool(pictura::ToolId::Count);
    QCoreApplication::processEvents();
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->countVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->countVisibleForTest());
}

void ViewMenuTest::noteVisibility()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(pictura::add_marker(*view, 1, 10, 10) >= 0);
    window_->setActiveTool(pictura::ToolId::Move);
    window_->refresh();
    QVERIFY(canvas->notesVisibleForTest());
    QVERIFY(canvas->noteOverlayCountForTest() > 0);

    dispatch(*window_, pictura::command_ids::ViewShowNotes);
    QVERIFY(!canvas->notesVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewShowNotes);
    QVERIFY(canvas->notesVisibleForTest());

    window_->setActiveTool(pictura::ToolId::Note);
    QCoreApplication::processEvents();
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->notesVisibleForTest());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->notesVisibleForTest());
}

void ViewMenuTest::smartGuidesExtras()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(canvas->smartGuidesEnabled());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->smartGuidesEnabled());
    QVERIFY(action(*window_, pictura::command_ids::ViewShowSmartGuides)->isChecked());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->smartGuidesEnabled());
}

void ViewMenuTest::guidesExtras()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    QVERIFY(pictura::add_guide(*view, true, 20) >= 0);
    window_->refresh();
    QVERIFY(canvas->guidesVisible());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->guidesVisible());
    QVERIFY(action(*window_, pictura::command_ids::ViewShowGuides)->isChecked());
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(canvas->guidesVisible());

    dispatch(*window_, pictura::command_ids::ViewShowGuides);
    dispatch(*window_, pictura::command_ids::ViewExtras);
    QVERIFY(!canvas->guidesVisible());
    const int before = pictura::guide_count(*view);
    if (auto* host = hostOf(*window_, canvas)) {
        host->guideDropped(true, 30.0);
    }
    QCoreApplication::processEvents();
    QVERIFY(action(*window_, pictura::command_ids::ViewShowGuides)->isChecked());
    QVERIFY(action(*window_, pictura::command_ids::ViewExtras)->isChecked());
    QVERIFY(canvas->guidesVisible());
    QVERIFY(pictura::guide_count(*view) > before);
}

void ViewMenuTest::printSizeMeasurements()
{
    using pictura::printSizeZoom;
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    QCOMPARE(printSizeZoom(300.0, 120.0, 96.0).value_or(0.0), 0.4);
    for (double invalid : {0.0, -1.0, nan, inf}) {
        QCOMPARE(printSizeZoom(300.0, invalid, 150.0).value_or(0.0), 0.5);
        QVERIFY(!printSizeZoom(300.0, invalid, invalid));
    }

    ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    const double zoom = canvas->zoom();
    QSignalSpy changed(canvas, &ImageView::zoomChanged);
    for (double invalid : {0.0, -1.0, nan, inf}) {
        canvas->printSize(invalid);
        QCOMPARE(canvas->zoom(), zoom);
    }
    QVERIFY(changed.isEmpty());
}

void ViewMenuTest::zoomPresets()
{
    PictureView* view = window_->activeView();
    ImageView* canvas = window_->imageView();
    QVERIFY(view && canvas);
    canvas->setZoom(0.5, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    QVERIFY(dispatch(*window_, pictura::command_ids::View200));
    QVERIFY(std::abs(canvas->zoom() - 2.0) < 1e-6);

    QVERIFY(canvas->screen());
    double dpi = canvas->screen()->physicalDotsPerInch();
    if (!std::isfinite(dpi) || dpi <= 0.0) {
        dpi = canvas->screen()->logicalDotsPerInch();
    }
    const auto expectedZoom = [&](double ppi) {
        return std::isfinite(dpi) && dpi > 0.0 ? std::clamp(dpi / ppi, 0.01, 32.0) : canvas->zoom();
    };
    QCOMPARE(pictura::document_ppi(*view), 72.0);
    const double at72 = expectedZoom(72.0);
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewPrintSize));
    QCOMPARE(canvas->zoom(), at72);
    QVERIFY(pictura::image_size_apply(*view, QString(), 100, 100, 300.0, false));
    const double at300 = expectedZoom(300.0);
    QVERIFY(dispatch(*window_, pictura::command_ids::ViewPrintSize));
    QCOMPARE(canvas->zoom(), at300);

    while (window_->documentCount() > 0) {
        QVERIFY(window_->closeDocument(window_->activeDocumentIndex(), false));
    }
    window_->registry()->refresh();
    QVERIFY(!action(*window_, pictura::command_ids::View200)->isEnabled());
    QVERIFY(!action(*window_, pictura::command_ids::ViewPrintSize)->isEnabled());
    QVERIFY(window_->activeView() == nullptr);
}

} // namespace

PICTURA_QT_TEST_MAIN(ViewMenuTest)
#include "tst_view_menu.moc"
