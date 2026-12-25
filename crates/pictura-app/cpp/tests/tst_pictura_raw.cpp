#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>

#include "api/document_bridge.h"
#include "api/layers_api.h"
#include "commands.h"
#include "frame.h"
#include "panels/layers_panel_test_access.h"
#include "pictura_raw_dialog.h"
#include "api/view_bridge.h"

#include "qt_test_support.h"

// Migrated from the hand-rolled self-test check `pictura_raw` (exit 528).
class PicturaRawTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void rasterLayerFiltersDestructively();
    void backgroundFiltersDestructively();
    void smartObjectAttachesSmartFilter();
    void ineligibleTargetRecordsNothing();
    void menuEnablement();
    void jobMatchesSynchronousPixels_data();
    void jobMatchesSynchronousPixels();
    void applyShowsProgress();
    void cancelLeavesDocumentUnchanged();
    void ineligibleTargetStartsNoJob();

private:
    pictura::PictureView* newTarget(const QString& name, bool smart, QString* path);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PicturaRawTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void PicturaRawTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

void PicturaRawTest::rasterLayerFiltersDestructively()
{
    QVERIFY(window_->newDocument(QStringLiteral("PicturaRawDestructive"), 8, 8,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);

    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));

    const int base = view->history_count();
    const unsigned int before = view->sample_argb(0, 0);
    QVERIFY(view->apply_pictura_raw_filter(path, QStringLiteral("Temp=20;Ex12=1.5")));

    // Destructive: pixels change, no smart object, no retained settings.
    const QString state = view->layer_smart_object_state(path);
    QVERIFY2(!state.startsWith(QStringLiteral("embedded:")), qPrintable(state));
    QVERIFY(view->sample_argb(0, 0) != before);
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Pictura Raw"));
    QVERIFY(view->layer_pictura_raw_settings(path).isEmpty());
}

void PicturaRawTest::backgroundFiltersDestructively()
{
    QVERIFY(window_->newDocument(QStringLiteral("PicturaRawBg"), 8, 8, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);

    // The new document's sole layer becomes the Background, so the composite
    // below reflects the filtered pixels.
    const QString bg = pictura::layers_api::rowAt(*view, 0).path;
    QVERIFY(!bg.isEmpty());
    QVERIFY(view->background_from_layer(bg));
    QCOMPARE(pictura::layers_api::rowAt(*view, 0).kind, QStringLiteral("background"));

    const int base = view->history_count();
    const unsigned int before = view->sample_argb(0, 0);
    QVERIFY(view->apply_pictura_raw_filter(bg, QStringLiteral("Temp=20;Ex12=-1.5")));
    QVERIFY(view->sample_argb(0, 0) != before);
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Pictura Raw"));
    QVERIFY(view->layer_pictura_raw_settings(bg).isEmpty());
    QCOMPARE(pictura::layers_api::rowAt(*view, 0).kind, QStringLiteral("background"));
}

void PicturaRawTest::smartObjectAttachesSmartFilter()
{
    QVERIFY(window_->newDocument(QStringLiteral("PicturaRawSmart"), 8, 8, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);

    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->layer_can_convert_to_smart_object(path));
    QVERIFY(view->convert_to_smart_object(path));

    const int base = view->history_count();
    QVERIFY(view->apply_pictura_raw_filter(path, QStringLiteral("Temp=20;Ex12=1.5")));
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Pictura Raw"));

    // Non-destructive: stays a smart object with the camera-raw filter attached.
    const QString state = view->layer_smart_object_state(path);
    QVERIFY2(state.startsWith(QStringLiteral("embedded:")), qPrintable(state));
    const QString stored = view->layer_pictura_raw_settings(path);
    QVERIFY2(stored.contains(QStringLiteral("Temp=20")), qPrintable(stored));
    QVERIFY2(stored.contains(QStringLiteral("Ex12=1.5")), qPrintable(stored));

    QVERIFY(!view->pictura_raw_preview(path, QStringLiteral("Temp=20;Ex12=1.5"), 256).isNull());
}

void PicturaRawTest::ineligibleTargetRecordsNothing()
{
    QVERIFY(window_->newDocument(QStringLiteral("PicturaRawRefuse"), 8, 8, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);

    const QString group = view->add_group_in(QString());
    QVERIFY(!view->layer_can_apply_pictura_raw(group));
    const int base = view->history_count();
    QVERIFY(!view->apply_pictura_raw_filter(group, QStringLiteral("Temp=10")));
    QCOMPARE(view->history_count(), base);
    QVERIFY(view->pictura_raw_preview(group, QStringLiteral("Temp=10"), 256).isNull());
}

void PicturaRawTest::menuEnablement()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    QAction* raw = registry->action(QString::fromLatin1(pictura::command_ids::FilterPicturaRaw));
    QVERIFY(raw != nullptr);

    // No document open: disabled.
    registry->refresh();
    QVERIFY(!raw->isEnabled());

    QVERIFY(window_->newDocument(QStringLiteral("PicturaRawMenu"), 8, 8, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    pictura::LayersPanel* panel =
        window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);

    const QString path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));
    QVERIFY(view->layer_can_apply_pictura_raw(path));

    panel->setView(view);
    panel->refresh();
    QVERIFY(layersTest(*panel).selectRowForTest(path));
    QCoreApplication::processEvents();
    registry->refresh();
    QVERIFY2(raw->isEnabled(), "Pictura Raw is enabled for a raster layer");
}

namespace {

const QString kSettings = QStringLiteral("Temp=20;Ex12=1.5");

// Watches for the job progress window; clicks its Cancel when asked.
struct ProgressDriver {
    QTimer timer;
    int seen = 0;
    bool cancel = false;
    bool cancelled = false;

