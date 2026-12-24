#include <QtTest/QtTest>

#include <QtCore/QSysInfo>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include <functional>
#include <memory>
#include <vector>

#include "commands.h"
#include "filter_commands.h"
#include "frame.h"
#include "api/filters_bridge.h"
#include "api/engine_bridge.h"

#include "vp_canvas.h"
#include "vp_dialog.h"
#include "vp_options.h"

#include "qt_test_support.h"
#include "filter_preview_watchdog.h"
#include "filter_workspace_profile.h"
#include "filter_stage_cancel_test.h"

using pictura::VanishingPointDialog;
using pictura::VpCanvas;

namespace {

struct PreviewHold {
    explicit PreviewHold(uint64_t value)
        : id(value), watchdog([value] { pictura::vp_preview_hold_release_for_test(value); }) {}
    uint64_t id;
    pictura::test::WorkerWatchdog watchdog;
};

const QStringList kVpPath = {QStringLiteral("Filter"), QStringLiteral("Vanishing Point…")};
// A square-on plane inside the 400×300 test documents: 200×180 px.
const QList<QPointF> kSquare = {QPointF(100, 60), QPointF(300, 60), QPointF(300, 240),
                                QPointF(100, 240)};

VanishingPointDialog* openVpDialog()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<VanishingPointDialog*>(widget);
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

void drag(VpCanvas* canvas, const QPointF& from, const QPointF& to,
          Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planeInputBlockedForTest(), 10000);
    const QPointF a = canvas->toWidget(from);
    const QPointF b = canvas->toWidget(to);
    sendMouse(canvas, QEvent::MouseButtonPress, a, Qt::LeftButton, Qt::LeftButton, modifiers);
    for (int i = 1; i <= 5; ++i) {
        sendMouse(canvas, QEvent::MouseMove, a + (b - a) * (i / 5.0), Qt::NoButton, Qt::LeftButton,
                  modifiers);
    }
    sendMouse(canvas, QEvent::MouseButtonRelease, b, Qt::LeftButton, Qt::NoButton, modifiers);
}

void click(VpCanvas* canvas, const QPointF& document,
           Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planeInputBlockedForTest(), 10000);
    const QPointF at = canvas->toWidget(document);
    sendMouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, modifiers);
    sendMouse(canvas, QEvent::MouseButtonRelease, at, Qt::LeftButton, Qt::NoButton, modifiers);
}

void makePlane(VanishingPointDialog* dialog, const QList<QPointF>& corners)
{
    dialog->selectTool(VanishingPointDialog::CreatePlane);
    for (const QPointF& p : corners) {
        click(dialog->canvas(), p);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->canvas()->planesPendingForTest(), 10000);
}

// Put a `w`×`h` block of `colour` on the app clipboard.
void clipColour(int w, int h, const QColor& colour)
{
    std::vector<std::uint8_t> rgba;
    for (int i = 0; i < w * h; ++i) {
        rgba.insert(rgba.end(), {std::uint8_t(colour.red()), std::uint8_t(colour.green()),
                                 std::uint8_t(colour.blue()), 255});
    }
    QVERIFY(pictura::clipboard_import(w, h, ::rust::Slice<const std::uint8_t>(rgba.data(), rgba.size())));
}

QColor at(const QImage& image, int x, int y)
{
    return image.pixelColor(x, y);
}

} // namespace

class VanishingPointRetouchTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void optionsFollowTheTool();
    void ctrlVPastesIntoThePlane();
    void pastedFloatCommitsOnOk();
    void okAppliesAStrokeAsOneState();
    void stampAndEyedropperWork();
    void bracketsChangeDiameter();
    void largePreviewProgressesInBatches();
    void previewWorkerKeepsEditsAndCoalesces();
    void previewCloseCancelsAndReaps();
    void previewRejectsStaleSnapshot();
    void previewPublicationProfilesFullAndPartialFrames();
    void mergeRejectsCompletedThenCancelled();
    void mergeRetirementRetriesAfterClose();
    void lifecycleCancelsOpenAndFinish();
    void lifecycleClosesWithView();
    void planePresentationBatchesAndCoalesces();
    void profileWorkspaceStages();
    void profileStageCancellation();
    void stagedFloatToolSwitchKeepsUndo();
    void stagedFloatImplicitEdits_data();
    void stagedFloatImplicitEdits();
    void stagedFloatInputResetsAtRelease();
    void stagedFloatShortcutEndsDrag();
    void stagedFloatFollowUp();
    void stagedFloatNoOpKeepsPreview();
    void stagedFloatCancelAndStaleResults();

private:
    pictura::PictureView* fresh(const QString& name);
    std::unique_ptr<VanishingPointDialog> showDialog();
    bool runCommand(const std::function<void(VanishingPointDialog*)>& body);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void VanishingPointRetouchTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

