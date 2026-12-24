#include <QtTest/QtTest>

#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImageReader>
#include <QtGui/QImageWriter>

#include <cmath>
#include <functional>
#include <memory>

#include "frame.h"
#include "api/filters_bridge.h"

#include "vp_dialog.h"

#include "qt_test_support.h"
#include "filter_commit.h"
#include "filter_preview_watchdog.h"

using pictura::VanishingPointDialog;

namespace {

// Two planes inside the 400×300 test documents.
const double kSquare[] = {100, 60, 300, 60, 300, 240, 100, 240};
const double kRight[] = {320, 40, 390, 70, 390, 230, 320, 260};

rust::Slice<const double> quad(const double (&points)[8])
{
    return rust::Slice<const double>(points, 8);
}

QList<double> corners(int plane)
{
    const rust::Vec<double> c = pictura::vp_plane_corners(plane);
    return QList<double>(c.begin(), c.end());
}

bool near(const QList<double>& a, const QList<double>& b)
{
    if (a.size() != b.size()) {
        return false;
    }
    for (qsizetype i = 0; i < a.size(); ++i) {
        if (std::abs(a[i] - b[i]) > 1e-9) {
            return false;
        }
    }
    return true;
}

} // namespace

class VanishingPointFilesTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void planesReopenFromSavedFiles();
    void planeOnlyOkMarksTheDocumentModified();
    void cancelledApplyPreservesSavedPlanes();

private:
    // A white 400×300 8-bit RGB document, active and unmodified.
    pictura::PictureView* fresh(const QString& name);
    // Run a session on `view`: `body` acts on it, then OK (or Cancel).
    void session(pictura::PictureView* view, const std::function<void()>& body, bool ok = true);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    QTemporaryDir dir_;
};

void VanishingPointFilesTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

