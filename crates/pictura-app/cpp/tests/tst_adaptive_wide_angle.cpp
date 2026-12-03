#include <QtTest/QtTest>

#include <cmath>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QSysInfo>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include <cmath>

#include "awa_canvas.h"
#include "awa_detail.h"
#include "awa_dialog.h"
#include "commands.h"
#include "dialogs.h"
#include "filter_commands.h"
#include "frame.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"

#include "qt_test_support.h"
#include "filter_preview_watchdog.h"
#include "filter_workspace_profile.h"
#include "filter_stage_cancel_test.h"

using pictura::AdaptiveWideAngleDialog;
using pictura::AwaCanvas;

namespace {

const QStringList kAwaPath = {QStringLiteral("Filter"), QStringLiteral("Adaptive Wide Angle…")};

AdaptiveWideAngleDialog* openAwaDialog()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<AdaptiveWideAngleDialog*>(widget);
            dialog && dialog->isVisible()) {
            return dialog;
        }
    }
    return nullptr;
}

void sendMouse(QWidget* widget, QEvent::Type type, const QPointF& at, Qt::MouseButton button,
               Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QMouseEvent event(type, at, widget->mapToGlobal(at), button, buttons, modifiers);
    QApplication::sendEvent(widget, &event);
}

struct WorkspaceHold {
    explicit WorkspaceHold(uint64_t value)
        : id(value), watchdog([value] { pictura::awa_worker_hold_release_for_test(value); }) {}
    uint64_t id;
    pictura::test::WorkerWatchdog watchdog;
};

// A left drag across the canvas between display points.
void drag(AwaCanvas* canvas, const QPointF& from, const QPointF& to,
          Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    const QPointF a = canvas->toWidget(from);
    const QPointF b = canvas->toWidget(to);
    sendMouse(canvas, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton, modifiers);
    for (int i = 1; i <= 5; ++i) {
        sendMouse(canvas, QEvent::MouseMove, a + (b - a) * (i / 5.0), Qt::NoButton, Qt::LeftButton,
                  modifiers);
    }
    sendMouse(canvas, QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton, modifiers);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
}

void click(AwaCanvas* canvas, const QPointF& display)
{
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    const QPointF at = canvas->toWidget(display);
    sendMouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
}

// The view's pixel under display point `p`.
QColor viewPixel(AwaCanvas* canvas, const QPointF& p)
{
    const QImage& view = canvas->previewImage();
    const QPointF at = canvas->toWidget(p) * view.devicePixelRatio();
    return view.pixelColor(static_cast<int>(at.x()), static_cast<int>(at.y()));
}

// The codec's `metadata.psd` fixture: a pixel layer and a real EXIF IFD
// (Make "ACME Cameras", Model "ACME One", FocalLength 50 mm).
QString metadataFixture()
{
    QString fixture =
        QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/metadata.psd");
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 6 && fixture.isEmpty(); ++i) {
        const QString candidate =
            dir.filePath(QStringLiteral("crates/pictura-codec/tests/fixtures/metadata.psd"));
        if (QFileInfo::exists(candidate)) {
            fixture = candidate;
        } else if (!dir.cdUp()) {
            break;
        }
    }
    return fixture;
}

} // namespace

class AdaptiveWideAngleTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void menuFollowsDepth();
    void opensWithControls();
    void exifPrefillsLens();
    void fullSphericalNeedsTwoToOne();
    void dragDrawsConstraints();
    void contextMenuOrientsAndDeletes();
    void polygonClicksClose();
    void previewToggleShowsSource();
    void showMeshDrawsGrid();
    void moveToolOffsets();
    void toolShortcuts();
    void detailFollowsPointer();
    void stationaryDetailTracksPresentation();
    void viewportAndLoupeUseMatchingGeneration();
    void largeOpenAndPreviewOffStayResponsive();
    void meshAndHitTestsUseDisplayedWarp();
    void activeDragRetainsLatestPointDuringSolve();
    void deleteDuringPendingDragDoesNotMoveNextConstraint();
    void polygonHoverUsesWorker();
    void incrementalGeometryMatchesPublishedFrame();
    void pendingHandleCannotChangeTarget();
    void pendingLineRetainsReleaseAndAccept();
    void pendingPolygonRetainsClicksAndAccept();
    void polygonCancelResolvesDeferredAccept();
    void workerCloseCancelsWithoutPublication();
    void workerSupersedesAndPreservesGeometry();
    void acceptPreservesPendingParametersAndDragRelease();
    void cancelAndOk();
    void lastSettingsRestoresConstraints();
    void lastSettingsRefusesAnUnkeptSet();
    void lastFilterRefusesFullSphericalOffTwoToOne();
    void lastFilterRefusesOffEightBit();
    void autoOpensOnAMatchingProfile();
    void autoCommitsItsProfile();
    void viewportAcceptWaitsForPublication();
    void rotationHandleFixesTheAngle();
    void sDragSnapsToAxis();
    void saveAndLoadConstraints();
    void flyoutUsesTheAppFileDialogs();
    void detailDrawsConstraints();
    void profileDenseConstraintStages();
    void profileStageCancellation();
    void smartObjectAttachesASmartFilter();
    void smartFilterSurvivesSaveAndReopen();