pictura::PictureView* VanishingPointRetouchTest::fresh(const QString& name)
{
    if (!window_->newDocument(name, 400, 300, QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
        return nullptr;
    }
    return window_->activeView();
}

std::unique_ptr<VanishingPointDialog> VanishingPointRetouchTest::showDialog()
{
    if (!fresh(QStringLiteral("vp"))) {
        return nullptr;
    }
    auto dialog = std::make_unique<VanishingPointDialog>(window_->activeView(),
                                                         QStringLiteral("vp.png"));
    dialog->show();
    if (!QTest::qWaitForWindowExposed(dialog.get())) {
        return nullptr;
    }
    if (!QTest::qWaitFor([&] {
            return !dialog->canvas()->previewPending() && !dialog->canvas()->previewImage().isNull();
        }, 10000)) {
        return nullptr;
    }
    if (!QTest::qWaitFor([&] { return !dialog->canvas()->planesPendingForTest(); }, 10000)) {
        return nullptr;
    }
    return dialog;
}

bool VanishingPointRetouchTest::runCommand(const std::function<void(VanishingPointDialog*)>& body)
{
    // A refused command never spins a modal loop, so the timer owns copies.
    auto opened = std::make_shared<bool>(false);
    auto* timer = new QTimer(window_.get());
    connect(timer, &QTimer::timeout, timer, [opened, body, timer] {
        if (VanishingPointDialog* dialog = openVpDialog(); dialog && dialog->sessionReady() && !dialog->canvas()->planesPendingForTest()) {
            timer->stop();
            *opened = true;
            body(dialog);
            timer->deleteLater();
        }
    });
    timer->start(10);
    window_->registry()->dispatch(pictura::commandIdForPath(kVpPath));
    if (!*opened) {
        delete timer;
    }
    return *opened;
}

void VanishingPointRetouchTest::mergeRejectsCompletedThenCancelled()
{
    QImage base(32, 24, QImage::Format_RGBA8888);
    base.fill(QColor(30, 60, 90, 160));
    QImage patch(8, 6, QImage::Format_RGBA8888);
    patch.fill(QColor(200, 40, 20, 100));
    const QRect area(7, 9, 8, 6);
    QImage expected = base.copy();
    {
        QPainter painter(&expected);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawImage(area.topLeft(), patch);
    }
    pictura::VpPreviewMerge merge;
    QVERIFY(merge.start(base, patch, area));
    QTRY_VERIFY_WITH_TIMEOUT(merge.finished(), 10000);
    bool failed = true;
    QCOMPARE(merge.take(&failed), expected);
    QVERIFY(!failed);
    QVERIFY(merge.start(base, patch, area));
    QTRY_VERIFY_WITH_TIMEOUT(merge.computedForTest(), 10000);
    merge.cancel();
    QTRY_VERIFY_WITH_TIMEOUT(merge.finished(), 10000);
    failed = true;
    QVERIFY(merge.take(&failed).isNull());
    QVERIFY(!failed);
}

void VanishingPointRetouchTest::mergeRetirementRetriesAfterClose()
{
    QTRY_VERIFY_WITH_TIMEOUT(pictura::VpPreviewMerge::reap(), 10000);
    QImage base(64, 64, QImage::Format_RGBA8888);
    base.fill(Qt::white);
    QImage patch(16, 16, QImage::Format_RGBA8888);
    patch.fill(Qt::red);
    const QRect area(8, 8, 16, 16);
    {
        pictura::VpPreviewMerge merge;
        QVERIFY(merge.start(base, patch, area));
        QTRY_VERIFY_WITH_TIMEOUT(merge.finished(), 10000);
        pictura::VpPreviewMerge::failNextImageRetireForTest();
        merge.retire();
        QCOMPARE(pictura::VpPreviewMerge::retiredImageCountForTest(), size_t(1));
    }
    QTRY_VERIFY_WITH_TIMEOUT(pictura::VpPreviewMerge::reap(), 10000);
    pictura::VpPreviewMerge::holdWorkerForTest();
    pictura::test::WorkerWatchdog watchdog([] { pictura::VpPreviewMerge::releaseWorkerForTest(); });
    {
        pictura::VpPreviewMerge merge;
        QVERIFY(merge.start(base, patch, area));
        QTRY_VERIFY_WITH_TIMEOUT(pictura::VpPreviewMerge::workerHeldForTest(), 10000);
        merge.retire();
        QVERIFY(!pictura::VpPreviewMerge::reap());
        pictura::VpPreviewMerge::releaseWorkerForTest();
    }
    QTRY_VERIFY_WITH_TIMEOUT(pictura::VpPreviewMerge::reap(), 10000);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
}

void VanishingPointRetouchTest::lifecycleCancelsOpenAndFinish()
{
    auto* view = fresh(QStringLiteral("vp-lifecycle"));
    QVERIFY(view);
    const QImage original = view->image();
    const int history = view->history_count();
    const bool dirty = view->is_dirty();
    pictura::filter_preview_hold_for_test(*view, true);
    const auto openingId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog openingWatchdog([openingId] {
        pictura::filter_preview_release_from_any_thread_for_test(openingId);
    });
    {
        VanishingPointDialog dialog(view, QStringLiteral("held"));
        dialog.show();
        QVERIFY(dialog.ready());
        QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);
        QVERIFY(!dialog.sessionReady());
        QVERIFY(!dialog.canvas()->isEnabled());
        dialog.accept();
        QVERIFY(!dialog.sessionReady());
        dialog.reject();
        QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_lifecycle_reap(), 10000);
    }
    openingWatchdog.stop();
    QVERIFY(!openingWatchdog.fired());
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);

    pictura::filter_preview_hold_for_test(*view, false);
    VanishingPointDialog dialog(view, QStringLiteral("finish"));
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(dialog.sessionReady(), 10000);
    makePlane(&dialog, kSquare);
    dialog.selectTool(VanishingPointDialog::Brush);
    dialog.options()->setColour(Qt::red);
    click(dialog.canvas(), QPointF(150, 150));
    pictura::filter_preview_hold_for_test(*view, true);
    const auto finishingId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog finishingWatchdog([finishingId] {
        pictura::filter_preview_release_from_any_thread_for_test(finishingId);
    });
    dialog.accept();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);
    QVERIFY(!dialog.canvas()->isEnabled());
    dialog.reject();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_lifecycle_reap(), 10000);
    finishingWatchdog.stop();
    QVERIFY(!finishingWatchdog.fired());
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);
    pictura::filter_preview_hold_for_test(*view, false);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_lifecycle_reap() && pictura::VpPreviewMerge::reap(), 10000);
    VanishingPointDialog reopened(view, QStringLiteral("reopened"));
    reopened.show();
    QTRY_VERIFY_WITH_TIMEOUT(reopened.sessionReady(), 10000);
    QCOMPARE(pictura::vp_plane_count(), 0);
    reopened.reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::lifecycleClosesWithView()
{
    auto* view = fresh(QStringLiteral("vp-closed-view"));
    QVERIFY(view);
    pictura::filter_preview_hold_for_test(*view, true);
    const auto id = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([id] {
        pictura::filter_preview_release_from_any_thread_for_test(id);
    });
    VanishingPointDialog dialog(view, QStringLiteral("held"));
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::filter_preview_checkpoint_reached(*view), 10000);
    QVERIFY(window_->closeActiveDocument(false));
    QTRY_VERIFY_WITH_TIMEOUT(!dialog.isVisible(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_lifecycle_reap(), 10000);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
}

