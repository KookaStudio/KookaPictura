#include <QtTest/QtTest>
#include <QtCore/QTimer>
#include <QtCore/QPair>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEventLoop>
#include <QtCore/QCoreApplication>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>

#include <array>
#include <memory>
#include <functional>

#include "api/document_api.h"
#include "api/filters_bridge.h"
#include "api/paint_bridge.h"
#include "api/layers_bridge.h"
#include "filter_commands.h"
#include "blur_gallery_dialog.h"
#include "lighting_effects_dialog.h"
#include "commands.h"
#include "filter_gallery_dialog.h"
#include "filter_preview_dialog.h"
#include "filter_commit.h"
#include "filter_cancel_profile_test.h"
#include "filter_stage_cancel_test.h"
#include "frame.h"
#include "lens_flare_dialog.h"
#include "picture_frame_dialog.h"
#include "reduce_noise_dialog.h"
#include "image_view.h"
#include "qt_test_support.h"
#include "filter_preview_watchdog.h"

class FilterCancelTest : public QObject {
    Q_OBJECT

private slots:
    void cancel_and_escape();
    void early_input_and_close_are_blocked();
    void escape_cancels_before_progress_dialog_appears();
    void destroying_document_cancels_worker_safely();
    void destroying_document_during_gallery_commit_is_safe();
    void preview_and_mask_surfaces();
    void multi_layer_mask_previews_stay_responsive();
    void pixel_preview_is_discarded_after_mask_switch();
    void shear_preview_runs_on_worker();
    void specialized_dialogs_cancel_canvas_workers();
    void specialized_dialog_pad_coalesces_and_cancels();
    void specialized_preview_pad_retries_unchanged_input();
    void specialized_preview_refreshes_after_source_change();
    void lighting_and_blur_gallery_cancel_workspace_preview();
    void profile_commit_cancellation();
    void profile_masked_output_cancellation();
    void gallery_preview_cancels_and_supersedes();
    void gallery_preview_discards_stale_result();
    void gallery_sampling_and_thumbnails_are_cancellable();
    void queued_gallery_thumbnail_does_not_start_during_commit();
    void smart_filter_surface();
    void smart_preview_zoom_and_nonpositional_remain_responsive();
    void completed_quick_mask_preview_is_visible_and_restored();
};

void FilterCancelTest::cancel_and_escape()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    for (bool gallery : {false, true}) {
        for (bool escape : {false, true}) {
            QVERIFY(window->newDocument(QStringLiteral("Cancel"), 128, 128, QStringLiteral("rgb"), 8,
                                        QStringLiteral("white")));
            auto* view = window->activeView();
            QVERIFY(view);
            const pictura::PaintTip tip { 8, 100, 100, 0, 25, 0, 1, 0, 0, 0 };
            QVERIFY(pictura::begin_brush(*view, 0xff000000u, 0xffffffffu, tip, 100, 100,
                                         QStringLiteral("normal"), false, false, false, false));
            QVERIFY(view->paint_dab(64, 64, 1));
            QVERIFY(view->end_paint());
            const QImage before = view->image();
            QVERIFY(pictura::apply_filter_params(*view, QStringLiteral("gaussian-blur"), {3.0}));
            QVERIFY(view->image() != before);
            QVERIFY(view->undo());
            QCOMPARE(view->image(), before);
            const int history = view->history_count();
            const bool dirty = pictura::document_api::isDirty(*view);
            pictura::filter_commit_hold_for_test(*view, true);
            const auto holdId = pictura::filter_commit_hold_id_for_test(*view);
            pictura::test::WorkerWatchdog workerWatchdog([holdId] {
                pictura::filter_commit_release_from_any_thread_for_test(holdId);
            });
            bool clicked = false;
            bool timedOut = false;
            QTimer::singleShot(0, window.get(), [gallery] {
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    if (gallery) {
                        if (auto* dialog = qobject_cast<pictura::FilterGalleryDialog*>(widget)) {
                            dialog->selectFilter(QStringLiteral("grain"));
                            dialog->accept();
                            return;
                        }
                    } else if (auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget)) {
                        dialog->accept();
                        return;
                    }
                }
            });
            QTimer poll;
            poll.setInterval(10);
            QObject::connect(&poll, &QTimer::timeout, window.get(), [&] {
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    auto* dialog = qobject_cast<QProgressDialog*>(widget);
                    if (!dialog || dialog->objectName() != QLatin1String("jobProgress") ||
                        !dialog->isVisible()) {
                        continue;
                    }
                    if (escape) {
                        QTest::keyClick(dialog, Qt::Key_Escape);
                        clicked = true;
                    } else if (auto* button = dialog->findChild<QPushButton*>()) {
                        QTest::mouseClick(button, Qt::LeftButton);
                        clicked = true;
                    }
                    if (clicked) {
                        poll.stop();
                    }
                }
            });
            poll.start();
            QTimer watchdog;
            watchdog.setSingleShot(true);
            QObject::connect(&watchdog, &QTimer::timeout, window.get(), [view, &timedOut] {
                timedOut = true;
                pictura::filter_commit_hold_for_test(*view, false);
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    if (auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget)) {
                        dialog->reject();
                    } else if (auto* dialog = qobject_cast<pictura::FilterGalleryDialog*>(widget)) {
                        dialog->reject();
                    }
                }
            });
            watchdog.start(5000);
            const QString command = gallery
                ? pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Filter Gallery…")})
                : pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Blur"),
                                             QStringLiteral("Gaussian Blur")});
            QVERIFY(window->registry()->dispatch(command));
            poll.stop();
            watchdog.stop();
            workerWatchdog.stop();
            QVERIFY2(!workerWatchdog.fired(), "commit blocked until the watchdog released it");
            QVERIFY(clicked);
            QVERIFY2(!timedOut, "worker did not stop on cancellation");
            QVERIFY(pictura::filter_commit_workers_stopped_for_test(*view));
            QCOMPARE(view->image(), before);
            QCOMPARE(view->history_count(), history);
            QCOMPARE(pictura::document_api::isDirty(*view), dirty);
            window->closeDocument(window->activeDocumentIndex(), false);
        }
    }
}