private:
    // Show a dialog over the active document, exposed.
    std::unique_ptr<AdaptiveWideAngleDialog> showDialog(const QString& name = QStringLiteral("lens.png"));

    // A 300×200 Smart Object of a banded picture in a new document; its
    // layer path, or empty.
    QString smartObject(const QString& name);

    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void AdaptiveWideAngleTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    // Diagonal bands over a gradient, so every warp shows.
    QImage picture(300, 200, QImage::Format_RGB32);
    for (int y = 0; y < picture.height(); ++y) {
        for (int x = 0; x < picture.width(); ++x) {
            const bool band = ((x + y) / 10) % 2;
            picture.setPixelColor(x, y, QColor(x * 255 / 300, y * 255 / 200, band ? 230 : 30));
        }
    }
    const QString path = dir_.filePath(QStringLiteral("lens.png"));
    QVERIFY(picture.save(path) && window_->openDocumentAtPath(path));
    QVERIFY(window_->activeView() != nullptr);
}

std::unique_ptr<AdaptiveWideAngleDialog> AdaptiveWideAngleTest::showDialog(const QString& name)
{
    auto dialog = std::make_unique<AdaptiveWideAngleDialog>(window_->activeView(), name);
    dialog->show();
    if (!QTest::qWaitForWindowExposed(dialog.get())) {
        return nullptr;
    }
    if (!QTest::qWaitFor([&dialog] {
        return pictura::awa_workspace_ready() && !dialog->canvas()->viewPending();
    }, 10000)) {
        return nullptr;
    }
    return dialog;
}

void AdaptiveWideAngleTest::menuFollowsDepth()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(kAwaPath);
    QVERIFY(spec != nullptr);
    QCOMPARE(spec->kind, QStringLiteral("adaptive-wide-angle"));
    QCOMPARE(pictura::filter_param_arity(spec->kind), 14);
    QAction* action = window_->registry()->action(pictura::commandIdForPath(kAwaPath));
    QVERIFY(action != nullptr);
    window_->registry()->refresh();
    QVERIFY(action->isEnabled());
    QVERIFY(window_->newDocument(QStringLiteral("Deep"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    window_->registry()->refresh();
    QVERIFY(action->isEnabled());
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::ImageMode16Bits)));
    QCOMPARE(pictura::image_depth_bits(*window_->activeView()), 16);
    window_->registry()->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(window_->closeActiveDocument(false));
    window_->registry()->refresh();
    QVERIFY(action->isEnabled());
}

void AdaptiveWideAngleTest::opensWithControls()
{
    auto dialog = showDialog();
    QVERIFY(dialog && dialog->ready());
    QCOMPARE(dialog->windowTitle(), QStringLiteral("Adaptive Wide Angle (lens.png @ 100%)"));
    auto* correction = dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"));
    QStringList items;
    for (int i = 0; i < correction->count(); ++i) {
        items << correction->itemText(i);
    }
    QCOMPARE(items, QStringList({QStringLiteral("Fisheye"), QStringLiteral("Perspective"),
                                 QStringLiteral("Full Spherical")}));
    auto* scale = dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"));
    QCOMPARE(scale->value(), 100);
    QCOMPARE(scale->minimum(), 50);
    QCOMPARE(scale->maximum(), 150);
    // No EXIF: a normal lens at CS6's opening crop, 4.05–121.41 mm.
    auto* focal = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("awaFocal"));
    auto* crop = dialog->findChild<QDoubleSpinBox*>(QStringLiteral("awaCrop"));
    QCOMPARE(crop->value(), 0.57);
    QCOMPARE(crop->minimum(), 0.1);
    QCOMPARE(crop->maximum(), 10.0);
    QCOMPARE(focal->value(), 75.91);
    QCOMPARE(focal->minimum(), 4.05);
    QCOMPARE(focal->maximum(), 121.41);
    // Focal Length's range follows Crop Factor, slider included.
    crop->setValue(0.1);
    QVERIFY(std::abs(focal->minimum() - 23.085) <= 0.006);
    QCOMPARE(focal->maximum(), 692.04);
    QCOMPARE(dialog->findChild<QSlider*>(QStringLiteral("awaFocalSlider"))->maximum(), 69204);
    focal->setValue(694.29);
    QCOMPARE(focal->value(), 692.04);
    QVERIFY(!dialog->findChild<QCheckBox*>(QStringLiteral("awaAsShot"))->isEnabled());
    QVERIFY(dialog->findChild<QCheckBox*>(QStringLiteral("awaPreview"))->isChecked());
    QVERIFY(dialog->findChild<QCheckBox*>(QStringLiteral("awaShowConstraints"))->isChecked());
    QVERIFY(!dialog->findChild<QCheckBox*>(QStringLiteral("awaShowMesh"))->isChecked());
    QCOMPARE(dialog->findChild<QLabel*>(QStringLiteral("awaCamera"))->text(),
             QStringLiteral("Camera Model: --"));
    QCOMPARE(dialog->tool(), int(AdaptiveWideAngleDialog::Constraint));
    dialog->reject();
}

