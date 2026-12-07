// Canvas file drops run the File > Place sequence one file at a time, and each
// placement prepares its file as a cancellable job (#1722).

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QMimeData>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtCore/QVector>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressDialog>
#include <QtWidgets/QPushButton>

#include "api/document_bridge.h"
#include "api/layers_api.h"
#include "api/view_bridge.h"
#include "frame.h"
#include "frame_place.h"
#include "image_view.h"
#include "profile_warning_dialog.h"

#include "multi_file_test_support.h"
#include "qt_test_support.h"

using namespace pictura;

namespace {

template <typename T>
T* findVisible(const QString& name)
{
    for (QWidget* widget : QApplication::allWidgets()) {
        auto* found = qobject_cast<T*>(widget);
        if (found && found->isVisible() && found->objectName() == name) {
            return found;
        }
    }
    return nullptr;
}

enum class Session { Commit, Escape };

// Answers one Place sequence from a timer: each transform session's planned
// action, the progress window, the continue prompt, and the summary.
struct DropDriver {
    PicturaMainWindow* window = nullptr;
    QVector<Session> plan;
    bool cancelFirstJob = false;

    int sessions = 0;
    int firstSessionRows = -1;
    int progressSeen = 0;
    int rowsAtProgress = -1;
    int cancelPrompts = 0;
    int summaries = 0;
    QString summaryText;
    QString error;
    bool timedOut = false;

    QTimer timer;
    QTimer watchdog;
    bool wasActive = false;
    bool cancelledJob = false;

    void start(PicturaMainWindow& frame)
    {
        window = &frame;
        QObject::connect(&timer, &QTimer::timeout, &timer, [this]() { tick(); });
        timer.start(10);
        QObject::connect(&watchdog, &QTimer::timeout, &watchdog, [this]() {
            timedOut = true;
            if (PictureView* view = window->activeView(); view && view->transform_session_active()) {
                view->cancel_transform();
            }
            if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                box->reject();
            }
        });
        watchdog.start(20000);
    }

    ~DropDriver()
    {
        timer.stop();
        watchdog.stop();
    }

    void tick()
    {
        PictureView* view = window->activeView();
        if (auto* warning =
                findVisible<ProfileWarningDialog>(QStringLiteral("profileWarningDialog"))) {
            warning->accept();
            return;
        }
        if (auto* progress = findVisible<QProgressDialog>(QStringLiteral("jobProgress"))) {
            if (++progressSeen == 1 && view) {
                rowsAtProgress = layers_api::rowCount(*view);
            }
            if (cancelFirstJob && !cancelledJob) {
                // cancel() alone resets the dialog without emitting canceled().
                if (auto* button = progress->findChild<QPushButton*>()) {
                    cancelledJob = true;
                    button->click();
                }
            }
            return;
        }
        if (auto* box = findVisible<QMessageBox>(QStringLiteral("placeCancelDialog"))) {
            ++cancelPrompts;
            if (view) {
                document_job_set_delay(*view, 0);
            }
            if (auto* next = box->findChild<QAbstractButton*>(QStringLiteral("placeCancelContinue"))) {
                next->click();
            } else {
                box->reject();
            }
            return;
        }
        if (auto* box = findVisible<QMessageBox>(QStringLiteral("placeSummaryDialog"))) {
            ++summaries;
            summaryText = box->text();
            box->accept();
            return;
        }
        const bool active = view && view->transform_session_active();
        if (!active || wasActive) {
            wasActive = active;
            return;
        }
        ++sessions;
        if (sessions == 1) {
            firstSessionRows = layers_api::rowCount(*view);
        }
        if (sessions > plan.size()) {
            error = QStringLiteral("unexpected transform session");
            view->cancel_transform();
            return;
        }
        // The action ends this session, so the next active tick is a new one.
        wasActive = false;
        ImageView* canvas = window->imageView();
        canvas->setFocus();
        QKeyEvent key(QEvent::KeyPress,
                      plan.at(sessions - 1) == Session::Commit ? Qt::Key_Return : Qt::Key_Escape,
                      Qt::NoModifier);
        QCoreApplication::sendEvent(canvas, &key);
    }
};

PictureView* makeTarget(PicturaMainWindow& window)
{
    if (!window.newDocument(QStringLiteral("DropTarget"), 16, 16, QStringLiteral("rgb"), 8,
                            QStringLiteral("white"))) {
        return nullptr;
    }
    return window.activeView();
}