void FilterCancelTest::early_input_and_close_are_blocked()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Guard"), 128, 128, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const QImage before = view->image();
    const int history = view->history_count();
    const bool dirty = pictura::document_api::isDirty(*view);
    QLineEdit probe(window.get());
    probe.show();
    pictura::filter_commit_hold_for_test(*view, true);
    const auto holdId = pictura::filter_commit_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_commit_release_from_any_thread_for_test(holdId);
    });
    const auto title = QStringLiteral("Input guard cancellation");
    const auto jobProgress = [&title]() -> QProgressDialog* {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QProgressDialog*>(widget);
            if (dialog && dialog->objectName() == QLatin1String("jobProgress")
                && dialog->windowTitle() == title) {
                return dialog;
            }
        }
        return nullptr;
    };
    bool attempted = false;
    bool closeBlocked = false;
    bool progressWasHidden = false;
    bool canceled = false;
    QTimer poll;
    poll.setInterval(10);
    QObject::connect(&poll, &QTimer::timeout, window.get(), [&] {
        auto* progress = jobProgress();
        if (!progress || !progress->isVisible()) {
            return;
        }
        if (auto* button = progress->findChild<QPushButton*>()) {
            poll.stop();
            QTest::mouseClick(button, Qt::LeftButton);
            canceled = true;
        }
    });
    const bool applied = pictura::runFilterCommit(window.get(), view, title, [&] {
        if (!pictura::filter_commit_start(*view, QStringLiteral("gaussian-blur"), {3.0},
                                          QStringLiteral("Filter"))) {
            return false;
        }
        // The commit loop creates its dialog before dispatching this queued
        // probe. Observe it before the delayed progress poll can show it.
        QMetaObject::invokeMethod(window.get(), [&] {
            auto* progress = jobProgress();
            attempted = pictura::filter_commit_running(*view);
            progressWasHidden = progress && !progress->isVisible();
            QTest::keyClicks(&probe, QStringLiteral("edit"));
            QCloseEvent close;
            QCoreApplication::sendEvent(window.get(), &close);
            closeBlocked = !close.isAccepted();
            poll.start();
        }, Qt::QueuedConnection);
        return true;
    });
    poll.stop();
    watchdog.stop();
    QVERIFY2(!watchdog.fired(), "commit did not respond to cancellation");
    QVERIFY2(attempted, "input probe ran while the commit was active");
    QVERIFY2(progressWasHidden, "progress was still hidden during the input probe");
    QVERIFY2(closeBlocked, "the running filter blocked document close");
    QVERIFY2(canceled, "the visible progress dialog's Cancel button was clicked");
    QVERIFY(probe.text().isEmpty());
    QVERIFY(!applied);
    QVERIFY(pictura::filter_commit_workers_stopped_for_test(*view));
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(pictura::document_api::isDirty(*view), dirty);
}

void FilterCancelTest::escape_cancels_before_progress_dialog_appears()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Early Escape"), 192, 128, QStringLiteral("rgb"),
                                8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const auto source = view->image();
    const int history = view->history_count();
    pictura::filter_commit_hold_for_test(*view, true);
    const auto holdId = pictura::filter_commit_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_commit_release_from_any_thread_for_test(holdId);
    });
    bool sent = false;
    bool running = false;
    bool visible = false;
    QTimer::singleShot(0, window.get(), [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            visible |= widget->objectName() == QStringLiteral("jobProgress") && widget->isVisible();
        }
        running = pictura::filter_commit_running(*view);
        QTest::keyClick(window.get(), Qt::Key_Escape);
        sent = true;
    });
    const auto title = QStringLiteral("Early cancellation");
    const bool applied = pictura::runFilterCommit(window.get(), view, title, [&] {
        return pictura::filter_commit_start(*view, QStringLiteral("gaussian-blur"), {30.0}, title);
    });
    watchdog.stop();
    QVERIFY(!watchdog.fired());
    QVERIFY(sent && running && !visible);
    QVERIFY(!applied);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), source);
}

void FilterCancelTest::destroying_document_cancels_worker_safely()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Destroy"), 128, 128, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    pictura::filter_commit_hold_for_test(*view, true);
    const auto holdId = pictura::filter_commit_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_commit_release_from_any_thread_for_test(holdId);
    });
    QWidget* parent = window.get();
    bool reached = false;
    QTimer destroy;
    destroy.setInterval(5);
    QObject::connect(&destroy, &QTimer::timeout, qApp, [&] {
        if (pictura::filter_commit_checkpoint_reached_by_id_for_test(holdId)) {
            reached = true;
            destroy.stop();
            window.reset();
        }
    });
    destroy.start();
    const bool applied = pictura::runFilterCommit(parent, view, QStringLiteral("Gaussian Blur"), [&] {
        return pictura::filter_commit_start(*view, QStringLiteral("gaussian-blur"), {3.0}, QStringLiteral("Filter"));
    });
    destroy.stop();
    QElapsedTimer wait;
    wait.start();
    while (!pictura::filter_commit_workers_stopped_by_id_for_test(holdId) && wait.elapsed() < 2000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    const bool stopped = pictura::filter_commit_workers_stopped_by_id_for_test(holdId);
    watchdog.stop();
    QVERIFY(reached && stopped);
    QVERIFY(!window);
    QVERIFY(!applied);
    QVERIFY2(!watchdog.fired(), "destroyed view did not cancel its worker");
}