void VanishingPointRetouchTest::planePresentationBatchesAndCoalesces()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    VpCanvas* canvas = dialog->canvas();
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest(), 10000);
    const double corners[] = {100, 60, 300, 60, 300, 240, 100, 240};
    for (int i = 0; i < 20; ++i) {
        QCOMPARE(pictura::vp_create(rust::Slice<const double>(corners, 8)), i);
    }
    canvas->refreshAll();
    QVERIFY(canvas->planesPendingForTest());
    QCOMPARE(canvas->displayedPlaneCountForTest(), 0);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest(), 10000);
    QCOMPARE(canvas->displayedPlaneCountForTest(), 20);
    QCOMPARE(canvas->displayedActiveForTest(), 19);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::white));
    dialog->selectTool(VanishingPointDialog::Brush);
    dialog->options()->setColour(Qt::red);
    PreviewHold hold{pictura::vp_preview_hold_for_test()};
    QVERIFY(hold.id != 0);
    click(canvas, QPointF(150, 150));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_hold_reached_for_test(hold.id), 10000);
    pictura::vp_set_active(19);
    QVERIFY(pictura::vp_delete_active());
    canvas->refreshAll();
    QVERIFY(canvas->planesPendingForTest());
    QCOMPARE(canvas->displayedPlaneCountForTest(), 20);
    QCOMPARE(canvas->displayedActiveForTest(), 19);
    const int activeWhilePending = pictura::vp_active();
    dialog->selectTool(VanishingPointDialog::EditPlane);
    const QPointF blocked = canvas->toWidget(QPointF(100, 60));
    sendMouse(canvas, QEvent::MouseButtonPress, blocked, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    sendMouse(canvas, QEvent::MouseButtonRelease, blocked, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCOMPARE(pictura::vp_active(), activeWhilePending);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::white));
    pictura::vp_preview_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest() && !canvas->previewPending(), 10000);
    QCOMPARE(canvas->displayedPlaneCountForTest(), 19);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::red));
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    pictura::vp_set_active(18);
    QVERIFY(pictura::vp_delete_active());
    canvas->refreshAll();
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest(), 10000);
    QCOMPARE(canvas->displayedPlaneCountForTest(), 18);
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::largePreviewProgressesInBatches()
{
    QVERIFY(window_->newDocument(QStringLiteral("vp-large"), 1024, 1024, QStringLiteral("rgb"),
                                 8, QStringLiteral("white")));
    int captureTurns = 0;
    bool shortIntervals = true;
    VanishingPointDialog dialog(window_->activeView(), QStringLiteral("vp-large"));
    auto* canvas = dialog.canvas();
    auto* timer = canvas->findChild<QTimer*>(QStringLiteral("vpPreviewTimer"));
    QVERIFY(timer);
    connect(timer, &QTimer::timeout, &dialog, [&] {
        if (pictura::vp_preview_capture_pending_for_test()) {
            ++captureTurns;
            shortIntervals &= timer->interval() > 0 && timer->interval() < 16;
        }
    });
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending() && !canvas->previewImage().isNull(), 10000);
    QVERIFY(captureTurns > 0 && captureTurns <= 8);
    QVERIFY(shortIntervals);
    QCOMPARE(timer->interval(), 16);
    QCOMPARE(canvas->previewImage().size(), QSize(1024, 1024));
    QCOMPARE(at(canvas->previewImage(), 1023, 1023), QColor(Qt::white));
    dialog.reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::previewWorkerKeepsEditsAndCoalesces()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    makePlane(dialog.get(), kSquare);
    VpCanvas* canvas = dialog->canvas();
    pictura::PictureView* view = window_->activeView();
    const QImage original = view->image();
    const int history = view->history_count();
    dialog->selectTool(VanishingPointDialog::Brush);
    dialog->findChild<QSpinBox*>(QStringLiteral("vpBrushDiameter"))->setValue(20);
    dialog->options()->setColour(Qt::red);
    PreviewHold hold{pictura::vp_preview_hold_for_test()};
    QVERIFY(hold.id != 0);
    click(canvas, QPointF(150, 150));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_hold_reached_for_test(hold.id), 10000);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::white));
    dialog->options()->setColour(Qt::blue);
    click(canvas, QPointF(250, 150));
    pictura::vp_preview_hold_release_for_test(hold.id);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending(), 10000);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::red));
    QCOMPARE(at(canvas->previewImage(), 250, 150), QColor(Qt::blue));
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::previewCloseCancelsAndReaps()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    makePlane(dialog.get(), kSquare);
    pictura::PictureView* view = window_->activeView();
    const QImage original = view->image();
    const int history = view->history_count();
    dialog->selectTool(VanishingPointDialog::Brush);
    dialog->options()->setColour(Qt::red);
    PreviewHold hold{pictura::vp_preview_hold_for_test()};
    QVERIFY(hold.id != 0);
    click(dialog->canvas(), QPointF(150, 150));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_hold_reached_for_test(hold.id), 10000);
    dialog->reject();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_hold_stopped_for_test(hold.id), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_reap() && pictura::VpPreviewMerge::reap(), 10000);
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    hold.watchdog.stop();
    QVERIFY(!hold.watchdog.fired());
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::previewRejectsStaleSnapshot()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    makePlane(dialog.get(), kSquare);
    VpCanvas* canvas = dialog->canvas();
    dialog->selectTool(VanishingPointDialog::Brush);
    dialog->options()->setColour(Qt::red);
    canvas->pausePreviewTakeForTest(true);
    click(canvas, QPointF(150, 150));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_ready(), 10000);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::white));
    pictura::vp_set_brush_colour(20, 30, 40);
    canvas->pausePreviewTakeForTest(false);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending(), 10000);
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::red));
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::previewPublicationProfilesFullAndPartialFrames()
{
    {
        auto* view = fresh(QStringLiteral("vp-full-frame"));
        QVERIFY(view);
        VanishingPointDialog dialog(view, QStringLiteral("vp-full-frame"));
        pictura::FilterWorkspaceCancellation probe("vp-preview-publish", dialog);
        dialog.show();
        QTRY_VERIFY_WITH_TIMEOUT(probe.sample().dispatch >= 0, 10000);
        QCOMPARE(probe.sample().work, qint64(1));
        QVERIFY(!dialog.isVisible());
        QVERIFY(window_->closeActiveDocument(false));
        QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_lifecycle_reap() && pictura::VpPreviewMerge::reap(), 10000);
    }

    auto dialog = showDialog();
    QVERIFY(dialog);
    makePlane(dialog.get(), kSquare);
    auto* canvas = dialog->canvas();
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending(), 10000);
    dialog->selectTool(VanishingPointDialog::Brush);
    dialog->options()->setColour(Qt::red);
    pictura::FilterWorkspaceCancellation probe("vp-preview-publish", *dialog);
    pictura::VpPreviewMerge::holdWorkerForTest();
    pictura::test::WorkerWatchdog mergeWatchdog([] { pictura::VpPreviewMerge::releaseWorkerForTest(); });
    click(canvas, QPointF(150, 150));
    QTRY_VERIFY_WITH_TIMEOUT(pictura::VpPreviewMerge::workerHeldForTest(), 10000);
    pictura::vp_set_brush_colour(20, 30, 40);
    PreviewHold retry{pictura::vp_preview_hold_for_test()};
    QVERIFY(retry.id != 0);

    pictura::VpPreviewMerge::releaseWorkerForTest();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_preview_hold_reached_for_test(retry.id), 10000);
    QCOMPARE(probe.sample().elapsed, qint64(-1));
    QCOMPARE(at(canvas->previewImage(), 150, 150), QColor(Qt::white));

    pictura::vp_preview_hold_release_for_test(retry.id);
    QTRY_VERIFY_WITH_TIMEOUT(probe.sample().dispatch >= 0, 10000);
    QCOMPARE(probe.sample().work, qint64(1));
    QVERIFY(!dialog->isVisible());
    mergeWatchdog.stop();
    QVERIFY(!mergeWatchdog.fired());
    retry.watchdog.stop();
    QVERIFY(!retry.watchdog.fired());
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::optionsFollowTheTool()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    auto shown = [&](const char* name) {
        QWidget* w = dialog->findChild<QWidget*>(QString::fromLatin1(name));
        return w && w->isVisibleTo(dialog.get());
    };
    auto spin = [&](const char* name) { return dialog->findChild<QSpinBox*>(QString::fromLatin1(name)); };
    auto items = [&](const char* name) {
        QStringList out;
        auto* box = dialog->findChild<QComboBox*>(QString::fromLatin1(name));
        for (int i = 0; box && i < box->count(); ++i) {
            out << box->itemText(i);
        }
        return out;
    };
    const QStringList heal = {QStringLiteral("Off"), QStringLiteral("Luminance"), QStringLiteral("On")};

    dialog->selectTool(VanishingPointDialog::EditPlane);
    QVERIFY(shown("vpGridSize") && shown("vpAngle") && !shown("vpFeather"));

    dialog->selectTool(VanishingPointDialog::Marquee);
    QVERIFY(shown("vpFeather") && shown("vpMoveMode") && !shown("vpGridSize"));
    QCOMPARE(spin("vpFeather")->value(), 0);
    QCOMPARE(spin("vpFeather")->maximum(), 250);
    QCOMPARE(spin("vpMarqueeOpacity")->value(), 100);
    QCOMPARE(items("vpMarqueeHeal"), heal);
    QCOMPARE(items("vpMoveMode"), QStringList({QStringLiteral("Destination"), QStringLiteral("Source")}));

    dialog->selectTool(VanishingPointDialog::Stamp);
    QVERIFY(shown("vpStampDiameter") && shown("vpAligned") && !shown("vpBrushColour"));
    QCOMPARE(spin("vpStampDiameter")->value(), 100);
    QCOMPARE(spin("vpStampDiameter")->minimum(), 1);
    QCOMPARE(spin("vpStampDiameter")->maximum(), 5000);
    QCOMPARE(spin("vpStampHardness")->maximum(), 100);
    QCOMPARE(items("vpStampHeal"), heal);
    QVERIFY(dialog->findChild<QCheckBox*>(QStringLiteral("vpAligned"))->isChecked());

    dialog->selectTool(VanishingPointDialog::Brush);
    QVERIFY(shown("vpBrushDiameter") && shown("vpBrushColour") && !shown("vpAligned"));
    QCOMPARE(spin("vpBrushOpacity")->value(), 100);

    dialog->selectTool(VanishingPointDialog::Transform);
    QVERIFY(shown("vpFlip") && shown("vpFlop"));

    dialog->selectTool(VanishingPointDialog::Eyedropper);
    QVERIFY(shown("vpEyedropperColour") && !shown("vpBrushDiameter"));

    dialog->selectTool(VanishingPointDialog::Hand);
    QVERIFY(!shown("vpGridSize") && !shown("vpFeather"));
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::ctrlVPastesIntoThePlane()
{
    clipColour(40, 30, Qt::red);
    {
        auto dialog = showDialog();
        QVERIFY(dialog);
        QTest::keyClick(dialog.get(), Qt::Key_V, Qt::ControlModifier);
        QVERIFY(!pictura::vp_has_float());
        QVERIFY(dialog->helpLine()->text().contains(QStringLiteral("plane")));
        dialog->reject();
        QVERIFY(window_->closeActiveDocument(false));
    }
    auto dialog = showDialog();
    QVERIFY(dialog);
    makePlane(dialog.get(), kSquare);
    QTest::keyClick(dialog.get(), Qt::Key_V, Qt::ControlModifier);
    QVERIFY(pictura::vp_has_float());
    QCOMPARE(dialog->tool(), int(VanishingPointDialog::Marquee));
    QCOMPARE(pictura::vp_float_corners().size(), size_t(8));
    QTest::keyClick(dialog.get(), Qt::Key_T, Qt::ControlModifier);
    QCOMPARE(dialog->tool(), int(VanishingPointDialog::Transform));
    // The preview shows the floating red block at the plane's centre.
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->canvas()->previewPending() && !dialog->canvas()->previewImage().isNull(), 10000);
    QCOMPARE(at(dialog->canvas()->previewImage(), 200, 150), QColor(Qt::red));
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::pastedFloatCommitsOnOk()
{
    clipColour(40, 40, Qt::red);
    pictura::PictureView* view = fresh(QStringLiteral("paste"));
    QVERIFY(view);
    const int history = view->history_count();
    QVERIFY(runCommand([](VanishingPointDialog* dialog) {
        makePlane(dialog, kSquare);
        QVERIFY(dialog->paste());
        drag(dialog->canvas(), QPointF(200, 150), QPointF(230, 170));
        dialog->accept();
    }));
    QCOMPARE(view->history_count(), history + 1);
    const QImage image = view->image();
    QCOMPARE(at(image, 230, 170), QColor(Qt::red));
    QCOMPARE(at(image, 200, 150), QColor(Qt::white));
    QCOMPARE(at(image, 50, 20), QColor(Qt::white));
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::okAppliesAStrokeAsOneState()
{
    pictura::PictureView* view = fresh(QStringLiteral("stroke"));
    QVERIFY(view);
    const QImage document = view->image();
    const int history = view->history_count();
    auto stroke = [](VanishingPointDialog* dialog) {
        makePlane(dialog, kSquare);
        dialog->selectTool(VanishingPointDialog::Brush);
        dialog->findChild<QSpinBox*>(QStringLiteral("vpBrushDiameter"))->setValue(20);
        drag(dialog->canvas(), QPointF(150, 150), QPointF(250, 150));
    };
    QVERIFY(runCommand([&](VanishingPointDialog* dialog) {
        stroke(dialog);
        dialog->reject();
    }));
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), document);

    QVERIFY(runCommand([&](VanishingPointDialog* dialog) {
        stroke(dialog);
        dialog->accept();
    }));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->history_label(view->history_count() - 1).contains(QStringLiteral("Vanishing Point")));
    const QImage image = view->image();
    QCOMPARE(at(image, 200, 150), QColor(Qt::black));
    QCOMPARE(at(image, 200, 200), QColor(Qt::white));
    QCOMPARE(at(image, 50, 150), QColor(Qt::white));
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::stampAndEyedropperWork()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    makePlane(dialog.get(), kSquare);
    VpCanvas* canvas = dialog->canvas();
    // Paint a red patch, then clone it beside itself.
    dialog->options()->setColour(Qt::red);
    dialog->selectTool(VanishingPointDialog::Brush);
    dialog->findChild<QSpinBox*>(QStringLiteral("vpBrushDiameter"))->setValue(30);
    click(canvas, QPointF(150, 150));
    dialog->selectTool(VanishingPointDialog::Stamp);
    dialog->findChild<QSpinBox*>(QStringLiteral("vpStampDiameter"))->setValue(10);
    click(canvas, QPointF(250, 150));
    QVERIFY(dialog->helpLine()->text().contains(QStringLiteral("source")));
    click(canvas, QPointF(150, 150), Qt::AltModifier);
    click(canvas, QPointF(250, 200));
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending() && !canvas->previewImage().isNull(), 10000);
    QCOMPARE(at(canvas->previewImage(), 250, 200), QColor(Qt::red));
    // The Eyedropper picks it back as Brush Color.
    dialog->options()->setColour(Qt::blue);
    dialog->selectTool(VanishingPointDialog::Eyedropper);
    click(canvas, QPointF(250, 200));
    QCOMPARE(dialog->options()->colour(), QColor(Qt::red));
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::bracketsChangeDiameter()
{
    auto dialog = showDialog();
    QVERIFY(dialog);
    dialog->selectTool(VanishingPointDialog::Brush);
    auto* diameter = dialog->findChild<QSpinBox*>(QStringLiteral("vpBrushDiameter"));
    QCOMPARE(diameter->value(), 100);
    QTest::keyClick(dialog.get(), Qt::Key_BracketRight);
    QCOMPARE(diameter->value(), 150);
    QTest::keyClick(dialog.get(), Qt::Key_BracketLeft);
    QCOMPARE(diameter->value(), 100);
    dialog->reject();
    QVERIFY(window_->closeActiveDocument(false));
}