void AdaptiveWideAngleTest::exifPrefillsLens()
{
    const QString fixture = metadataFixture();
    if (fixture.isEmpty()) {
        QSKIP("metadata.psd fixture not found");
    }
    QVERIFY(window_->openDocumentAtPath(fixture));
    {
        auto dialog = showDialog(QStringLiteral("metadata.psd"));
        QVERIFY(dialog && dialog->ready());
        // FocalLength 50 mm with no 35 mm value: crop 1.
        QCOMPARE(dialog->findChild<QDoubleSpinBox*>(QStringLiteral("awaFocal"))->value(), 50.0);
        QCOMPARE(dialog->findChild<QDoubleSpinBox*>(QStringLiteral("awaCrop"))->value(), 1.0);
        auto* asShot = dialog->findChild<QCheckBox*>(QStringLiteral("awaAsShot"));
        QVERIFY(asShot->isEnabled() && asShot->isChecked());
        const QString camera = dialog->findChild<QLabel*>(QStringLiteral("awaCamera"))->text();
        QVERIFY2(camera.contains(QStringLiteral("ACME Cameras ACME One")), qPrintable(camera));
        dialog->reject();
    }
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::fullSphericalNeedsTwoToOne()
{
    auto sphericalEnabled = [](const AdaptiveWideAngleDialog& dialog) {
        auto* combo = dialog.findChild<QComboBox*>(QStringLiteral("awaCorrection"));
        return qobject_cast<QStandardItemModel*>(combo->model())->item(2)->isEnabled();
    };
    {
        auto dialog = showDialog();
        QVERIFY(dialog);
        QVERIFY(!sphericalEnabled(*dialog));
        dialog->reject();
    }
    QImage pano(200, 100, QImage::Format_RGB32);
    pano.fill(QColor(90, 140, 200));
    const QString path = dir_.filePath(QStringLiteral("pano.png"));
    QVERIFY(pano.save(path) && window_->openDocumentAtPath(path));
    {
        auto dialog = showDialog(QStringLiteral("pano.png"));
        QVERIFY(dialog);
        QVERIFY(sphericalEnabled(*dialog));
        dialog->reject();
    }
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::dragDrawsConstraints()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    const QImage before = canvas->previewImage();
    drag(canvas, QPointF(60, 60), QPointF(240, 70));
    QCOMPARE(pictura::awa_constraint_count(), 1);
    QCOMPARE(pictura::awa_constraint_state(0), 0);
    QCOMPARE(canvas->constraintColor(0), QColor(0, 255, 255));
    drag(canvas, QPointF(60, 150), QPointF(240, 165), Qt::ShiftModifier);
    QCOMPARE(pictura::awa_constraint_count(), 2);
    QCOMPARE(pictura::awa_constraint_state(1), 1);
    QCOMPARE(canvas->constraintColor(1), QColor(255, 255, 0));
    QVERIFY(canvas->previewImage() != before);
    dialog->reject();
}

void AdaptiveWideAngleTest::contextMenuOrientsAndDeletes()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 60), QPointF(240, 80));
    QCOMPARE(pictura::awa_constraint_count(), 1);
    std::unique_ptr<QMenu> menu(canvas->constraintMenu(0, dialog.get()));
    auto trigger = [&menu, canvas](const char* name) {
        QAction* action = menu->findChild<QAction*>(QString::fromLatin1(name));
        QVERIFY2(action, name);
        action->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    };
    trigger("awaOrientVertical");
    QCOMPARE(canvas->constraintColor(0), QColor(255, 0, 255));
    trigger("awaOrientArbitrary");
    QCOMPARE(pictura::awa_constraint_state(0), 3);
    QCOMPARE(canvas->constraintColor(0), QColor(0, 255, 0));
    trigger("awaDelete");
    QCOMPARE(pictura::awa_constraint_count(), 0);
    dialog->reject();
}

void AdaptiveWideAngleTest::polygonClicksClose()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    dialog->selectTool(AdaptiveWideAngleDialog::Polygon);
    for (const QPointF& p : {QPointF(60, 40), QPointF(240, 40), QPointF(240, 160), QPointF(70, 150)}) {
        click(canvas, p);
    }
    QCOMPARE(canvas->pendingCorners(), 4);
    QTRY_COMPARE_WITH_TIMEOUT(canvas->pendingCornerArcsForTest(), qsizetype(3), 10000);
    canvas->setFocus();
    QTest::keyClick(canvas, Qt::Key_E);
    QCOMPARE(canvas->pendingCorners(), 3);
    QCOMPARE(canvas->pendingCornerArcsForTest(), qsizetype(2));
    click(canvas, QPointF(60, 160));
    click(canvas, QPointF(60, 40));
    QCOMPARE(canvas->pendingCorners(), 0);
    QCOMPARE(pictura::awa_constraint_count(), 1);
    QVERIFY(pictura::awa_constraint_polygon(0));
    QCOMPARE(pictura::awa_constraint_points(0, true).size(), size_t(8));
    dialog->reject();
}

void AdaptiveWideAngleTest::previewToggleShowsSource()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(50);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    const QPointF corner(2, 2);
    QCOMPARE(viewPixel(canvas, corner).alpha(), 0);
    auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("awaPreview"));
    preview->setChecked(false);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    const QColor source = viewPixel(canvas, corner);
    QCOMPARE(source.alpha(), 255);
    QCOMPARE(source.rgb(), window_->activeView()->image().pixelColor(2, 2).rgb());
    preview->setChecked(true);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    QCOMPARE(viewPixel(canvas, corner).alpha(), 0);
    dialog->reject();
}