void FilterCancelTest::destroying_document_during_gallery_commit_is_safe()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Destroy Gallery"), 128, 128, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    pictura::FilterGalleryDialog dialog(view, window.get());
    dialog.setEffects({{QStringLiteral("gaussian-blur"), {3.0}, true}});
    pictura::filter_commit_hold_for_test(*view, true);
    const auto holdId = pictura::filter_commit_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_commit_release_from_any_thread_for_test(holdId);
    });
    bool reached = false;
    QTimer destroy;
    destroy.setInterval(5);
    QObject::connect(&destroy, &QTimer::timeout, qApp, [&] {
        if (pictura::filter_commit_checkpoint_reached_by_id_for_test(holdId)) {
            reached = true;
            destroy.stop();
            window.reset();
        }
    });
    destroy.start();
    const auto result = dialog.commit();
    destroy.stop();
    QElapsedTimer wait;
    wait.start();
    while (!pictura::filter_commit_workers_stopped_by_id_for_test(holdId) && wait.elapsed() < 2000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    const bool stopped = pictura::filter_commit_workers_stopped_by_id_for_test(holdId);
    watchdog.stop();
    QVERIFY(reached && stopped);
    QVERIFY(!window);
    QVERIFY(result == pictura::FilterGalleryDialog::CommitResult::Refused);
    QVERIFY2(!watchdog.fired(), "destroyed gallery view did not cancel its worker");
}

namespace {

bool waitUntil(const std::function<bool()>& done)
{
    QElapsedTimer clock;
    clock.start();
    while (!done() && clock.elapsed() < 8000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return done();
}

QByteArray quickMaskBytes(pictura::PictureView& view, int width, int height)
{
    QByteArray bytes;
    bytes.reserve(width * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            bytes.append(char(pictura::quick_mask_coverage(view, x, y)));
        }
    }
    return bytes;
}

} // namespace

void FilterCancelTest::preview_and_mask_surfaces()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("clouds"));
    QVERIFY(spec);
    for (bool quickMask : {false, true}) {
        constexpr int side = 2100;
        QVERIFY(window->newDocument(QStringLiteral("Preview"), side, side, QStringLiteral("rgb"), 8,
                                    QStringLiteral("white")));
        auto* view = window->activeView();
        QVERIFY(view);
        if (quickMask) {
            QVERIFY(pictura::quick_mask_set(*view, true));
        }
        const QImage before = view->image();
        const QByteArray maskBefore = quickMask ? quickMaskBytes(*view, side, side) : QByteArray();
        const int history = view->history_count();
        const bool dirty = pictura::document_api::isDirty(*view);
        pictura::filter_preview_hold_for_test(*view, true);
        const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([holdId] {
            pictura::filter_preview_release_from_any_thread_for_test(holdId);
        });
        pictura::FilterPreviewView preview;
        preview.canvas = window->imageView();
        preview.canvasZoom = 1.0;
        preview.devicePixelRatio = 1.0;
        pictura::FilterPreviewDialog dialog(view, *spec, preview);
        dialog.show();
        const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
        dialog.reject();
        const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
        pictura::filter_preview_hold_for_test(*view, false);
        watchdog.stop();
        QVERIFY2(!watchdog.fired(), "preview blocked the UI until the watchdog released it");
        QVERIFY2(reached, "preview worker never reached a checkpoint");
        QVERIFY2(stopped, "cancelled preview worker did not stop");
        QCOMPARE(view->image(), before);
        QVERIFY(!window->imageView()->filterPreviewShownForTest());
        if (quickMask) {
            QCOMPARE(quickMaskBytes(*view, side, side), maskBefore);
        }
        QCOMPARE(view->history_count(), history);
        QCOMPARE(pictura::document_api::isDirty(*view), dirty);
        window->closeDocument(window->activeDocumentIndex(), false);
    }
}

void FilterCancelTest::multi_layer_mask_previews_stay_responsive()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("clouds"));
    QVERIFY(spec);
    for (bool quick : {false, true}) {
        for (bool completed : {false, true}) {
            constexpr int side = 256;
            QVERIFY(window->newDocument(QStringLiteral("Multi-mask preview"), side, side,
                                        QStringLiteral("rgb"), 8, QStringLiteral("white")));
            auto* view = window->activeView();
            QVERIFY(view);
            QVERIFY(view->add_layer(0) >= 0);
            if (!quick) { QVERIFY(pictura::layer_mask_add_path(*view, QStringLiteral("0"), QStringLiteral("reveal-all"))); }
            pictura::set_layer_target(*view, {QStringLiteral("0"), QStringLiteral("1")}, QStringLiteral("0"));
            QCOMPARE(pictura::selected_layer_paths(*view).size(), 2);
            if (quick) { QVERIFY(pictura::quick_mask_set(*view, true)); }
            else { QVERIFY(pictura::mask_edit_target_set(*view, QStringLiteral("0"))); }
            const QImage before = view->image();
            const auto maskBytes = [&] {
                return quick ? quickMaskBytes(*view, side, side)
                             : pictura::filter_mask_bytes_for_test(*view, QStringLiteral("0"));
            };
            const QByteArray maskBefore = maskBytes();
            QCOMPARE(maskBefore.size(), side * side);
            const int history = view->history_count();
            pictura::filter_preview_hold_for_test(*view, true);
            const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
            pictura::test::WorkerWatchdog watchdog([holdId] {
                pictura::filter_preview_release_from_any_thread_for_test(holdId);
            });
            pictura::FilterPreviewView preview;
            preview.canvas = window->imageView();
            preview.canvasZoom = 1.0;
            preview.devicePixelRatio = 1.0;
            pictura::FilterPreviewDialog dialog(view, *spec, preview);
            dialog.show();
            const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
            bool installed = true;
            if (completed) {
                pictura::filter_preview_hold_for_test(*view, false);
                installed = waitUntil([&] { return maskBytes() != maskBefore; });
            }
            dialog.reject();
            const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
            pictura::filter_preview_hold_for_test(*view, false);
            watchdog.stop();
            QVERIFY2(!watchdog.fired(), "multi-layer mask preview blocked the UI");
            QVERIFY(reached);
            QVERIFY2(installed, "completed multi-layer mask preview was not installed");
            QVERIFY(stopped);
            QCOMPARE(maskBytes(), maskBefore);
            QCOMPARE(view->image(), before);
            QCOMPARE(view->history_count(), history);
            window->closeDocument(window->activeDocumentIndex(), false);
        }
    }
}

