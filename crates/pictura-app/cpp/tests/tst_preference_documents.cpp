// The preferences that change documents: Auto-Update Open Documents, the two
// Place options, the pixel-grid snap and Image Previews, driven through the
// Preferences dialog.

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QStatusBar>

#include "api/document_api.h"
#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_api.h"
#include "api/transform_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "frame_place.h"
#include "image_view.h"
#include "preferences.h"
#include "preferences_dialog.h"
#include "save_options_dialog.h"
#include "selftest_paint_fixture.h"
#include "snap.h"

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using pictura::PictureView;
using pictura::PreferencesDialog;

QImage filled(const QColor& color, int width = 100, int height = 100)
{
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(color);
    return image;
}

bool whole(double value) { return std::abs(value - std::round(value)) < 1e-3; }

bool whole(const QPolygonF& polygon)
{
    return std::all_of(polygon.cbegin(), polygon.cend(),
                       [](const QPointF& p) { return whole(p.x()) && whole(p.y()); });
}

// Whether the PSD at `path` holds the thumbnail resource, 1036.
bool hasThumbnail(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) && file.readAll().contains(QByteArray("8BIM\x04\x0c", 6));
}

int revertStates(const PictureView& view)
{
    int count = 0;
    for (int i = 0; i < view.history_count(); ++i) {
        count += view.history_label(i) == QLatin1String("Revert") ? 1 : 0;
    }
    return count;
}

} // namespace

class PreferenceDocumentsTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void settingsSurviveARestart();
    void aCleanDocumentFollowsItsFile();
    void aFileChangedWhileOpeningIsUpdated();
    void unsavedChangesAreKept();
    void savingDoesNotReload();
    void placeKeepsTheFullSize();
    void rasterFilesBecomeNormalLayers();
    void penAndShapesLandOnPixels();
    void aPenPathClosesOnItsSnappedAnchor();
    void pathsMoveByWholePixels();
    void transformsLandOnPixels();
    void aRepeatedTurnLandsOnPixels();
    void snapTargetsWinOverThePixelGrid();
    void shapesStayOnAGuideBetweenPixels();
    void previewsFollowTheSetting();
    void saveAsAsksForAThumbnail();