void AdaptiveWideAngleTest::showMeshDrawsGrid()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    QVERIFY(canvas->meshPathForTest().isEmpty());
    dialog->findChild<QCheckBox*>(QStringLiteral("awaShowMesh"))->setChecked(true);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    QVERIFY(canvas->meshShown());
    const QRectF full = canvas->meshPathForTest().boundingRect();
    QVERIFY(!full.isEmpty());
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(60);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    const QRectF shrunk = canvas->meshPathForTest().boundingRect();
    QVERIFY2(shrunk.width() < full.width() * 0.7, "the mesh did not follow Scale");
    dialog->reject();
}

void AdaptiveWideAngleTest::moveToolOffsets()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    dialog->selectTool(AdaptiveWideAngleDialog::Move);
    QCOMPARE(dialog->canvas()->zoom(), 1.0);
    drag(dialog->canvas(), QPointF(150, 100), QPointF(170, 100));
    dialog->accept();
    const QList<double> values = dialog->committed();
    QCOMPARE(values.size(), 14);
    QVERIFY2(std::abs(values.at(4) - 20.0 / 300.0) < 1e-6, qPrintable(QString::number(values.at(4))));
    QVERIFY(std::abs(values.at(5)) < 1e-9);
}

void AdaptiveWideAngleTest::toolShortcuts()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    dialog->canvas()->setFocus();
    const struct {
        Qt::Key key;
        AdaptiveWideAngleDialog::Tool tool;
    } keys[] = {{Qt::Key_Y, AdaptiveWideAngleDialog::Polygon},
                {Qt::Key_M, AdaptiveWideAngleDialog::Move},
                {Qt::Key_H, AdaptiveWideAngleDialog::Hand},
                {Qt::Key_Z, AdaptiveWideAngleDialog::Zoom},
                {Qt::Key_C, AdaptiveWideAngleDialog::Constraint}};
    for (const auto& k : keys) {
        QTest::keyClick(dialog.get(), k.key);
        QCOMPARE(dialog->tool(), int(k.tool));
    }
    dialog->reject();
}

void AdaptiveWideAngleTest::detailFollowsPointer()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(QPointF(60, 50)), Qt::NoButton,
              Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->detail()->image().isNull(), 10000);
    const QImage first = dialog->detail()->image();
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(QPointF(240, 150)), Qt::NoButton,
              Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->detail()->image().isNull() && dialog->detail()->image() != first, 10000);
    dialog->reject();
}

void AdaptiveWideAngleTest::workerSupersedesAndPreservesGeometry()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 55), QPointF(235, 65));
    dialog->findChild<QCheckBox*>(QStringLiteral("awaShowMesh"))->setChecked(true);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    const QImage original = canvas->previewImage();
    const QPainterPath oldMesh = canvas->meshPathForTest();
    WorkspaceHold hold{pictura::awa_worker_hold_for_test(1)};
    QVERIFY(hold.id != 0);
    auto* scale = dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"));
    scale->setValue(70);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    QCOMPARE(canvas->previewImage(), original);
    QCOMPARE(canvas->meshPathForTest(), oldMesh);
    scale->setValue(40);
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending(), 10000);
    const QImage finalImage = canvas->previewImage();
    const QPainterPath finalMesh = canvas->meshPathForTest();
    const QList<QPointF> finalHandles = canvas->constraintPointsForTest(0);
    const ::rust::Vec<double> sourceHandles = pictura::awa_constraint_points(0, false);
    QVERIFY(sourceHandles.size() == 4 && finalHandles.size() == 2);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();

    auto reference = showDialog();
    QVERIFY(reference);
    QCOMPARE(pictura::awa_add_line(sourceHandles[0], sourceHandles[1], sourceHandles[2], sourceHandles[3], 0), 0);
    reference->findChild<QCheckBox*>(QStringLiteral("awaShowMesh"))->setChecked(true);
    reference->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(40);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !reference->canvas()->viewPending(), 10000);
    QCOMPARE(reference->canvas()->previewImage(), finalImage);
    QCOMPARE(reference->canvas()->meshPathForTest(), finalMesh);
    QCOMPARE(reference->canvas()->constraintPointsForTest(0), finalHandles);
    reference->reject();
}

void AdaptiveWideAngleTest::polygonCancelResolvesDeferredAccept()
{
    for (int stage : {2, 4}) {
        auto dialog = showDialog();
        QVERIFY(dialog);
        AwaCanvas* canvas = dialog->canvas();
        dialog->selectTool(AdaptiveWideAngleDialog::Polygon);
        WorkspaceHold hold{pictura::awa_worker_hold_for_test(stage)};
        QVERIFY(hold.id != 0);
        const QPointF pos = canvas->toWidget(QPointF(60, 40));
        sendMouse(canvas, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
        sendMouse(canvas, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
        QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
        dialog->accept();
        QVERIFY(dialog->isVisible());
        if (stage == 4) {
            QTest::keyClick(canvas, Qt::Key_Escape);
        } else {
            dialog->findChild<QCheckBox*>(QStringLiteral("awaPreview"))->setChecked(false);
        }
        QTRY_VERIFY_WITH_TIMEOUT(!dialog->isVisible(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_stopped_for_test(hold.id), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_reap(), 10000);
        hold.watchdog.stop();
        QVERIFY(!hold.watchdog.fired());
        QCOMPARE(dialog->committed().size(), 14);
    }
}

void AdaptiveWideAngleTest::pendingPolygonRetainsClicksAndAccept()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    dialog->selectTool(AdaptiveWideAngleDialog::Polygon);
    WorkspaceHold hold{pictura::awa_worker_hold_for_test(2)};
    QVERIFY(hold.id != 0);
    auto clickWithoutWait = [canvas](const QPointF& display) {
        const QPointF pos = canvas->toWidget(display);
        sendMouse(canvas, QEvent::MouseButtonPress, pos, Qt::LeftButton, Qt::LeftButton);
        sendMouse(canvas, QEvent::MouseButtonRelease, pos, Qt::LeftButton, Qt::NoButton);
    };
    clickWithoutWait(QPointF(60, 40));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    clickWithoutWait(QPointF(240, 40));
    clickWithoutWait(QPointF(240, 160));
    clickWithoutWait(QPointF(60, 40));
    dialog->accept();
    QVERIFY(dialog->isVisible());
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->isVisible(), 10000);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    const QList<double> saved = dialog->committed();
    QCOMPARE(saved.size(), 14);
    auto reopened = showDialog();
    QVERIFY(reopened && reopened->load(saved));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !reopened->canvas()->viewPending(), 10000);
    QCOMPARE(pictura::awa_constraint_count(), 1);
    QVERIFY(pictura::awa_constraint_polygon(0));
    QCOMPARE(pictura::awa_constraint_points(0, false).size(), size_t(6));
    reopened->reject();
}