void FilterCancelTest::pixel_preview_is_discarded_after_mask_switch()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Preview target"), 256, 256,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(pictura::layer_mask_add_path(*view, QStringLiteral("0"), QStringLiteral("reveal-all")));
    QVERIFY(pictura::mask_edit_target_set(*view, QString()));
    const QImage before = view->image();
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    QVERIFY(pictura::filter_exact_preview_start(*view, QStringLiteral("gaussian-blur"), {3.0},
                                                0, 0, 256, 256, 1.0));
    const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
    QVERIFY(pictura::mask_edit_target_set(*view, QStringLiteral("0")));
    pictura::filter_preview_hold_for_test(*view, false);
    QImage result;
    const bool settled = waitUntil([&] {
        const QImage image = pictura::filter_exact_preview_poll(*view);
        if (!image.isNull()) { result = image; }
        return !pictura::filter_exact_preview_busy(*view);
    });
    pictura::filter_exact_preview_cancel(*view);
    watchdog.stop();
    QVERIFY2(!watchdog.fired(), "preview worker blocked until watchdog release");
    QVERIFY(reached);
    QVERIFY(settled);
    QVERIFY(result.isNull());
    QCOMPARE(view->image(), before);
}

void FilterCancelTest::specialized_dialogs_cancel_canvas_workers()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    for (const QString& kind : {QStringLiteral("lens-flare"), QStringLiteral("reduce-noise"),
                               QStringLiteral("picture-frame")}) {
        QVERIFY(window->newDocument(kind, 192, 128, QStringLiteral("rgb"), 8, QStringLiteral("white")));
        auto* view = window->activeView();
        auto* canvas = window->imageView();
        const auto* spec = pictura::filterCommandForKind(kind);
        QVERIFY(view && canvas && spec);
        const QImage before = view->image();
        const int history = view->history_count();
        pictura::FilterPreviewView preview;
        preview.canvas = canvas;
        std::unique_ptr<QDialog> dialog;
        if (kind == QStringLiteral("lens-flare")) {
            dialog = std::make_unique<pictura::LensFlareDialog>(view, *spec, nullptr, preview);
        } else if (kind == QStringLiteral("reduce-noise")) {
            dialog = std::make_unique<pictura::ReduceNoiseDialog>(view, *spec, nullptr, preview);
        } else {
            dialog = std::make_unique<pictura::PictureFrameDialog>(view, *spec, nullptr, preview);
        }
        QTRY_VERIFY(!pictura::filter_gallery_thumbnail_busy(*view));
        pictura::filter_preview_hold_for_test(*view, true);
        const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([holdId] {
            pictura::filter_preview_release_from_any_thread_for_test(holdId);
        });
        dialog->show();
        QTRY_VERIFY(pictura::filter_preview_checkpoint_reached(*view));
        QVERIFY(!canvas->filterPreviewShownForTest());
        dialog->reject();
        QTRY_VERIFY(pictura::filter_preview_workers_stopped(*view));
        pictura::filter_preview_hold_for_test(*view, false);
        watchdog.stop();
        QVERIFY(!watchdog.fired());
        QVERIFY(!canvas->filterPreviewShownForTest());
        QCOMPARE(view->image(), before);
        QCOMPARE(view->history_count(), history);
    }
}

void FilterCancelTest::specialized_dialog_pad_coalesces_and_cancels()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto kind = QStringLiteral("lens-flare");
    QVERIFY(window->newDocument(kind, 192, 128, QStringLiteral("rgb"), 8, QStringLiteral("transparent")));
    auto* view = window->activeView();
    const auto* spec = pictura::filterCommandForKind(kind);
    QVERIFY(view && spec);
    QVERIFY(pictura::edit_fill(*view, qRgba(0, 0, 0, 255), -1,
                               QStringLiteral("normal"), 100, false));
    pictura::LensFlareDialog dialog(view, *spec);
    QVERIFY(waitUntil([&] { return !pictura::filter_gallery_thumbnail_busy(*view); }));
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    dialog.setCenter(QPointF(0.1, 0.2));
    QVERIFY(waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); }));
    const auto before = dialog.padImage();
    dialog.setCenter(QPointF(0.7, 0.6));
    dialog.reject();
    QVERIFY(waitUntil([&] { return !pictura::filter_gallery_thumbnail_busy(*view); }));
    const auto after = dialog.padImage();
    pictura::filter_preview_hold_for_test(*view, false);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
    QCOMPARE(after, before);
}