bool sendDrop(QWidget* target, const QStringList& paths)
{
    QMimeData mime;
    QList<QUrl> urls;
    for (const QString& path : paths) {
        urls.append(QUrl::fromLocalFile(path));
    }
    mime.setUrls(urls);
    const QPointF pos(4, 4);
    QDragEnterEvent enter(pos.toPoint(), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(target, &enter);
    QDropEvent drop(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(target, &drop);
    return enter.isAccepted() && drop.isAccepted();
}

QByteArray readAll(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class DropPlaceTest : public QObject {
    Q_OBJECT

private slots:
    void dropReturnsBeforePlacing();
    void dropPlacesOneAtATime();
    void droppedPsdStaysNative();
    void dropSummarizesFailures();
    void dropEscapeAsksToContinue();
    void slowPlaceShowsProgress();
    void cancelWhilePreparingSkipsTheFile();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void DropPlaceTest::dropReturnsBeforePlacing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString png = dir.filePath(QStringLiteral("a.png"));
    QVERIFY(writePng(png, Qt::red));
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseRows = layers_api::rowCount(*target);

    DropDriver driver;
    driver.plan = {Session::Commit};
    driver.start(*window);
    QVERIFY(sendDrop(window->imageView(), {png}));
    QCOMPARE(layers_api::rowCount(*target), baseRows);
    QTRY_COMPARE(driver.sessions, 1);
    QVERIFY(!driver.timedOut);
    QCOMPARE(driver.firstSessionRows, baseRows + 1);
    QTRY_VERIFY(!target->transform_session_active());
    QCOMPARE(layers_api::rowCount(*target), baseRows + 1);
}

void DropPlaceTest::dropPlacesOneAtATime()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("a.png"));
    const QString second = dir.filePath(QStringLiteral("b.png"));
    QVERIFY(writePng(first, Qt::red));
    QVERIFY(writePng(second, Qt::blue));
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseRows = layers_api::rowCount(*target);
    const int baseHistory = target->history_count();

    DropDriver driver;
    driver.plan = {Session::Commit, Session::Commit};
    driver.start(*window);
    QVERIFY(sendDrop(window->imageView(), {first, second}));
    QTRY_VERIFY(layers_api::rowCount(*target) == baseRows + 2
                && !target->transform_session_active());
    QVERIFY(!driver.timedOut);
    QVERIFY2(driver.error.isEmpty(), qPrintable(driver.error));
    QCOMPARE(driver.sessions, 2);
    QCOMPARE(driver.firstSessionRows, baseRows + 1);
    QCOMPARE(driver.summaries, 0);
    QCOMPARE(target->history_count(), baseHistory + 2);
    QCOMPARE(target->history_label(baseHistory), QStringLiteral("Place"));
    QCOMPARE(target->history_label(baseHistory + 1), QStringLiteral("Place"));
}

void DropPlaceTest::droppedPsdStaysNative()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString psd = dir.filePath(QStringLiteral("source.psd"));
    const QString exported = dir.filePath(QStringLiteral("exported.psd"));
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    QVERIFY(window->newDocument(QStringLiteral("Source"), 8, 8, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    QVERIFY(window->saveActiveAs(psd));
    window->closeDocument(window->activeDocumentIndex(), false);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseHistory = target->history_count();

    DropDriver driver;
    driver.plan = {Session::Commit};
    driver.start(*window);
    QVERIFY(sendDrop(window->imageView(), {psd}));
    QTRY_VERIFY(target->history_count() == baseHistory + 1
                && !target->transform_session_active());
    QVERIFY(!driver.timedOut);
    QCOMPARE(target->history_label(baseHistory), QStringLiteral("Place"));
    const QString layer = layers_api::rowAt(*target, 0).path;
    QVERIFY(target->layer_smart_object_state(layer).startsWith(QStringLiteral("embedded:")));
    QVERIFY(target->export_smart_object_contents(layer, exported));
    QCOMPARE(readAll(exported), readAll(psd));
}

void DropPlaceTest::dropSummarizesFailures()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString good = dir.filePath(QStringLiteral("good.png"));
    const QString bad = dir.filePath(QStringLiteral("bad.png"));
    QVERIFY(writePng(good, Qt::green));
    QFile badFile(bad);
    QVERIFY(badFile.open(QIODevice::WriteOnly));
    badFile.write("not an image");
    badFile.close();
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseRows = layers_api::rowCount(*target);
    const int baseHistory = target->history_count();

    DropDriver driver;
    driver.plan = {Session::Commit};
    driver.start(*window);
    QVERIFY(sendDrop(window->imageView(), {good, bad}));
    QTRY_COMPARE(driver.summaries, 1);
    QVERIFY(!driver.timedOut);
    QVERIFY(driver.summaryText.contains(QStringLiteral("bad.png")));
    QVERIFY(!driver.summaryText.contains(QStringLiteral("good.png")));
    QCOMPARE(layers_api::rowCount(*target), baseRows + 1);
    QCOMPARE(target->history_count(), baseHistory + 1);
}

void DropPlaceTest::dropEscapeAsksToContinue()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("a.png"));
    const QString second = dir.filePath(QStringLiteral("b.png"));
    QVERIFY(writePng(first, Qt::red));
    QVERIFY(writePng(second, Qt::blue));
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseRows = layers_api::rowCount(*target);
    const int baseHistory = target->history_count();

    DropDriver driver;
    driver.plan = {Session::Escape, Session::Commit};
    driver.start(*window);
    QVERIFY(sendDrop(window->imageView(), {first, second}));
    QTRY_VERIFY(driver.sessions == 2 && !target->transform_session_active());
    QVERIFY(!driver.timedOut);
    QVERIFY2(driver.error.isEmpty(), qPrintable(driver.error));
    QCOMPARE(driver.cancelPrompts, 1);
    QCOMPARE(layers_api::rowCount(*target), baseRows + 1);
    QCOMPARE(target->history_count(), baseHistory + 1);
    QCOMPARE(target->history_label(baseHistory), QStringLiteral("Place"));
}