void AdaptiveWideAngleTest::pendingLineRetainsReleaseAndAccept()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    WorkspaceHold hold{pictura::awa_worker_hold_for_test(2)};
    QVERIFY(hold.id != 0);
    const QPointF start = canvas->toWidget(QPointF(60, 55));
    const QPointF end = canvas->toWidget(QPointF(235, 65));
    sendMouse(canvas, QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    sendMouse(canvas, QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton);
    dialog->accept();
    QVERIFY(dialog->isVisible());
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->isVisible(), 10000);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    const QList<double> saved = dialog->committed();
    QCOMPARE(saved.size(), 14);
    auto reopened = showDialog();
    QVERIFY(reopened && reopened->load(saved));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !reopened->canvas()->viewPending(), 10000);
    QCOMPARE(pictura::awa_constraint_count(), 1);
    const ::rust::Vec<double> points = pictura::awa_constraint_points(0, true);
    QVERIFY(points.size() == 4);
    QVERIFY(std::hypot(points[2] - points[0], points[3] - points[1]) > 100.0);
    reopened->reject();
}

void AdaptiveWideAngleTest::pendingHandleCannotChangeTarget()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 55), QPointF(235, 65));
    drag(canvas, QPointF(60, 145), QPointF(235, 155));
    QCOMPARE(pictura::awa_constraint_count(), 2);
    canvas->select(0);
    const ::rust::Vec<double> beforeFirst = pictura::awa_constraint_points(0, false);
    const ::rust::Vec<double> beforeSecond = pictura::awa_constraint_points(1, false);
    const ::rust::Vec<double> first = pictura::awa_constraint_points(0, true);
    const ::rust::Vec<double> second = pictura::awa_constraint_points(1, true);
    QVERIFY(first.size() == 4 && second.size() == 4);
    WorkspaceHold hold{pictura::awa_worker_hold_for_test(2)};
    QVERIFY(hold.id != 0);
    const QPointF handle = canvas->toWidget(QPointF(first[0], first[1]));
    const QPointF release = handle + QPointF(12, 8);
    sendMouse(canvas, QEvent::MouseButtonPress, handle, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, release, Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, release, Qt::LeftButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    const QPointF other = canvas->toWidget(QPointF((second[0] + second[2]) / 2.0,
                                                   (second[1] + second[3]) / 2.0));
    sendMouse(canvas, QEvent::MouseButtonPress, other, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, other, Qt::LeftButton, Qt::NoButton);
    QCOMPARE(canvas->selected(), 0);
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->hasPendingInput() && !canvas->viewPending(), 10000);
    const ::rust::Vec<double> afterFirst = pictura::awa_constraint_points(0, false);
    const ::rust::Vec<double> afterSecond = pictura::awa_constraint_points(1, false);
    QVERIFY(afterFirst.size() == 4 && afterSecond.size() == 4);
    QVERIFY(afterFirst[0] != beforeFirst[0] || afterFirst[1] != beforeFirst[1]);
    for (size_t i = 0; i < beforeSecond.size(); ++i) { QCOMPARE(afterSecond[i], beforeSecond[i]); }
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();
}

void AdaptiveWideAngleTest::acceptPreservesPendingParametersAndDragRelease()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 55), QPointF(235, 65));
    canvas->select(0);
    const ::rust::Vec<double> before = pictura::awa_constraint_points(0, false);
    const ::rust::Vec<double> first = pictura::awa_constraint_points(0, true);
    QVERIFY(before.size() == 4 && first.size() == 4);
    WorkspaceHold hold{pictura::awa_worker_hold_for_test(2)};
    QVERIFY(hold.id != 0);
    const QPointF handle = canvas->toWidget(QPointF(first[0], first[1]));
    const QPointF release = handle + QPointF(12, 8);
    sendMouse(canvas, QEvent::MouseButtonPress, handle, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, release, Qt::LeftButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(80);
    dialog->accept();
    QVERIFY(dialog->isVisible());
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->isVisible(), 10000);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    const QList<double> saved = dialog->committed();
    QCOMPARE(saved.size(), 14);
    QCOMPARE(saved.at(1), 80.0);
    auto reopened = showDialog();
    QVERIFY(reopened && reopened->load(saved));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !reopened->canvas()->viewPending(), 10000);
    const ::rust::Vec<double> after = pictura::awa_constraint_points(0, false);
    QVERIFY(after.size() == 4);
    QVERIFY(after[0] != before[0] || after[1] != before[1]);
    reopened->reject();
}