void FilterCancelTest::specialized_preview_pad_retries_unchanged_input()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto kind = QStringLiteral("gaussian-blur");
    QVERIFY(window->newDocument(kind, 192, 128, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    pictura::SpecializedCanvasPreview preview(view, {}, nullptr, nullptr);
    const QByteArray proxy(24 * 16 * 4, char(255));
    const auto request = [&](QImage& result, int& completed) {
        preview.requestPad(kind, {3.0}, proxy, QSize(24, 16), [&](const QImage& image) {
            result = image;
            ++completed;
        });
    };
    QImage result;
    int completed = 0;
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    request(result, completed);
    QTRY_VERIFY(pictura::filter_preview_checkpoint_reached(*view));
    QVERIFY(view->select_rect(12, 12, 90, 90, QStringLiteral("new"), 0.0));
    pictura::filter_preview_release_from_any_thread_for_test(holdId);
    QTRY_COMPARE(completed, 1);
    QVERIFY(result.isNull());
    pictura::filter_preview_hold_for_test(*view, false);
    request(result, completed);
    QTRY_COMPARE(completed, 2);
    QVERIFY(!result.isNull());
    QCOMPARE(result.size(), QSize(24, 16));
    watchdog.stop();
    QVERIFY(!watchdog.fired());
}

void FilterCancelTest::specialized_preview_refreshes_after_source_change()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto kind = QStringLiteral("gaussian-blur");
    QVERIFY(window->newDocument(kind, 192, 128, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    auto* canvas = window->imageView();
    QVERIFY(view && canvas);
    pictura::FilterPreviewView presentation;
    presentation.canvas = canvas;
    pictura::SpecializedCanvasPreview preview(view, presentation, nullptr, nullptr);
    preview.request(kind, {3.0});
    QTRY_VERIFY(canvas->filterPreviewShownForTest());
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    QVERIFY(view->select_rect(12, 12, 90, 90, QStringLiteral("new"), 0.0));
    QTRY_VERIFY(pictura::filter_preview_checkpoint_reached(*view));
    QVERIFY(!canvas->filterPreviewShownForTest());
    pictura::filter_preview_release_from_any_thread_for_test(holdId);
    QTRY_VERIFY(canvas->filterPreviewShownForTest());
    preview.cancel();
    QVERIFY(!canvas->filterPreviewShownForTest());
    pictura::filter_preview_hold_for_test(*view, false);
    watchdog.stop();
    QVERIFY(!watchdog.fired());
}

void FilterCancelTest::lighting_and_blur_gallery_cancel_workspace_preview()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    for (const auto& kind : {QStringLiteral("lighting-effects"), QStringLiteral("field-blur")}) {
        QVERIFY(window->newDocument(kind, 256, 256, QStringLiteral("rgb"), 8, QStringLiteral("white")));
        auto* view = window->activeView();
        const auto* spec = pictura::filterCommandForKind(kind);
        QVERIFY(view && spec);
        const auto original = view->image();
        const int history = view->history_count();
        pictura::filter_preview_hold_for_test(*view, true);
        const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([holdId] {
            pictura::filter_preview_release_from_any_thread_for_test(holdId);
        });
        std::unique_ptr<QDialog> dialog;
        if (kind == QStringLiteral("field-blur")) {
            dialog = std::make_unique<pictura::BlurGalleryDialog>(view, *spec);
        } else {
            dialog = std::make_unique<pictura::LightingEffectsDialog>(view, *spec);
        }
        dialog->show();
        QVERIFY(waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); }));
        auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("filterPreview"));
        QVERIFY(preview);
        preview->setChecked(false);
        QVERIFY(waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); }));
        dialog->reject();
        pictura::filter_preview_hold_for_test(*view, false);
        watchdog.stop();
        QVERIFY(!watchdog.fired());
        QCOMPARE(view->image(), original);
        QCOMPARE(view->history_count(), history);
    }
}

void FilterCancelTest::profile_commit_cancellation()
{
    pictura::test::profileFilterCommitCancellation();
}