    void start()
    {
        QObject::connect(&timer, &QTimer::timeout, &timer, [this]() {
            for (QWidget* widget : QApplication::allWidgets()) {
                auto* progress = qobject_cast<QProgressDialog*>(widget);
                if (!progress || !progress->isVisible()
                    || progress->objectName() != QStringLiteral("jobProgress")) {
                    continue;
                }
                ++seen;
                if (cancel && !cancelled) {
                    // cancel() alone resets the dialog without emitting canceled().
                    if (auto* button = progress->findChild<QPushButton*>()) {
                        cancelled = true;
                        button->click();
                    }
                }
            }
        });
        timer.start(20);
    }
};

} // namespace

// A 64 px document whose layer is a two-tone raster (left half filled, right
// half transparent), converted to a smart object when `smart`.
pictura::PictureView* PicturaRawTest::newTarget(const QString& name, bool smart, QString* path)
{
    if (!window_->newDocument(name, 64, 64, QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
        return nullptr;
    }
    pictura::PictureView* view = window_->activeView();
    if (!view || !view->select_rect(0, 0, 32, 64, QStringLiteral("new"), 0.0)) {
        return nullptr;
    }
    *path = view->add_solid_fill(0xff4080c0u);
    if (path->isEmpty() || !view->rasterize_fill_content(*path)) {
        return nullptr;
    }
    view->deselect();
    if (smart && !view->convert_to_smart_object(*path)) {
        return nullptr;
    }
    return view;
}

void PicturaRawTest::jobMatchesSynchronousPixels_data()
{
    QTest::addColumn<bool>("smart");
    QTest::newRow("smart object") << true;
    QTest::newRow("raster layer") << false;
}

void PicturaRawTest::jobMatchesSynchronousPixels()
{
    QFETCH(bool, smart);
    QString syncPath;
    pictura::PictureView* sync = newTarget(QStringLiteral("PicturaRawSync"), smart, &syncPath);
    QVERIFY(sync);
    QVERIFY(sync->apply_pictura_raw_filter(syncPath, kSettings));
    const QImage expected = sync->image();

    QString path;
    pictura::PictureView* view = newTarget(QStringLiteral("PicturaRawJob"), smart, &path);
    QVERIFY(view);
    QVERIFY(view != sync);
    const int base = view->history_count();
    const QImage before = view->image();
    pictura::document_job_set_delay(*view, 300);
    QElapsedTimer clock;
    clock.start();
    QVERIFY(pictura::start_pictura_raw_job(*view, path, kSettings));
    QVERIFY2(clock.elapsed() < 250, qPrintable(QString::number(clock.elapsed())));
    QVERIFY(pictura::document_job_running(*view));
    QCOMPARE(view->history_count(), base);
    QCOMPARE(view->image(), before);

    QVERIFY(pictura::document_job_finish(*view));
    pictura::document_job_set_delay(*view, 0);
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Pictura Raw"));
    QVERIFY(view->image() != before);
    QCOMPARE(view->image(), expected);
    QCOMPARE(view->layer_pictura_raw_settings(path), sync->layer_pictura_raw_settings(syncPath));
}

void PicturaRawTest::applyShowsProgress()
{
    QString path;
    pictura::PictureView* view = newTarget(QStringLiteral("PicturaRawProgress"), true, &path);
    QVERIFY(view);
    const int base = view->history_count();
    pictura::document_job_set_delay(*view, 700);

    int ticks = 0;
    QTimer gui;
    QObject::connect(&gui, &QTimer::timeout, &gui, [&ticks]() { ++ticks; });
    gui.start(20);
    ProgressDriver driver;
    driver.start();
    const bool applied = pictura::applyPicturaRaw(window_.get(), *view, path, kSettings);
    gui.stop();
    driver.timer.stop();
    pictura::document_job_set_delay(*view, 0);

    QVERIFY(applied);
    QVERIFY(driver.seen > 0);
    QVERIFY2(ticks >= 10, qPrintable(QStringLiteral("GUI timer ticks: %1").arg(ticks)));
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Pictura Raw"));
    QVERIFY(view->layer_pictura_raw_settings(path).contains(QStringLiteral("Temp=20")));
}

void PicturaRawTest::cancelLeavesDocumentUnchanged()
{
    QString path;
    pictura::PictureView* view = newTarget(QStringLiteral("PicturaRawCancel"), true, &path);
    QVERIFY(view);
    const int base = view->history_count();
    const QImage before = view->image();
    const QString stored = view->layer_pictura_raw_settings(path);
    pictura::document_job_set_delay(*view, 3000);

    ProgressDriver driver;
    driver.cancel = true;
    driver.start();
    const bool applied = pictura::applyPicturaRaw(window_.get(), *view, path, kSettings);
    driver.timer.stop();
    pictura::document_job_set_delay(*view, 0);

    QVERIFY(driver.cancelled);
    QVERIFY(!applied);
    QVERIFY(!pictura::document_job_pending(*view));
    QCOMPARE(view->history_count(), base);
    QCOMPARE(view->image(), before);
    QCOMPARE(view->layer_pictura_raw_settings(path), stored);
}

void PicturaRawTest::ineligibleTargetStartsNoJob()
{
    QVERIFY(window_->newDocument(QStringLiteral("PicturaRawJobRefuse"), 8, 8,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    const QString group = view->add_group_in(QString());
    const int base = view->history_count();
    QVERIFY(!pictura::start_pictura_raw_job(*view, group, QStringLiteral("Temp=10")));
    QVERIFY(!pictura::document_job_pending(*view));
    QCOMPARE(view->history_count(), base);
}

PICTURA_QT_TEST_MAIN(PicturaRawTest)
#include "tst_pictura_raw.moc"