void AdaptiveWideAngleTest::workerCloseCancelsWithoutPublication()
{
    pictura::PictureView* view = window_->activeView();
    const QImage original = view->image();
    const int history = view->history_count();
    auto dialog = showDialog();
    QVERIFY(dialog);
    WorkspaceHold hold{pictura::awa_worker_hold_for_test(1)};
    QVERIFY(hold.id != 0);
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(70);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    dialog->reject();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_stopped_for_test(hold.id), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_reap(), 10000);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), original);
}

void AdaptiveWideAngleTest::incrementalGeometryMatchesPublishedFrame()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    for (int i = 0; i < 160; ++i) {
        const double y = 40.0 + (i % 120);
        QCOMPARE(pictura::awa_add_line(55.0, y, 245.0, y + 1.0, 0), i);
    }
    canvas->refreshAll();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending(), 10000);
    QCOMPARE(pictura::awa_constraint_count(), 160);
    QVERIFY(canvas->geometryBatchesForTest() > 1);
    QCOMPARE(canvas->constraintColor(159), QColor(0, 255, 255));
    const ::rust::Vec<double> reference = pictura::awa_constraint_points(159, true);
    const QList<QPointF> displayed = canvas->constraintPointsForTest(159);
    QCOMPARE(reference.size(), size_t(4));
    QCOMPARE(displayed.size(), 2);
    QCOMPARE(displayed.at(0), QPointF(reference[0], reference[1]));
    QCOMPARE(displayed.at(1), QPointF(reference[2], reference[3]));
    dialog->reject();
}

void AdaptiveWideAngleTest::polygonHoverUsesWorker()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    dialog->selectTool(AdaptiveWideAngleDialog::Polygon);
    click(canvas, QPointF(100, 80));
    QCOMPARE(canvas->pendingCorners(), 1);
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(QPointF(180, 100)),
              Qt::NoButton, Qt::NoButton);
    QVERIFY(canvas->hoverHitForTest() != 0);
    QTRY_VERIFY_WITH_TIMEOUT(canvas->hoverHitForTest() == 0, 10000);
    QVERIFY(canvas->hoverLayerValidForTest());
    dialog->reject();
}

void AdaptiveWideAngleTest::stationaryDetailTracksPresentation()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    AwaCanvas* canvas = dialog->canvas();
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(50);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    const QPointF point(100, 80);
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(point), Qt::NoButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->detail()->image().isNull(), 10000);
    const QImage corrected = dialog->detail()->image();
    dialog->findChild<QCheckBox*>(QStringLiteral("awaPreview"))->setChecked(false);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !canvas->viewPending() && !canvas->hasPendingInput(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->detail()->image().isNull(), 10000);
    QVERIFY(dialog->detail()->image() != corrected);
    dialog->reject();
}

void AdaptiveWideAngleTest::viewportAndLoupeUseMatchingGeneration()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    auto* canvas = dialog->canvas();
    auto* detail = dialog->detail();
    const QPointF point(100, 80);
    sendMouse(canvas, QEvent::MouseMove, canvas->toWidget(point), Qt::NoButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(!detail->image().isNull(), 10000);
    const QImage viewBefore = canvas->previewImage();
    const QImage detailBefore = detail->image();

    WorkspaceHold hold(pictura::awa_worker_hold_for_test(1));
    QVERIFY(hold.id != 0);
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(50);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    QCOMPARE(canvas->previewImage(), viewBefore);
    QCOMPARE(detail->image(), detailBefore);
    canvas->setZoom(1.25);
    QCOMPARE(canvas->previewImage(), viewBefore);
    QCOMPARE(detail->image(), detailBefore);
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending() && canvas->previewImage() != viewBefore, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!detail->image().isNull() && detail->image() != detailBefore, 10000);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();
}

void AdaptiveWideAngleTest::largeOpenAndPreviewOffStayResponsive()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Large lens"), 2400, 1600,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto dialog = std::make_unique<AdaptiveWideAngleDialog>(window->activeView(), QStringLiteral("Large lens"));
    QVERIFY(dialog->ready());
    dialog->show();
    WorkspaceHold hold(pictura::awa_worker_hold_for_test(1));
    QVERIFY(hold.id != 0);
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(65);
    bool nextEvent = false;
    QTimer::singleShot(0, dialog.get(), [&] { nextEvent = true; });
    QTRY_VERIFY_WITH_TIMEOUT(nextEvent && pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    auto* canvas = dialog->canvas();
    QVERIFY(canvas->viewPending());
    dialog->findChild<QCheckBox*>(QStringLiteral("awaPreview"))->setChecked(false);
    canvas->fitInView();
    QVERIFY(!canvas->preview());
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending() && !canvas->previewImage().isNull(), 10000);
    const auto sample = viewPixel(canvas, QPointF(1200, 800));
    QCOMPARE(sample.rgba(), QColor(Qt::white).rgba());
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();
}