void FilterCancelTest::profile_masked_output_cancellation()
{
    const QByteArray stage = qgetenv("PICTURA_FILTER_CANCEL_STAGE");
    if (stage.isEmpty()) { QSKIP("Set PICTURA_FILTER_CANCEL_STAGE to a masked-output stage"); }
    const bool layerMask = stage == "mask-target-convert" || stage == "mask-target-write";
    QVERIFY(stage == "mask-blend" || layerMask);

    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    window->resize(1100, 800);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    QVERIFY(window->newDocument(QStringLiteral("Masked output cancellation"), 6000, 4000,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(window->imageView());
    QVERIFY(view->select_rect(500, 300, 4500, 3100, QStringLiteral("new"), 32.0));
    const auto path = QStringLiteral("0");
    if (layerMask) {
        QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-selection")));
        view->deselect();
        QVERIFY(pictura::mask_edit_target_set(*view, path));
        QVERIFY(view->translate_layer(71, 53));
    }

    const QByteArray selection = pictura::test::profileSelectionBytes(*view);
    const QByteArray mask = layerMask ? pictura::filter_mask_bytes_for_test(*view, path) : QByteArray();
    if (layerMask) { QVERIFY(!mask.isEmpty()); }
    const QImage original = view->image();
    const int history = view->history_count();
    const bool dirty = view->is_dirty();
    pictura::test::reportFilterStagePlatform(stage, *window->imageView());
    qInfo().noquote() << "6000x4000 RGB8 Add Noise amount=25 seed=42 selection feather=32"
                      << "layer-mask target" << layerMask;

    pictura::test::FilterStageWorkerProbe probe;
    QVERIFY(probe.arm("filter-commit", stage));
    const auto label = QStringLiteral("Masked output cancellation");
    const bool applied = pictura::runFilterCommit(window.get(), view, label, [&] {
        return pictura::filter_commit_start(*view, QStringLiteral("add-noise"), {25.0, 0.0, 0.0, 42.0}, label);
    });
    const auto ended = probe.sample();
    QVERIFY(ended.work > 0 && ended.bodyReturn >= 0);
    QVERIFY(!applied);
    QVERIFY(!pictura::filter_commit_running(*view));

    pictura::test::FilterRecoveryPaint recovery(*window->imageView(), [&] {
        return probe.sample().elapsed;
    });
    QTRY_VERIFY_WITH_TIMEOUT(recovery.restored() >= 0, 20000);
    qInfo().noquote() << "filter cancellation" << stage << "completed_work" << ended.work
                      << "worker_body_return_ns" << ended.bodyReturn
                      << "worker_exit_observed_ns" << ended.elapsed
                      << "restored_paint_and_input_ns" << recovery.restored();
    QVERIFY(ended.bodyReturn <= ended.elapsed);
    QVERIFY(ended.elapsed <= pictura::test::kFilterCancellationLimit);
    QVERIFY(recovery.restored() <= pictura::test::kFilterCancellationLimit);
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->is_dirty(), dirty);
    QCOMPARE(pictura::test::profileSelectionBytes(*view), selection);
    if (layerMask) { QCOMPARE(pictura::filter_mask_bytes_for_test(*view, path), mask); }
}

void FilterCancelTest::shear_preview_runs_on_worker()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Shear preview"), 256, 256,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("shear"));
    QVERIFY(spec);
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    pictura::FilterPreviewView preview;
    preview.canvas = window->imageView();
    preview.canvasZoom = 1.0;
    preview.devicePixelRatio = 1.0;
    pictura::FilterPreviewDialog dialog(view, *spec, preview);
    dialog.show();
    const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
    dialog.reject();
    const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
    pictura::filter_preview_hold_for_test(*view, false);
    watchdog.stop();
    QVERIFY2(!watchdog.fired(), "Shear preview blocked the UI");
    QVERIFY(reached);
    QVERIFY(stopped);
}

void FilterCancelTest::gallery_preview_cancels_and_supersedes()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Gallery preview"), 256, 256,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const QImage before = view->image();
    const int history = view->history_count();
    const QStringList kinds { QStringLiteral("gaussian-blur") };
    const QList<double> first { 3.0 };
    const QList<double> second { 6.0 };
    const QImage expected = pictura::filter_gallery_preview(*view, kinds, second, 0, 0, 256, 256, 1.0);
    QVERIFY(!expected.isNull());
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    QVERIFY(pictura::filter_gallery_preview_start(*view, kinds, first, 0, 0, 256, 256, 1.0));
    const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
    QVERIFY(pictura::filter_gallery_preview_start(*view, kinds, second, 0, 0, 256, 256, 1.0));
    pictura::filter_preview_hold_for_test(*view, false);
    QImage actual;
    const bool ready = waitUntil([&] {
        const QImage image = pictura::filter_gallery_preview_poll(*view);
        if (!image.isNull()) { actual = image; }
        return !pictura::filter_gallery_preview_busy(*view);
    });
    const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
    watchdog.stop();
    QVERIFY2(!watchdog.fired(), "Gallery preview blocked the UI until the watchdog released it");
    QVERIFY(reached);
    QVERIFY(stopped);
    QVERIFY(ready);
    QCOMPARE(actual, expected);
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
}

void FilterCancelTest::gallery_preview_discards_stale_result()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    for (int change = 0; change < 3; ++change) {
        QVERIFY(window->newDocument(QStringLiteral("Stale Gallery"), 256, 256,
                                    QStringLiteral("rgb"), 8, QStringLiteral("white")));
        auto* view = window->activeView();
        QVERIFY(view);
        if (change == 2) { QVERIFY(view->add_layer(0) >= 0); view->set_active_layer(QStringLiteral("0")); }
        pictura::filter_preview_hold_for_test(*view, true);
        const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([holdId] {
            pictura::filter_preview_release_from_any_thread_for_test(holdId);
        });
        QVERIFY(pictura::filter_gallery_preview_start(*view, {QStringLiteral("gaussian-blur")}, {3.0},
                                                       0, 0, 256, 256, 1.0));
        const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
        if (change == 0) {
            const pictura::PaintTip tip { 8, 100, 100, 0, 25, 0, 1, 0, 0, 0 };
            QVERIFY(pictura::begin_brush(*view, 0xff000000u, 0xffffffffu, tip, 100, 100,
                                         QStringLiteral("normal"), false, false, false, false));
            QVERIFY(view->paint_dab(64, 64, 1));
            QVERIFY(view->end_paint());
        } else if (change == 1) {
            view->select_all();
        } else {
            view->set_active_layer(QStringLiteral("1"));
        }
        pictura::filter_preview_hold_for_test(*view, false);
        QImage result;
        const bool ready = waitUntil([&] {
            const QImage image = pictura::filter_gallery_preview_poll(*view);
            if (!image.isNull()) { result = image; }
            return !pictura::filter_gallery_preview_busy(*view);
        });
        watchdog.stop();
        QVERIFY2(!watchdog.fired(), "Gallery preview blocked the UI until the watchdog released it");
        QVERIFY(reached);
        QVERIFY(ready);
        QVERIFY2(result.isNull(), "Gallery returned a result for a stale source, selection, or target");
        window->closeDocument(window->activeDocumentIndex(), false);
    }
}