namespace {

constexpr int kProfileDepth = 32;
constexpr int kProfileFullFrameSetupMs = 40000;
constexpr double kProfileRoot[] = {1200, 700, 4200, 700, 4200, 3300, 1200, 3300};

bool waitForProfileSetupFrame(VanishingPointDialog& dialog, VpCanvas& canvas)
{
    return QTest::qWaitFor([&] {
        return dialog.sessionReady() && !canvas.previewPending() && !canvas.planesPendingForTest()
               && !canvas.previewImage().isNull() && !pictura::vp_preview_busy();
    }, kProfileFullFrameSetupMs);
}

void installProfilePlanes(VpCanvas& canvas, int depth = kProfileDepth)
{
    const auto& root = kProfileRoot;
    QCOMPARE(pictura::vp_create(rust::Slice<const double>(root, 8)), 0);
    pictura::vp_set_grid_size(24);
    for (int parent = 0; parent < depth; ++parent) {
        const int edge = parent == 0 ? 1 : 2;
        const auto nodes = pictura::vp_plane_edge_nodes(parent);
        QCOMPARE(nodes.size(), size_t(8));
        QVERIFY(pictura::vp_drag_begin(parent, 1, edge, 1, nodes[edge * 2], nodes[edge * 2 + 1]));
        pictura::vp_drag_end();
        QCOMPARE(pictura::vp_active(), parent + 1);
        QVERIFY(pictura::vp_set_angle(0.0));
        QCOMPARE(pictura::vp_plane_validity(parent + 1), 0);
    }
    QVERIFY(pictura::vp_plane_grid_lines(depth).size() > 0);
    canvas.refreshAll();
    QTRY_COMPARE_WITH_TIMEOUT(canvas.displayedPlaneCountForTest(), depth + 1, 20000);
}

} // namespace