void DropPlaceTest::slowPlaceShowsProgress()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString png = dir.filePath(QStringLiteral("slow.png"));
    QVERIFY(writePng(png, Qt::red));
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseRows = layers_api::rowCount(*target);
    const int baseHistory = target->history_count();
    document_job_set_delay(*target, 700);

    int ticks = 0;
    QTimer gui;
    QObject::connect(&gui, &QTimer::timeout, &gui, [&ticks]() { ++ticks; });
    gui.start(20);
    DropDriver driver;
    driver.plan = {Session::Commit};
    driver.start(*window);
    placeDocuments(*window, {png});
    gui.stop();
    document_job_set_delay(*target, 0);

    QVERIFY(!driver.timedOut);
    QVERIFY(driver.progressSeen > 0);
    QCOMPARE(driver.rowsAtProgress, baseRows);
    QVERIFY2(ticks >= 10, qPrintable(QStringLiteral("GUI timer ticks: %1").arg(ticks)));
    QCOMPARE(driver.sessions, 1);
    QCOMPARE(layers_api::rowCount(*target), baseRows + 1);
    QCOMPARE(target->history_count(), baseHistory + 1);
    QCOMPARE(target->history_label(baseHistory), QStringLiteral("Place"));
}

void DropPlaceTest::cancelWhilePreparingSkipsTheFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString first = dir.filePath(QStringLiteral("a.png"));
    const QString second = dir.filePath(QStringLiteral("b.png"));
    QVERIFY(writePng(first, Qt::red));
    QVERIFY(writePng(second, Qt::blue));
    auto window = makeShownWindow();
    QVERIFY(window != nullptr);
    PictureView* target = makeTarget(*window);
    QVERIFY(target != nullptr);
    const int baseRows = layers_api::rowCount(*target);
    const int baseHistory = target->history_count();
    document_job_set_delay(*target, 3000);

    DropDriver driver;
    driver.plan = {Session::Commit};
    driver.cancelFirstJob = true;
    driver.start(*window);
    placeDocuments(*window, {first, second});
    document_job_set_delay(*target, 0);

    QVERIFY(!driver.timedOut);
    QVERIFY2(driver.error.isEmpty(), qPrintable(driver.error));
    QVERIFY(driver.cancelledJob);
    QCOMPARE(driver.cancelPrompts, 1);
    QCOMPARE(driver.sessions, 1);
    QCOMPARE(driver.summaries, 0);
    QCOMPARE(layers_api::rowCount(*target), baseRows + 1);
    QCOMPARE(target->history_count(), baseHistory + 1);
    QCOMPARE(target->history_label(baseHistory), QStringLiteral("Place"));
}

PICTURA_QT_TEST_MAIN(DropPlaceTest)
#include "tst_drop_place.moc"