void FilterCancelTest::gallery_sampling_and_thumbnails_are_cancellable()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Gallery thumbnails"), 256, 256,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const QImage expected = pictura::filter_gallery_preview(*view, {}, {}, 0, 0, 256, 256, 0.5);
    QVERIFY(!expected.isNull());
    for (bool thumbnail : {false, true}) {
        const QImage sample = pictura::FilterGalleryDialog::thumbnailSample(expected);
        QByteArray rgba;
        for (int y = 0; y < sample.height(); ++y) {
            rgba.append(reinterpret_cast<const char*>(sample.constScanLine(y)), sample.width() * 4);
        }
        const QString kind = QStringLiteral("gaussian-blur");
        const QImage expectedThumbnail = pictura::filter_thumbnail(rgba, sample.width(), sample.height(),
                                                                    kind, {}, 1.0);
        pictura::filter_preview_hold_for_test(*view, true);
        const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([holdId] {
            pictura::filter_preview_release_from_any_thread_for_test(holdId);
        });
        const bool started = thumbnail
            ? pictura::filter_gallery_thumbnail_start(*view, rgba, sample.width(), sample.height(), kind, {}, 1.0)
            : pictura::filter_gallery_sample_start(*view, 0, 0, 256, 256, 0.5);
        QVERIFY(started);
        const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
        pictura::filter_gallery_sample_cancel(*view);
        const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
        pictura::filter_preview_hold_for_test(*view, false);
        watchdog.stop();
        QVERIFY2(!watchdog.fired(), "Gallery image work blocked the UI until the watchdog released it");
        QVERIFY(reached);
        QVERIFY(stopped);
        if (thumbnail) {
            QVERIFY(waitUntil([&] { return !pictura::filter_gallery_thumbnail_busy(*view); }));
        }
        const bool restarted = thumbnail
            ? pictura::filter_gallery_thumbnail_start(*view, rgba, sample.width(), sample.height(), kind, {}, 1.0)
            : pictura::filter_gallery_sample_start(*view, 0, 0, 256, 256, 0.5);
        QVERIFY(restarted);
        QImage actual;
        const bool finished = waitUntil([&] {
            const QImage image = thumbnail ? pictura::filter_gallery_thumbnail_poll(*view)
                                           : pictura::filter_gallery_sample_poll(*view);
            if (!image.isNull()) { actual = image; }
            return thumbnail ? !pictura::filter_gallery_thumbnail_busy(*view)
                             : !pictura::filter_gallery_sample_busy(*view);
        });
        QVERIFY(finished);
        QCOMPARE(actual, thumbnail ? expectedThumbnail : expected);
    }
}

void FilterCancelTest::queued_gallery_thumbnail_does_not_start_during_commit()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Gallery commit"), 256, 256,
                                QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    pictura::FilterGalleryDialog dialog(view, window.get());
    dialog.show();
    QVERIFY(waitUntil([&] { return dialog.thumbnailReadyForTest(); }));
    pictura::filter_gallery_sample_cancel(*view);
    QVERIFY(waitUntil([&] { return !pictura::filter_gallery_thumbnail_busy(*view); }));
    pictura::filter_preview_hold_for_test(*view, true);
    pictura::filter_commit_hold_for_test(*view, true);
    const auto commitHold = pictura::filter_commit_hold_id_for_test(*view);
    const auto previewHold = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([commitHold, previewHold] {
        pictura::filter_commit_release_from_any_thread_for_test(commitHold);
        pictura::filter_preview_release_from_any_thread_for_test(previewHold);
    });
    bool commitReached = false;
    bool thumbnailStarted = false;
    int commitTicks = 0;
    QTimer poll;
    poll.setInterval(10);
    QObject::connect(&poll, &QTimer::timeout, &dialog, [&] {
        thumbnailStarted |= pictura::filter_gallery_thumbnail_started_for_test(*view);
        if (pictura::filter_commit_checkpoint_reached_by_id_for_test(commitHold)) {
            commitReached = true;
            if (++commitTicks >= 5) {
                pictura::filter_commit_cancel(*view);
                poll.stop();
            }
        }
    });
    dialog.queueThumbnailForTest();
    poll.start();
    dialog.commit();
    thumbnailStarted |= pictura::filter_gallery_thumbnail_started_for_test(*view);
    pictura::filter_commit_hold_for_test(*view, false);
    pictura::filter_preview_hold_for_test(*view, false);
    watchdog.stop();
    QVERIFY2(!watchdog.fired(), "Gallery commit blocked until the watchdog released it");
    QVERIFY(commitReached);
    QVERIFY2(!thumbnailStarted, "a queued thumbnail started during the commit");
}

void FilterCancelTest::smart_filter_surface()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    constexpr int side = 2100;
    QVERIFY(window->newDocument(QStringLiteral("Smart"), side, side, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->convert_to_smart_object(path));
    view->set_active_layer(path);
    const QImage before = view->image();
    const int history = view->history_count();
    const int filters = pictura::layer_smart_filter_count(*view, path);
    const bool dirty = pictura::document_api::isDirty(*view);
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("clouds"));
    QVERIFY(spec);
    pictura::filter_preview_hold_for_test(*view, true);
    const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([holdId] {
        pictura::filter_preview_release_from_any_thread_for_test(holdId);
    });
    pictura::FilterPreviewView preview;
    preview.canvas = window->imageView();
    preview.canvasZoom = 1.0;
    preview.devicePixelRatio = 1.0;
    pictura::FilterPreviewDialog dialog(view, *spec, preview);
    dialog.show();
    const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
    dialog.reject();
    const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
    pictura::filter_preview_hold_for_test(*view, false);
    watchdog.stop();
    QVERIFY2(!watchdog.fired(), "Smart Filter blocked the UI until the watchdog released it");
    QVERIFY2(reached, "Smart Filter worker never reached a checkpoint");
    QVERIFY2(stopped, "cancelled Smart Filter worker did not stop");
    QCOMPARE(view->image(), before);
    QVERIFY(!window->imageView()->filterPreviewShownForTest());
    QCOMPARE(view->history_count(), history);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), filters);
    QCOMPARE(pictura::document_api::isDirty(*view), dirty);
}