void VanishingPointRetouchTest::profileWorkspaceStages()
{
    if (!pictura::FilterWorkspaceStage::enabled()) {
        QSKIP("Set PICTURA_PROFILE_FILTER_WORKSPACES to trace workspace stages");
    }
    qInfo().noquote() << "VP workspace fixture" << QSysInfo::currentCpuArchitecture()
                      << QSysInfo::prettyProductName() << QApplication::platformName()
                      << "6000x4000 RGB8 depth=" << kProfileDepth << "grid=24 brush=96 stamp=32 float=120x120 heal=on";
    QVERIFY(window_->newDocument(QStringLiteral("Vanishing Point profile"), 6000, 4000,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    QVERIFY(view);
    const QImage original = view->image();
    const int history = view->history_count();
    const bool dirty = view->is_dirty();
    VanishingPointDialog dialog(view, QStringLiteral("Vanishing Point profile"));
    VpCanvas* canvas = dialog.canvas();
    dialog.show();
    QVERIFY(waitForProfileSetupFrame(dialog, *canvas));

    installProfilePlanes(*canvas);
    QCOMPARE(canvas->displayedPlaneCountForTest(), kProfileDepth + 1);
    const auto& root = kProfileRoot;
    QVERIFY(!canvas->grab().isNull());
    const QPointF centre(2700, 2000);
    dialog.selectTool(VanishingPointDialog::EditPlane);
    click(canvas, centre, Qt::ControlModifier);
    QCOMPARE(pictura::vp_active(), 0);
    drag(canvas, QPointF(root[0], root[1]), QPointF(root[0] + 30, root[1] + 30));

    dialog.selectTool(VanishingPointDialog::Marquee);
    drag(canvas, QPointF(1800, 1400), QPointF(2100, 1700));
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest(), 20000);
    QVERIFY(pictura::vp_has_marquee());
    sendMouse(canvas, QEvent::MouseButtonDblClick, canvas->toWidget(centre), Qt::LeftButton,
              Qt::LeftButton, Qt::NoModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest(), 20000);
    clipColour(120, 120, Qt::red);
    QVERIFY(dialog.paste());
    QVERIFY(pictura::vp_has_float());
    auto* heal = dialog.findChild<QComboBox*>(QStringLiteral("vpMarqueeHeal"));
    QVERIFY(heal);
    heal->setCurrentIndex(2);
    dialog.selectTool(VanishingPointDialog::Transform);
    canvas->refreshAll();
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest() && !canvas->previewPending(),
                             kProfileFullFrameSetupMs);
    const auto corners = pictura::vp_float_corners();
    QCOMPARE(corners.size(), size_t(8));
    const QPointF floatCentre((corners[0] + corners[4]) / 2, (corners[1] + corners[5]) / 2);
    drag(canvas, floatCentre, floatCentre + QPointF(60, 40));
    const auto moved = pictura::vp_float_corners();
    QCOMPARE(moved.size(), size_t(8));
    QVERIFY(moved[0] > corners[0] && moved[1] > corners[1]);

    dialog.selectTool(VanishingPointDialog::Brush);
    QTRY_VERIFY_WITH_TIMEOUT(dialog.sessionReady() && !canvas->planesPendingForTest()
                                 && !canvas->previewPending(), kProfileFullFrameSetupMs);
    QVERIFY(!pictura::vp_has_float());
    dialog.options()->setColour(Qt::blue);
    auto* brush = dialog.findChild<QSpinBox*>(QStringLiteral("vpBrushDiameter"));
    QVERIFY(brush);
    brush->setValue(96);
    drag(canvas, QPointF(2100, 2200), QPointF(2500, 2200));
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending(), 20000);
    QCOMPARE(at(canvas->previewImage(), 2300, 2200), QColor(Qt::blue));

    dialog.selectTool(VanishingPointDialog::Stamp);
    auto* stamp = dialog.findChild<QSpinBox*>(QStringLiteral("vpStampDiameter"));
    QVERIFY(stamp);
    stamp->setValue(32);
    click(canvas, QPointF(2300, 2200), Qt::AltModifier);
    drag(canvas, QPointF(2300, 2500), QPointF(2500, 2500));
    QTRY_VERIFY_WITH_TIMEOUT(!canvas->previewPending(), 20000);
    QCOMPARE(at(canvas->previewImage(), 2300, 2500), QColor(Qt::blue));
    dialog.selectTool(VanishingPointDialog::Eyedropper);
    dialog.options()->setColour(Qt::green);
    click(canvas, QPointF(2300, 2500));
    QCOMPARE(dialog.options()->colour(), QColor(Qt::blue));

    dialog.reject();
    QTRY_VERIFY_WITH_TIMEOUT(pictura::vp_lifecycle_reap() && pictura::VpPreviewMerge::reap(), 20000);
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);
    QVERIFY(window_->closeActiveDocument(false));
}