void AdaptiveWideAngleTest::meshAndHitTestsUseDisplayedWarp()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    auto* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 55), QPointF(235, 65));
    canvas->select(-1);
    canvas->setShowMesh(true);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    const auto firstMesh = canvas->meshPathForTest();
    const auto firstConstraint = canvas->constraintPointsForTest(0);
    const auto firstView = canvas->previewImage();
    QVERIFY(!firstMesh.isEmpty() && firstConstraint.size() == 2);

    WorkspaceHold solve(pictura::awa_worker_hold_for_test(1));
    QVERIFY(solve.id != 0);
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(55);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(solve.id), 10000);
    QCOMPARE(canvas->previewImage(), firstView);
    QCOMPARE(canvas->meshPathForTest(), firstMesh);
    QCOMPARE(canvas->constraintPointsForTest(0), firstConstraint);
    pictura::awa_worker_hold_release_for_test(solve.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    solve.watchdog.stop();
    QVERIFY(!solve.watchdog.fired());

    const auto constraint = canvas->constraintPointsForTest(0);
    QCOMPARE(constraint.size(), 2);
    QVERIFY(constraint != firstConstraint);
    QVERIFY(canvas->meshPathForTest().boundingRect().width() < firstMesh.boundingRect().width());
    canvas->setZoom(16.0);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    const QPointF at = canvas->toWidget(constraint.first());
    WorkspaceHold hit(pictura::awa_worker_hold_for_test(4));
    QVERIFY(hit.id != 0);
    sendMouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hit.id), 10000);
    QCOMPARE(canvas->selected(), -1);
    const QPointF moved = at + QPointF(14, 8);
    sendMouse(canvas, QEvent::MouseButtonPress, at, Qt::MiddleButton, Qt::MiddleButton);
    sendMouse(canvas, QEvent::MouseMove, moved, Qt::NoButton, Qt::MiddleButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, moved, Qt::MiddleButton, Qt::NoButton);
    QVERIFY(canvas->toWidget(constraint.first()) != at);
    pictura::awa_worker_hold_release_for_test(hit.id);
    QTRY_COMPARE_WITH_TIMEOUT(canvas->selected(), 0, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->viewPending(), 10000);
    hit.watchdog.stop();
    QVERIFY(!hit.watchdog.fired());
    dialog->reject();
}

void AdaptiveWideAngleTest::activeDragRetainsLatestPointDuringSolve()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    auto* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 55), QPointF(235, 65));
    canvas->select(0);
    const auto source = pictura::awa_constraint_points(0, false);
    const auto displayed = canvas->constraintPointsForTest(0);
    QVERIFY(source.size() == 4 && displayed.size() == 2);
    const QPointF at = canvas->toWidget(displayed.first());
    WorkspaceHold hold(pictura::awa_worker_hold_for_test(2));
    QVERIFY(hold.id != 0);
    sendMouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseMove, at + QPointF(1, 0), Qt::NoButton, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(75);
    sendMouse(canvas, QEvent::MouseMove, at + QPointF(10, 4), Qt::NoButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, at + QPointF(30, 8), Qt::LeftButton, Qt::NoButton);
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->hasPendingInput() && !canvas->viewPending(), 10000);
    const auto result = pictura::awa_constraint_points(0, false);
    QCOMPARE(result.size(), size_t(4));
    QVERIFY(std::hypot(result[0] - source[0], result[1] - source[1]) > 15.0);
    QCOMPARE(result[2], source[2]);
    QCOMPARE(result[3], source[3]);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();
}

void AdaptiveWideAngleTest::deleteDuringPendingDragDoesNotMoveNextConstraint()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    auto* canvas = dialog->canvas();
    drag(canvas, QPointF(60, 55), QPointF(235, 65));
    drag(canvas, QPointF(60, 145), QPointF(235, 155));
    canvas->select(0);
    const auto untouched = pictura::awa_constraint_points(1, false);
    const auto displayed = canvas->constraintPointsForTest(0);
    QVERIFY(untouched.size() == 4 && displayed.size() == 2);
    const auto at = canvas->toWidget(displayed.first());
    WorkspaceHold hold(pictura::awa_worker_hold_for_test(2));
    QVERIFY(hold.id != 0);
    sendMouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton);
    sendMouse(canvas, QEvent::MouseButtonRelease, at + QPointF(20, 10), Qt::LeftButton, Qt::NoButton);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_worker_hold_reached_for_test(hold.id), 10000);
    QTest::keyClick(canvas, Qt::Key_Delete);
    QTRY_COMPARE_WITH_TIMEOUT(pictura::awa_constraint_count(), 1, 10000);
    pictura::awa_worker_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->hasPendingInput() && !canvas->viewPending(), 10000);
    const auto remaining = pictura::awa_constraint_points(0, false);
    QCOMPARE(remaining.size(), untouched.size());
    for (size_t i = 0; i < remaining.size(); ++i) {
        QCOMPARE(remaining[i], untouched[i]);
    }
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();
}

void AdaptiveWideAngleTest::cancelAndOk()
{
    pictura::PictureView* view = window_->activeView();
    const QImage document = view->image();
    const int history = view->history_count();
    const QString id = pictura::commandIdForPath(kAwaPath);
    bool opened = false;
    QTimer::singleShot(0, [&opened] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            opened = true;
            drag(dialog->canvas(), QPointF(60, 60), QPointF(240, 70));
            dialog->reject();
        }
    });
    QVERIFY(window_->registry()->dispatch(id));
    QVERIFY(opened);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), document);

    QTimer::singleShot(0, [] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            drag(dialog->canvas(), QPointF(60, 60), QPointF(240, 70));
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(id));
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(filter_last_kind(*view), QStringLiteral("adaptive-wide-angle"));
    QCOMPARE(filter_last_params(*view).size(), 14);
    QVERIFY(view->image() != document);
}