void FilterCancelTest::smart_preview_zoom_and_nonpositional_remain_responsive()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    for (const auto& test : QList<QPair<QString, double>> {
             {QStringLiteral("clouds"), 0.25},
             {QStringLiteral("gaussian-blur"), 1.0},
         }) {
        constexpr int side = 2100;
        QVERIFY(window->newDocument(QStringLiteral("Smart Preview"), side, side, QStringLiteral("rgb"), 8,
                                    QStringLiteral("white")));
        auto* view = window->activeView();
        QVERIFY(view);
        const QString path = view->add_solid_fill(0xff808080u);
        QVERIFY(view->rasterize_fill_content(path));
        QVERIFY(view->convert_to_smart_object(path));
        view->set_active_layer(path);
        const QImage before = view->image();
        const int history = view->history_count();
        const int filters = pictura::layer_smart_filter_count(*view, path);
        const bool dirty = pictura::document_api::isDirty(*view);
        const auto* spec = pictura::filterCommandForKind(test.first);
        QVERIFY(spec);
        pictura::filter_preview_hold_for_test(*view, true);
        const auto holdId = pictura::filter_preview_hold_id_for_test(*view);
        pictura::test::WorkerWatchdog watchdog([holdId] {
            pictura::filter_preview_release_from_any_thread_for_test(holdId);
        });
        pictura::FilterPreviewView preview;
        preview.canvas = window->imageView();
        preview.canvasZoom = test.second;
        preview.devicePixelRatio = 1.0;
        pictura::FilterPreviewDialog dialog(view, *spec, preview);
        dialog.show();
        const bool reached = waitUntil([&] { return pictura::filter_preview_checkpoint_reached(*view); });
        dialog.reject();
        const bool stopped = waitUntil([&] { return pictura::filter_preview_workers_stopped(*view); });
        pictura::filter_preview_hold_for_test(*view, false);
        watchdog.stop();
        QVERIFY2(!watchdog.fired(), "preview blocked until watchdog release");
        QVERIFY(reached && stopped);
        QCOMPARE(view->image(), before);
        QCOMPARE(view->history_count(), history);
        QCOMPARE(pictura::layer_smart_filter_count(*view, path), filters);
        QCOMPARE(pictura::document_api::isDirty(*view), dirty);
        QVERIFY(!window->imageView()->filterPreviewShownForTest());
        window->closeDocument(window->activeDocumentIndex(), false);
    }
}

void FilterCancelTest::completed_quick_mask_preview_is_visible_and_restored()
{
    pictura::test::ScopedStateHome state;
    QVERIFY(state.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    const auto* spec = pictura::filterCommandForKind(QStringLiteral("gaussian-blur"));
    QVERIFY(spec);
    for (bool selected : {false, true}) {
        for (bool gray : {false, true}) {
            for (double zoom : {1.0, 0.5}) {
                constexpr int side = 520;
                QVERIFY(window->newDocument(QStringLiteral("Quick Preview"), side, side, QStringLiteral("rgb"), 8,
                                            QStringLiteral("transparent")));
                auto* view = window->activeView();
                QVERIFY(view);
                QVERIFY(view->select_rect(160, 160, 200, 200, QStringLiteral("new"), 0));
                QVERIFY(pictura::quick_mask_set(*view, true));
                QVERIFY(pictura::quick_mask_set_options(*view, selected, 0xff20a0f0u, 65));
                QVERIFY(pictura::quick_mask_set_grayscale(*view, gray));
                const int level = zoom < 1.0 ? 1 : 0;
                const int divisor = 1 << level;
                const QRect crop(140 / divisor, 140 / divisor, 70 / divisor, 70 / divisor);
                const QImage before = view->canvas_display_image(level, crop.x(), crop.y(), crop.width(), crop.height());
                QVERIFY(!before.isNull());
                const int beforeCoverage = pictura::quick_mask_coverage(*view, 159, 200);
                const int history = view->history_count();
                const bool dirty = pictura::document_api::isDirty(*view);
                pictura::FilterPreviewView preview;
                preview.canvas = window->imageView();
                preview.canvasZoom = zoom;
                preview.devicePixelRatio = 1.0;
                pictura::FilterPreviewDialog dialog(view, *spec, preview);
                dialog.show();
                const bool installed = waitUntil([&] {
                    return pictura::quick_mask_coverage(*view, 159, 200) != beforeCoverage;
                });
                QVERIFY2(installed, "completed Quick Mask preview was not installed");
                const QImage during = view->canvas_display_image(level, crop.x(), crop.y(), crop.width(), crop.height());
                QVERIFY(!during.isNull());
                QVERIFY(during != before);
                QVERIFY(!window->imageView()->filterPreviewShownForTest());
                dialog.reject();
                QCOMPARE(pictura::quick_mask_coverage(*view, 159, 200), beforeCoverage);
                QCOMPARE(view->canvas_display_image(level, crop.x(), crop.y(), crop.width(), crop.height()), before);
                QCOMPARE(view->history_count(), history);
                QCOMPARE(pictura::document_api::isDirty(*view), dirty);
                window->closeDocument(window->activeDocumentIndex(), false);
            }
        }
    }
}

PICTURA_QT_TEST_MAIN(FilterCancelTest)
#include "tst_filter_cancel.moc"