void VanishingPointRetouchTest::profileStageCancellation()
{
    const QByteArray name = qgetenv("PICTURA_FILTER_CANCEL_STAGE");
    if (name.isEmpty()) { QSKIP("Set PICTURA_FILTER_CANCEL_STAGE to a Vanishing Point stage"); }
    const QList<QByteArray> parts = name.split('/');
    QVERIFY(parts.size() == 1 || parts.size() == 2);
    const QByteArray scope = parts.front();
    const QByteArray stage = parts.back();
    const bool worker = parts.size() == 2;
    const bool opening = scope == "vp-open";
    const bool finishing = scope == "vp-finish";
    const bool dropping = scope == "vp-float-edit";
    const bool toolStage = stage.startsWith("vp-tool-");
    bool validTool = false;
    const int tool = qEnvironmentVariableIntValue("PICTURA_FILTER_CANCEL_TOOL", &validTool);
    if (toolStage) { QVERIFY(validTool && tool >= 2 && tool <= 5); }

    window_->resize(1100, 800);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QVERIFY(window_->newDocument(QStringLiteral("VP cancellation"), 6000, 4000,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    QVERIFY(view);
    if (opening) { QCOMPARE(view->duplicate_layer(0), 1); }
    const QImage original = view->image();
    const int history = view->history_count();
    const bool dirty = view->is_dirty();
    const QByteArray selection = pictura::test::profileSelectionBytes(*view);
    QVERIFY(window_->imageView());
    pictura::test::reportFilterStagePlatform(name, *window_->imageView());

    pictura::test::FilterStageWorkerProbe rustProbe;
    if (opening) { QVERIFY(rustProbe.arm(scope, stage)); }
    VanishingPointDialog dialog(view, QStringLiteral("VP cancellation"));
    VpCanvas* canvas = dialog.canvas();
    dialog.show();

    std::unique_ptr<pictura::FilterWorkspaceCancellation> uiProbe;
    const QPointF centre(2700, 2000);
    QPointF toolStart = centre;
    if (!opening) {
        QVERIFY(waitForProfileSetupFrame(dialog, *canvas));
        const int depth = stage == "vp-map-root" ? 144 : kProfileDepth;
        installProfilePlanes(*canvas, depth);
        QCOMPARE(canvas->displayedPlaneCountForTest(), depth + 1);
        pictura::vp_set_active(0);
        canvas->refreshAll();
        QTRY_VERIFY_WITH_TIMEOUT(!canvas->planesPendingForTest() && !canvas->previewPending(), 20000);

        if (dropping || (toolStage && tool == VanishingPointDialog::Transform)) {
            clipColour(120, 120, Qt::red);
            QVERIFY(dialog.paste());
            auto* heal = dialog.findChild<QComboBox*>(QStringLiteral("vpMarqueeHeal"));
            QVERIFY(heal);
            heal->setCurrentIndex(2);
            canvas->refreshAll();
            QVERIFY(waitForProfileSetupFrame(dialog, *canvas));
            QVERIFY(pictura::vp_has_float());
            if (toolStage) {
                const auto corners = pictura::vp_float_corners();
                QCOMPARE(corners.size(), size_t(8));
                toolStart = QPointF((corners[0] + corners[4]) / 2, (corners[1] + corners[5]) / 2);
            }
        }
        if (worker) {
            QVERIFY(rustProbe.arm(scope, stage));
        } else {
            qint64 minimumCount = 0;
            if (stage == "vp-grid-prepare" || stage == "vp-preview-capture") {
                minimumCount = 1;
            } else if (stage == "vp-grid-draw") {
                minimumCount = kProfileDepth + 1;
            }
            uiProbe = std::make_unique<pictura::FilterWorkspaceCancellation>(
                stage, dialog, toolStage ? tool : -1, minimumCount);
        }

        if (finishing) {
            dialog.renderGridsAction()->setChecked(true);
            dialog.accept();
        } else if (stage == "vp-grid-prepare") {
            canvas->refreshAll();
        } else if (stage == "vp-grid-draw") {
            QVERIFY(!canvas->grab().isNull());
        } else if (stage.startsWith("vp-plane-")) {
            dialog.selectTool(VanishingPointDialog::EditPlane);
            if (stage == "vp-plane-cycle") {
                click(canvas, centre, Qt::ControlModifier);
            } else {
                const QPointF corner(kProfileRoot[0], kProfileRoot[1]);
                drag(canvas, corner, corner + QPointF(30, 30));
            }
        } else if (stage == "vp-select-plane") {
            dialog.selectTool(VanishingPointDialog::Marquee);
            sendMouse(canvas, QEvent::MouseButtonDblClick, canvas->toWidget(centre), Qt::LeftButton,
                      Qt::LeftButton, Qt::NoModifier);
        } else if (stage == "vp-eyedropper") {
            dialog.selectTool(VanishingPointDialog::Eyedropper);
            click(canvas, centre);
        } else if (dropping) {
            dialog.selectTool(VanishingPointDialog::Brush);
        } else if (toolStage && tool != VanishingPointDialog::Brush) {
            dialog.selectTool(tool);
            if (tool == VanishingPointDialog::Stamp) {
                QVERIFY(pictura::vp_stamp_source(2200, 2000));
            }
            drag(canvas, toolStart, toolStart + QPointF(180, 90));
        } else {
            dialog.selectTool(VanishingPointDialog::Brush);
            dialog.options()->setColour(Qt::blue);
            auto* brush = dialog.findChild<QSpinBox*>(QStringLiteral("vpBrushDiameter"));
            QVERIFY(brush);
            brush->setValue(96);
            drag(canvas, QPointF(2100, 2200), QPointF(2500, 2200));
        }
    }

    pictura::test::measureWorkspaceRecovery(name, dialog, *window_->imageView(), uiProbe.get(), [] {
        const bool merge = pictura::VpPreviewMerge::reap();
        const bool preview = pictura::vp_preview_reap();
        const bool lifecycle = pictura::vp_lifecycle_reap();
        return merge && preview && lifecycle;
    });
    QVERIFY(dialog.committed().isEmpty());
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);
    QCOMPARE(pictura::test::profileSelectionBytes(*view), selection);
    QVERIFY(window_->closeActiveDocument(false));
}

#include "tst_vanishing_point_float_edit_cases.inc"

PICTURA_QT_TEST_MAIN(VanishingPointRetouchTest)
#include "tst_vanishing_point_retouch.moc"