pictura::PictureView* VanishingPointFilesTest::fresh(const QString& name)
{
    if (!window_->newDocument(name, 400, 300, QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
        return nullptr;
    }
    return window_->activeView();
}

void VanishingPointFilesTest::session(pictura::PictureView* view, const std::function<void()>& body,
                                      bool ok)
{
    VanishingPointDialog dialog(view, QStringLiteral("files"));
    QVERIFY(dialog.ready());
    QTRY_VERIFY_WITH_TIMEOUT(dialog.sessionReady(), 10000);
    body();
    if (ok) {
        dialog.accept();
        QTRY_COMPARE_WITH_TIMEOUT(dialog.result(), int(QDialog::Accepted), 10000);
    } else {
        dialog.reject();
    }
}

void VanishingPointFilesTest::planesReopenFromSavedFiles()
{
    pictura::PictureView* view = fresh(QStringLiteral("saved"));
    QVERIFY(view);
    QList<double> square;
    QList<double> right;
    session(view, [&] {
        QCOMPARE(pictura::vp_create(quad(kSquare)), 0);
        pictura::vp_set_grid_size(40);
        QCOMPARE(pictura::vp_create(quad(kRight)), 1);
        square = corners(0);
        right = corners(1);
    });

    for (const char* suffix : {"psd", "psb", "tif", "jpg", "png"}) {
        // Save As writes TIFF through the engine; the reopen below still uses
        // Qt's optional TIFF reader.
        if (QLatin1String(suffix) == QLatin1String("tif")
            && !QImageReader::supportedImageFormats().contains("tif")) {
            qInfo("no Qt TIFF reader: TIFF skipped");
            continue;
        }
        const QString path = dir_.filePath(QStringLiteral("planes.%1").arg(QLatin1String(suffix)));
        QVERIFY2(view->save(path), suffix);
        QVERIFY2(!view->is_dirty(), suffix);
        pictura::PictureView reader;
        const bool native = QLatin1String(suffix).startsWith(QLatin1String("ps"));
        QVERIFY2(native ? reader.open(path) : reader.open_image(path), suffix);
        const bool kept = QLatin1String(suffix) != QLatin1String("png");
        session(&reader, [&] {
            QCOMPARE(pictura::vp_plane_count(), kept ? 2 : 0);
            if (kept) {
                QVERIFY2(near(corners(0), square), suffix);
                QVERIFY2(near(corners(1), right), suffix);
                pictura::vp_set_active(0);
                QCOMPARE(pictura::vp_grid_size(), 40.0);
            }
        }, false);
    }
}

void VanishingPointFilesTest::planeOnlyOkMarksTheDocumentModified()
{
    pictura::PictureView* view = fresh(QStringLiteral("modified"));
    QVERIFY(view);
    QVERIFY(!view->is_dirty());
    const int history = view->history_count();
    session(view, [] { pictura::vp_create(quad(kSquare)); }, false);
    QVERIFY2(!view->is_dirty(), "Cancel leaves the document as it was");
    session(view, [] {});
    QVERIFY2(!view->is_dirty(), "OK with nothing changed");

    session(view, [] { pictura::vp_create(quad(kSquare)); });
    QVERIFY(view->is_dirty());
    QCOMPARE(view->history_count(), history);
    const QString path = dir_.filePath(QStringLiteral("modified.psd"));
    QVERIFY(view->save(path));
    QVERIFY(!view->is_dirty());
    session(view, [] {});
    QVERIFY2(!view->is_dirty(), "reopening on the same planes changes nothing");

    session(view, [] {
        pictura::vp_set_active(0);
        QVERIFY(pictura::vp_delete_active());
    });
    QVERIFY2(view->is_dirty(), "deleting the last plane is a change");
    QVERIFY(view->save(path));
    pictura::PictureView reader;
    QVERIFY(reader.open(path));
    session(&reader, [] { QCOMPARE(pictura::vp_plane_count(), 0); }, false);
}


void VanishingPointFilesTest::cancelledApplyPreservesSavedPlanes()
{
    auto* view = fresh(QStringLiteral("cancelled-apply"));
    QVERIFY(view);
    session(view, [] {
        QCOMPARE(pictura::vp_create(quad(kSquare)), 0);
        pictura::vp_set_grid_size(40);
    });
    QVERIFY(view->save(dir_.filePath(QStringLiteral("cancelled-apply.psd"))));
    QVERIFY(!view->is_dirty());
    const QImage original = view->image();
    const int history = view->history_count();

    QVERIFY(pictura::vp_begin_start(*view));
    int openStatus = 0;
    QTRY_VERIFY_WITH_TIMEOUT(openStatus != 0 || (openStatus = pictura::vp_begin_poll(*view)) != 0, 10000);
    QCOMPARE(openStatus, 1);
    QVERIFY(!pictura::vp_begin_start(*view));
    const auto originalPlane = corners(0);
    QCOMPARE(pictura::vp_create(quad(kRight)), 1);

    QVERIFY(pictura::vp_finish_start(*view, true));
    int edit = -2;
    QTRY_VERIFY_WITH_TIMEOUT(edit != -2 || (edit = pictura::vp_finish_poll(*view)) != -2, 10000);
    QVERIFY(edit > 0);
    QVERIFY(!view->is_dirty());
    QCOMPARE(view->history_count(), history);

    pictura::filter_commit_hold_for_test(*view, true);
    const auto id = pictura::filter_commit_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog watchdog([id] {
        pictura::filter_commit_release_from_any_thread_for_test(id);
    });
    bool cancelled = false;
    QTimer poll;
    poll.setInterval(10);
    connect(&poll, &QTimer::timeout, window_.get(), [&] {
        if (pictura::filter_commit_checkpoint_reached_by_id_for_test(id)) {
            cancelled = true;
            QTest::keyClick(window_.get(), Qt::Key_Escape);
            poll.stop();
        }
    });
    poll.start();
    const QString label = QStringLiteral("Vanishing Point");
    const bool applied = pictura::runFilterCommit(window_.get(), view, label, [&] {
        return pictura::filter_commit_start(*view, QStringLiteral("vanishing-point"),
                                            {static_cast<double>(edit)}, label);
    });
    poll.stop();
    watchdog.stop();
    QVERIFY(cancelled && !watchdog.fired());
    QVERIFY(!applied);
    QVERIFY(pictura::filter_commit_workers_stopped_by_id_for_test(id));
    QCOMPARE(view->image(), original);
    QCOMPARE(view->history_count(), history);
    QVERIFY(!view->is_dirty());

    session(view, [&] {
        QCOMPARE(pictura::vp_plane_count(), 1);
        QVERIFY(near(corners(0), originalPlane));
        pictura::vp_set_active(0);
        QCOMPARE(pictura::vp_grid_size(), 40.0);
    }, false);
}

PICTURA_QT_TEST_MAIN(VanishingPointFilesTest)
#include "tst_vanishing_point_files.moc"