void AdaptiveWideAngleTest::lastSettingsRestoresConstraints()
{
    pictura::PictureView* view = window_->activeView();
    QTimer::singleShot(0, [] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"))->setCurrentIndex(1);
            dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->setValue(120);
            drag(dialog->canvas(), QPointF(60, 60), QPointF(240, 70));
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kAwaPath)));
    const int history = view->history_count();
    int correction = -1;
    int scale = -1;
    int constraints = -1;
    QTimer::singleShot(0, [&] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            correction =
                dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"))->currentIndex();
            scale = dialog->findChild<QSpinBox*>(QStringLiteral("awaScale"))->value();
            QTRY_VERIFY_WITH_TIMEOUT(pictura::awa_workspace_ready() && !dialog->canvas()->viewPending(), 10000);
            constraints = pictura::awa_constraint_count();
            dialog->reject();
        }
    });
    QVERIFY(window_->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::FilterLastFilterSettings)));
    QCOMPARE(correction, 1);
    QCOMPARE(scale, 120);
    QCOMPARE(constraints, 1);
    QCOMPARE(view->history_count(), history);
}

void AdaptiveWideAngleTest::lastSettingsRefusesAnUnkeptSet()
{
    // Id 4e9 names no kept constraint set: refuse rather than open on
    // defaults that OK would commit.
    QList<double> out;
    QVERIFY(!AdaptiveWideAngleDialog::get(window_->activeView(), QStringLiteral("lens.png"),
                                          {0, 100, 75.91, 0.57, 0, 0, 4e9, 0, 0, 0, 0, 0, 0, 0},
                                          &out, nullptr));
    QVERIFY(out.isEmpty());
    QVERIFY(openAwaDialog() == nullptr);
}

// Opens a picture, commits Adaptive Wide Angle on it through the menu with
// `correction`, and returns the view.
static pictura::PictureView* commitOn(pictura::PicturaMainWindow& window, const QString& path,
                                      int correction)
{
    if (!window.openDocumentAtPath(path)) {
        return nullptr;
    }
    QTimer::singleShot(0, [correction] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            dialog->findChild<QComboBox*>(QStringLiteral("awaCorrection"))->setCurrentIndex(correction);
            dialog->accept();
        }
    });
    window.registry()->dispatch(
        pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Adaptive Wide Angle…")}));
    return window.activeView();
}

void AdaptiveWideAngleTest::lastFilterRefusesFullSphericalOffTwoToOne()
{
    QImage pano(200, 100, QImage::Format_RGB32);
    for (int y = 0; y < 100; ++y) {
        for (int x = 0; x < 200; ++x) {
            pano.setPixelColor(x, y, QColor(x, y * 2, ((x + y) / 8) % 2 ? 220 : 40));
        }
    }
    const QString path = dir_.filePath(QStringLiteral("pano-crop.png"));
    QVERIFY(pano.save(path));
    pictura::PictureView* view = commitOn(*window_, path, 2);
    QVERIFY(view);
    QCOMPARE(filter_last_kind(*view), QStringLiteral("adaptive-wide-angle"));
    QCOMPARE(filter_last_params(*view).value(0), 2.0);
    // Now 3:2: Full Spherical no longer applies on any path.
    QVERIFY(pictura::canvas_size_apply(*view, QStringLiteral("center"), 200, 133, 0xffffffu));
    const int history = view->history_count();
    const QImage document = view->image();
    bool opened = false;
    QTimer::singleShot(0, [&opened] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            opened = true;
            dialog->accept();
        }
    });
    window_->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::FilterLastFilterSettings));
    QVERIFY(!opened);
    window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FilterLastFilter));
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), document);
    QVERIFY(filter_last_error(*view).contains(QStringLiteral("2:1")));
    QVERIFY(window_->closeActiveDocument(false));
}

void AdaptiveWideAngleTest::lastFilterRefusesOffEightBit()
{
    QImage picture(60, 40, QImage::Format_RGB32);
    picture.fill(QColor(120, 160, 200));
    const QString path = dir_.filePath(QStringLiteral("deep.png"));
    QVERIFY(picture.save(path));
    pictura::PictureView* view = commitOn(*window_, path, 0);
    QVERIFY(view);
    QCOMPARE(filter_last_kind(*view), QStringLiteral("adaptive-wide-angle"));
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::ImageMode16Bits)));
    QCOMPARE(pictura::image_depth_bits(*view), 16);
    const int history = view->history_count();
    bool opened = false;
    QTimer::singleShot(0, [&opened] {
        if (AdaptiveWideAngleDialog* dialog = openAwaDialog()) {
            opened = true;
            dialog->accept();
        }
    });
    window_->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::FilterLastFilterSettings));
    QVERIFY(!opened);
    window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FilterLastFilter));
    QCOMPARE(view->history_count(), history);
    QVERIFY(filter_last_error(*view).contains(QStringLiteral("8-bit")));
    QVERIFY(window_->closeActiveDocument(false));
}

#include "tst_adaptive_wide_angle_cases.inc"

PICTURA_QT_TEST_MAIN(AdaptiveWideAngleTest)
#include "tst_adaptive_wide_angle.moc"