private:
    void set(const char* key, bool on)
    {
        window_->showPreferences(PreferencesDialog::kGeneral);
        QVERIFY(window_->preferencesDialog()->setCheckboxForTest(QString::fromLatin1(key), on));
        window_->preferencesDialog()->hide();
    }

    void setPreviews(int choice)
    {
        window_->showPreferences(PreferencesDialog::kFileHandling);
        auto* combo = window_->preferencesDialog()->findChild<QComboBox*>(
            QStringLiteral("preferencesImagePreviews"));
        QVERIFY(combo);
        combo->setCurrentIndex(choice);
        window_->preferencesDialog()->hide();
    }

    // Place `path` and accept its transform box; the path of the new layer.
    QString place(const QString& path)
    {
        QTimer accept;
        connect(&accept, &QTimer::timeout, this, [this, &accept] {
            PictureView* view = window_->activeView();
            if (view && view->transform_session_active()) {
                accept.stop();
                QKeyEvent key(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                QCoreApplication::sendEvent(window_->imageView(), &key);
            }
        });
        accept.start(10);
        pictura::placeDocuments(*window_, {path});
        return pictura::layers_api::rowAt(*window_->activeView(), 0).path;
    }

    QString file(const char* name) const { return files_->filePath(QString::fromLatin1(name)); }

    std::unique_ptr<QTemporaryDir> files_;
    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PreferenceDocumentsTest::init()
{
    files_ = std::make_unique<QTemporaryDir>();
    QVERIFY(files_->isValid());
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    // Only the pixel grid is measured here, not View > Snap To.
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1200, 900);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void PreferenceDocumentsTest::cleanup()
{
    window_.reset();
    stateHome_.reset();
    files_.reset();
}

void PreferenceDocumentsTest::settingsSurviveARestart()
{
    const QList<QPair<QString, bool>> defaults{
        {QStringLiteral("autoUpdateDocuments"), false},
        {QStringLiteral("resizeImageDuringPlace"), true},
        {QStringLiteral("placeRasterAsSmartObject"), true},
        {QStringLiteral("snapToPixelGrid"), true},
    };
    window_->showPreferences(PreferencesDialog::kGeneral);
    for (const auto& [key, on] : defaults) {
        QCOMPARE(window_->preferencesDialog()->checkboxForTest(key), on);
        QVERIFY(window_->preferencesDialog()->setCheckboxForTest(key, !on));
    }
    QCOMPARE(pictura::loadPreferences().imagePreviews, 2);
    setPreviews(1);

    window_.reset();
    window_ = pictura::test::makeMainWindow();
    window_->showPreferences(PreferencesDialog::kGeneral);
    for (const auto& [key, on] : defaults) {
        QCOMPARE(window_->preferencesDialog()->checkboxForTest(key), !on);
    }
    auto* previews = window_->preferencesDialog()->findChild<QComboBox*>(
        QStringLiteral("preferencesImagePreviews"));
    QCOMPARE(previews->currentIndex(), 1);
}

void PreferenceDocumentsTest::aCleanDocumentFollowsItsFile()
{
    const QString path = file("shot.png");
    QVERIFY(filled(Qt::red).save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    PictureView* view = window_->activeView();
    QCOMPARE(QColor(view->sample_argb(5, 5)), QColor(Qt::red));

    QVERIFY(filled(Qt::green, 100, 90).save(path));
    // Nothing signals that no update came; this outlasts the watcher's settle time.
    QTest::qWait(1500);
    QCOMPARE(QColor(view->sample_argb(5, 5)), QColor(Qt::red));

    set("autoUpdateDocuments", true);
    // A program that replaces the file rather than writing into it.
    QVERIFY(filled(Qt::blue, 100, 80).save(file("other.png")));
    QVERIFY(QFile::remove(path));
    QVERIFY(QFile::rename(file("other.png"), path));
    QTRY_COMPARE_WITH_TIMEOUT(QColor(view->sample_argb(5, 5)), QColor(Qt::blue), 10000);
    QVERIFY(!pictura::document_api::isDirty(*view));
    QCOMPARE(revertStates(*view), 1);
    QVERIFY(window_->statusBar()->currentMessage().contains(QStringLiteral("was updated")));

    // The replaced file is still watched.
    QVERIFY(filled(Qt::yellow, 100, 70).save(path));
    QTRY_COMPARE_WITH_TIMEOUT(QColor(view->sample_argb(5, 5)), QColor(Qt::yellow), 10000);
    QVERIFY(view->undo());
    QCOMPARE(QColor(view->sample_argb(5, 5)), QColor(Qt::blue));
}

void PreferenceDocumentsTest::aFileChangedWhileOpeningIsUpdated()
{
    set("autoUpdateDocuments", true);
    const QString path = file("shot.png");
    QVERIFY(filled(Qt::red).save(path));
    // The delay comes after the decode, so the open holds the old pixels.
    window_->setOpenDelayForTest(1500);
    QVERIFY(window_->startOpenDocumentAtPath(path) != 0);
    // Nothing signals the end of the decode; this outlasts it for a 100 px file.
    QTest::qWait(700);
    QVERIFY(filled(Qt::blue, 100, 80).save(path));
    window_->waitForOpensForTest();
    window_->setOpenDelayForTest(0);
    PictureView* view = window_->activeView();
    QCOMPARE(QColor(view->sample_argb(5, 5)), QColor(Qt::red));
    QTRY_COMPARE_WITH_TIMEOUT(QColor(view->sample_argb(5, 5)), QColor(Qt::blue), 10000);
    QCOMPARE(revertStates(*view), 1);
}

void PreferenceDocumentsTest::unsavedChangesAreKept()
{
    set("autoUpdateDocuments", true);
    const QString path = file("shot.png");
    QVERIFY(filled(Qt::red).save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    PictureView* view = window_->activeView();
    pictura::edit_fill(*view, QColor(Qt::black).rgba(), -1, QStringLiteral("normal"), 100, false);
    QVERIFY(pictura::document_api::isDirty(*view));
    const int history = view->history_count();

    QVERIFY(filled(Qt::blue, 100, 80).save(path));
    QTRY_VERIFY_WITH_TIMEOUT(
        window_->statusBar()->currentMessage().contains(QStringLiteral("unsaved changes")), 10000);
    // Nothing signals that no update came; this outlasts the watcher's settle time.
    QTest::qWait(1000);
    QCOMPARE(QColor(view->sample_argb(5, 5)), QColor(Qt::black));
    QCOMPARE(view->history_count(), history);
    QVERIFY(pictura::document_api::isDirty(*view));
}

void PreferenceDocumentsTest::savingDoesNotReload()
{
    set("autoUpdateDocuments", true);
    const QString path = file("own.psd");
    QVERIFY(window_->newDocument(QStringLiteral("Own"), 60, 40, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    QVERIFY(window_->saveActiveAs(path));
    PictureView* view = window_->activeView();
    pictura::edit_fill(*view, QColor(Qt::black).rgba(), -1, QStringLiteral("normal"), 100, false);
    QVERIFY(window_->saveActiveAs(path));
    // Nothing signals that no update came; this outlasts the watcher's settle time.
    QTest::qWait(2000);
    QCOMPARE(revertStates(*view), 0);
}

void PreferenceDocumentsTest::placeKeepsTheFullSize()
{
    const QString path = file("large.png");
    QVERIFY(filled(Qt::blue, 400, 300).save(path));
    QVERIFY(window_->newDocument(QStringLiteral("Target"), 100, 100, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    PictureView* view = window_->activeView();
    const auto fitted = pictura::transform_api::layerRect(*view, place(path));
    QCOMPARE(QSize(fitted.width(), fitted.height()), QSize(100, 75));
    set("resizeImageDuringPlace", false);
    const auto full = pictura::transform_api::layerRect(*view, place(path));
    QCOMPARE(QSize(full.width(), full.height()), QSize(400, 300));
    QCOMPARE(QPoint(full.left, full.top), QPoint(-150, -100));

    const QString small = file("small.png");
    QVERIFY(filled(Qt::red, 40, 30).save(small));
    for (const bool resize : {true, false}) {
        set("resizeImageDuringPlace", resize);
        const auto placed = pictura::transform_api::layerRect(*view, place(small));
        QCOMPARE(QRect(placed.left, placed.top, placed.width(), placed.height()),
                 QRect(30, 35, 40, 30));
    }
}

void PreferenceDocumentsTest::rasterFilesBecomeNormalLayers()
{
    const QString png = file("raster.png");
    const QString psd = file("native.psd");
    QVERIFY(filled(Qt::blue, 40, 30).save(png));
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 40, 30, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    QVERIFY(window_->saveActiveAs(psd));
    QVERIFY(window_->newDocument(QStringLiteral("Target"), 100, 100, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    set("placeRasterAsSmartObject", false);
    PictureView* view = window_->activeView();
    const int history = view->history_count();
    const QString raster = place(png);
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(!view->layer_can_replace_smart_object_contents(raster));
    QCOMPARE(QColor(view->sample_argb(50, 50)), QColor(Qt::blue));
    const QString native = place(psd);
    QCOMPARE(view->history_count(), history + 2);
    QVERIFY(view->layer_can_replace_smart_object_contents(native));
}

void PreferenceDocumentsTest::penAndShapesLandOnPixels()
{
    for (const bool on : {true, false}) {
        set("snapToPixelGrid", on);
        Fixture f(*window_, filled(Qt::white), QStringLiteral("Vector"));
        QVERIFY(f.ok());
        f.frame.setActiveTool(pictura::ToolId::Pen);
        f.drag({{20.3, 30.4}});
        const auto point = pictura::path_point(*f.view, 0, 0);
        QCOMPARE(point.size(), std::size_t(9));
        QCOMPARE(whole(point[0]) && whole(point[1]), on);
        QVERIFY(std::abs(point[0] - 20.3) < 0.5 && std::abs(point[1] - 30.4) < 0.5);

        Fixture g(*window_, filled(Qt::white), QStringLiteral("Shape"));
        QVERIFY(g.ok());
        auto* options =
            g.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
        auto shape = options->get();
        shape.mode = 1;
        shape.alignEdges = false;
        options->set(shape);
        g.frame.setActiveTool(pictura::ToolId::Rectangle);
        g.drag({{10.3, 12.4}, {30.0, 30.0}, {50.3, 40.4}});
        options->set({});
        const auto bounds = pictura::path_subpath_bounds(*g.view, 0);
        QCOMPARE(bounds.size(), std::size_t(4));
        QCOMPARE(std::all_of(bounds.begin(), bounds.end(), [](double v) { return whole(v); }), on);
    }
}

void PreferenceDocumentsTest::aPenPathClosesOnItsSnappedAnchor()
{
    Fixture f(*window_, filled(Qt::white), QStringLiteral("Close"));
    QVERIFY(f.ok());
    f.canvas->setZoom(20.0, QPointF(0, 0));
    auto* options = f.tools->optionsFor<pictura::PenGroup>(pictura::ToolId::Pen);
    auto pen = options->get();
    pen.mode = 1;
    options->set(pen);
    f.frame.setActiveTool(pictura::ToolId::Pen);
    // The last click repeats the first, 11 screen pixels from where it snapped.
    for (const QPointF& p : {QPointF(20.4, 30.4), QPointF(60, 30), QPointF(60, 60)}) {
        f.drag({p});
    }
    QCOMPARE(pictura::path_editing_subpath(*f.view), 0);
    f.drag({{20.4, 30.4}});
    QCOMPARE(pictura::path_editing_subpath(*f.view), -1);
    QCOMPARE(pictura::path_point_count(*f.view, 0), 3);
}

void PreferenceDocumentsTest::pathsMoveByWholePixels()
{
    for (const bool on : {true, false}) {
        set("snapToPixelGrid", false);
        Fixture f(*window_, filled(Qt::white), QStringLiteral("Path"));
        QVERIFY(f.ok());
        f.frame.setActiveTool(pictura::ToolId::Pen);
        for (const QPointF& p : {QPointF(20.25, 20), QPointF(60.25, 20), QPointF(60.25, 60)}) {
            f.drag({p});
        }
        set("snapToPixelGrid", on);
        f.canvas->setZoom(2.0, QPointF(0, 0));
        f.frame.setActiveTool(pictura::ToolId::PathSelection);
        const double start = pictura::path_subpath_bounds(*f.view, 0)[0];
        f.drag({{40, 20}, {44, 20}, {47.4, 20}});
        const double dragged = pictura::path_subpath_bounds(*f.view, 0)[0];
        QVERIFY(qAbs(dragged - start - (on ? 7.0 : 7.4)) < 1e-3);

        const int history = f.view->history_count();
        QVERIFY(f.tools->handleNudgeKey(Qt::Key_Right, Qt::NoModifier));
        const double nudged = pictura::path_subpath_bounds(*f.view, 0)[0];
        QVERIFY(qAbs(nudged - dragged - (on ? 1.0 : 0.5)) < 1e-3);
        QCOMPARE(f.view->history_count(), history + 1);
        // The selection survives, so the next key moves it again.
        QVERIFY(f.tools->handleNudgeKey(Qt::Key_Down, Qt::ShiftModifier));
        QVERIFY(qAbs(pictura::path_subpath_bounds(*f.view, 0)[1] - 20 - (on ? 10.0 : 5.0)) < 1e-3);
    }
}

void PreferenceDocumentsTest::transformsLandOnPixels()
{
    QVERIFY(filled(Qt::blue, 20, 11).save(file("odd.png")));
    QVERIFY(window_->newDocument(QStringLiteral("Target"), 100, 100, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    PictureView* view = window_->activeView();
    const QString layer = place(file("odd.png"));
    auto* tools = window_->findChild<pictura::ToolController*>();
    for (const bool on : {true, false}) {
        set("snapToPixelGrid", on);
        QVERIFY(tools->beginFreeTransform(layer));
        QVERIFY(tools->applyTransformOp(QStringLiteral("rotate90cw"), false, QString()));
        QCOMPARE(whole(pictura::transform_api::quad(*view).corners), on);
        tools->cancelFreeTransform();

        // The angle field, there and back.
        QVERIFY(tools->beginFreeTransform(layer));
        const QPolygonF start = pictura::transform_api::quad(*view).corners;
        QVERIFY(tools->setTransformAngle(90.0));
        QCOMPARE(whole(pictura::transform_api::quad(*view).corners), on);
        QVERIFY(tools->setTransformAngle(0.0));
        const QPolygonF back = pictura::transform_api::quad(*view).corners;
        for (int i = 0; i < 4; ++i) {
            QVERIFY(QLineF(back.at(i), start.at(i)).length() < 1e-3);
        }
        tools->cancelFreeTransform();

        // The rotate handle, turned a quarter about the centre.
        QVERIFY(tools->beginTransformMode(layer, QStringLiteral("rotate")));
        const QPolygonF box = pictura::transform_api::quad(*view).corners;
        const QPointF centre = (box.at(0) + box.at(2)) / 2.0;
        const QPointF arm = box.at(1) - centre;
        const QPointF turned = centre + QPointF(-arm.y(), arm.x());
        window_->imageView()->mousePressed(box.at(1), Qt::LeftButton, 0);
        window_->imageView()->mouseMoved(turned);
        window_->imageView()->mouseReleased(turned);
        QVERIFY(std::abs(pictura::transform_angle_degrees(*view) - 90.0) < 1e-6);
        QCOMPARE(whole(pictura::transform_api::quad(*view).corners), on);
        tools->cancelFreeTransform();

        QVERIFY(tools->beginFreeTransform(layer));
        const QPointF corner = pictura::transform_api::quad(*view).corners.at(2);
        auto* canvas = window_->imageView();
        // Grabbed a little off its centre, as a real press is.
        const QPointF grab = corner + QPointF(0.4, -0.3);
        canvas->mousePressed(grab, Qt::LeftButton, 0);
        canvas->mouseMoved(grab + QPointF(5.3, 6.4));
        canvas->mouseReleased(grab + QPointF(5.3, 6.4));
        QCOMPARE(whole(pictura::transform_api::quad(*view).corners), on);
        tools->cancelFreeTransform();
    }
}

void PreferenceDocumentsTest::aRepeatedTurnLandsOnPixels()
{
    QVERIFY(filled(Qt::blue, 20, 11).save(file("odd.png")));
    QVERIFY(filled(Qt::red, 20, 10).save(file("even.png")));
    QVERIFY(window_->newDocument(QStringLiteral("Target"), 100, 100, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    PictureView* view = window_->activeView();
    const QString odd = place(file("odd.png"));
    const QString even = place(file("even.png"));
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools->beginFreeTransform(odd));
    QVERIFY(tools->setTransformAngle(90.0));
    QVERIFY(whole(pictura::transform_api::quad(*view).corners));
    tools->commitFreeTransform();

    // The half pixel the first layer needed is not carried to the second, which
    // turns about its centre.
    QVERIFY(tools->beginFreeTransform(even));
    QVERIFY(tools->repeatTransform());
    const auto rect = pictura::transform_api::layerRect(*view, even);
    QCOMPARE(QRect(rect.left, rect.top, rect.width(), rect.height()), QRect(45, 40, 10, 20));
}

void PreferenceDocumentsTest::snapTargetsWinOverThePixelGrid()
{
    pictura::SnapTargets targets;
    targets.xs.append({10.5, pictura::SnapKind::Guide});
    targets.toleranceX = targets.toleranceY = 2.0;
    QCOMPARE(targets.snapPoint({11.2, 11.2}, true), QPointF(10.5, 11.0));
    QCOMPARE(targets.snapPoint({11.2, 11.2}), QPointF(10.5, 11.2));
    // A box moves by whole pixels and keeps its own offset; a point lands on one.
    const QRectF box(QPointF(30.25, 30.25), QSizeF(5, 5));
    QCOMPARE(targets.snapOffset(box, {3.4, 3.6}, true), QPointF(3, 4));
    QCOMPARE(targets.snapOffset(QRectF(box.topLeft(), QSizeF(0, 0)), {3.4, 3.6}, true),
             QPointF(3.75, 3.75));
}

void PreferenceDocumentsTest::shapesStayOnAGuideBetweenPixels()
{
    // The preference, then the rectangle's own Snap To Pixels.
    for (const bool preference : {true, false}) {
        set("snapToPixelGrid", preference);
        Fixture f(*window_, filled(Qt::white), QStringLiteral("Guide"));
        QVERIFY(f.ok());
        f.canvas->setZoom(8.0, QPointF(0, 0));
        QVERIFY(pictura::add_guide(*f.view, true, 20.5) >= 0);
        f.canvas->setGuides({{true, 20.5}});
        f.canvas->setGuidesVisible(true);
        QAction* snap =
            window_->registry()->action(QString::fromLatin1(pictura::command_ids::ViewSnap));
        if (!snap->isChecked()) {
            snap->trigger();
        }
        auto* options = f.tools->optionsFor<pictura::ShapeGroup>(pictura::ToolId::Rectangle);
        auto shape = options->get();
        shape.mode = 1;
        shape.alignEdges = false;
        shape.snapToPixels = !preference;
        options->set(shape);
        f.frame.setActiveTool(pictura::ToolId::Rectangle);
        f.drag({{20.8, 22.4}, {30.0, 30.0}, {40.3, 40.4}});
        const auto dragged = pictura::path_subpath_bounds(*f.view, 0);

        shape.geometry = 2;
        shape.fixedWidth = 10;
        shape.fixedHeight = 7;
        options->set(shape);
        f.drag({{20.8, 62.4}});
        const auto fixed = pictura::path_subpath_bounds(*f.view, 1);
        options->set({});
        QCOMPARE(std::vector<double>(dragged.begin(), dragged.end()),
                 (std::vector<double>{20.5, 22, 40, 40}));
        QCOMPARE(std::vector<double>(fixed.begin(), fixed.end()),
                 (std::vector<double>{20.5, 62, 30.5, 69}));
    }
}

void PreferenceDocumentsTest::previewsFollowTheSetting()
{
    QVERIFY(window_->newDocument(QStringLiteral("Preview"), 60, 40, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    setPreviews(1);
    QVERIFY(window_->saveActiveAs(file("always.psd")));
    QVERIFY(hasThumbnail(file("always.psd")));
    QVERIFY(window_->openDocumentAtPath(file("always.psd")));
    setPreviews(0);
    QVERIFY(window_->saveActiveAs(file("never.psd")));
    QVERIFY(!hasThumbnail(file("never.psd")));
}

void PreferenceDocumentsTest::saveAsAsksForAThumbnail()
{
    QVERIFY(window_->newDocument(QStringLiteral("Preview"), 60, 40, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    const auto saveAs = [&](const QString& path, bool thumbnail) {
        bool asked = false;
        pictura::test::driveNextDialog(
            pictura::SaveOptionsDialog::staticMetaObject, [&](QDialog* dialog) {
                auto* box = dialog->findChild<QCheckBox*>(QStringLiteral("saveOptionsThumbnail"));
                asked = box != nullptr;
                if (box) {
                    box->setChecked(thumbnail);
                }
                dialog->accept();
            });
        return window_->saveActiveAsWithOptions(path) && asked;
    };
    QVERIFY(saveAs(file("without.psd"), false));
    QVERIFY(!hasThumbnail(file("without.psd")));
    const QString path = file("with.psd");
    QVERIFY(saveAs(path, true));
    QVERIFY(hasThumbnail(path));

    pictura::edit_fill(*window_->activeView(), QColor(Qt::black).rgba(), -1,
                       QStringLiteral("normal"), 100, false);
    QVERIFY(QFile::remove(path));
    QVERIFY(window_->saveActive());
    QVERIFY(hasThumbnail(path));
}

PICTURA_QT_TEST_MAIN(PreferenceDocumentsTest)
#include "tst_preference_documents.moc"
