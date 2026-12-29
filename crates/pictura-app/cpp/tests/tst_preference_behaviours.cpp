// The preferences whose behaviour came after their panes: Beep When Done,
// Dynamic Color Sliders, Enable Text Drop Shadows, File Extension and Show
// Slice Badges, driven through the Preferences dialog.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QElapsedTimer>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QScreen>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QVBoxLayout>

#include "busy_job.h"
#include "color_picker_dialog.h"
#include "commands.h"
#include "dialogs.h"
#include "panels/color_panel.h"
#include "panels/panel_group.h"
#include "preferences.h"
#include "preferences_dialog.h"
#include "selftest_paint_fixture.h"

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;
using pictura::PreferencesDialog;

QImage seed()
{
    QImage image(400, 300, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

// Run a job that takes `ms`, as a save or a filter does.
void runJob(int ms)
{
    QElapsedTimer clock;
    pictura::runBusyJob(
        nullptr, QStringLiteral("Job"), QStringLiteral("Working"),
        [&clock] {
            clock.start();
            return true;
        },
        [&clock, ms] { return clock.elapsed() < ms; }, [] { return true; });
}

// Whether a beep is waiting to sound.
bool beepScheduled()
{
    const auto* timer = qApp->findChild<QTimer*>(QStringLiteral("jobDoneBeep"));
    return timer && timer->isActive();
}

// The window as the screen shows it.
QImage shown(QWidget* window)
{
    window->repaint();
    return window->screen()->grabWindow(window->winId()).toImage()
        .convertToFormat(QImage::Format_RGB32);
}

qint64 brightness(const QImage& image)
{
    qint64 sum = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            sum += qGray(image.pixel(x, y));
        }
    }
    return sum;
}

} // namespace

class PreferenceBehavioursTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void settingsSurviveARestart();
    void longJobsBeepWhenDone();
    void slidersFreezeDuringADrag();
    void panelLabelsGainAWhiteEdge();
    void saveAsUsesTheChosenExtensionCase();
    void theSaveDialogShowsTheNameItWrites();
    void theOverwriteQuestionNamesTheFileWritten();
    void allFormatsAppendsTheFallbackExtension();
    void badgesTellTheSliceContent();

private:
    PreferencesDialog* dialog(const QString& page)
    {
        window_->showPreferences(page);
        return window_->preferencesDialog();
    }

    QTemporaryDir files_;
    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PreferenceBehavioursTest::init()
{
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1200, 900);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
}

void PreferenceBehavioursTest::cleanup()
{
    window_.reset();
    stateHome_.reset();
}

void PreferenceBehavioursTest::settingsSurviveARestart()
{
    auto* prefs = dialog(PreferencesDialog::kGeneral);
    QVERIFY(!prefs->checkboxForTest(QStringLiteral("beepWhenDone")));
    QVERIFY(prefs->checkboxForTest(QStringLiteral("dynamicColorSliders")));
    QVERIFY(!prefs->checkboxForTest(QStringLiteral("textDropShadows")));
    QVERIFY(prefs->checkboxForTest(QStringLiteral("showSliceBadges")));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("beepWhenDone"), true));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("dynamicColorSliders"), false));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), true));
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("showSliceBadges"), false));
    auto* extension = prefs->findChild<QComboBox*>(QStringLiteral("preferencesFileExtension"));
    QVERIFY(extension);
    QCOMPARE(extension->currentIndex(), 0);
    extension->setCurrentIndex(1);

    window_.reset();
    window_ = pictura::test::makeMainWindow();
    prefs = dialog(PreferencesDialog::kGeneral);
    QVERIFY(prefs->checkboxForTest(QStringLiteral("beepWhenDone")));
    QVERIFY(!prefs->checkboxForTest(QStringLiteral("dynamicColorSliders")));
    QVERIFY(prefs->checkboxForTest(QStringLiteral("textDropShadows")));
    QVERIFY(!prefs->checkboxForTest(QStringLiteral("showSliceBadges")));
    extension = prefs->findChild<QComboBox*>(QStringLiteral("preferencesFileExtension"));
    QCOMPARE(extension->currentIndex(), 1);

    // The style keeps the shadow switch process-wide; leave it off.
    QVERIFY(prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), false));
}

void PreferenceBehavioursTest::longJobsBeepWhenDone()
{
    runJob(300);
    QVERIFY(!beepScheduled());

    dialog(PreferencesDialog::kGeneral)
        ->setCheckboxForTest(QStringLiteral("beepWhenDone"), true);
    runJob(20);
    QVERIFY(!beepScheduled());
    runJob(300);
    QVERIFY(beepScheduled());
    // The next job of a batch takes the beep over, however short it is.
    bool waiting = true;
    pictura::runBusyJob(
        nullptr, QString(), QString(),
        [&waiting] {
            waiting = beepScheduled();
            return true;
        },
        [] { return false; }, [] { return true; });
    QVERIFY(!waiting);
    QVERIFY(beepScheduled());
    QTRY_VERIFY(!beepScheduled());

    const auto cancelJob = [this] {
        QElapsedTimer clock;
        bool cancelled = false;
        pictura::runCancellableJob(
            window_.get(), QStringLiteral("Job"), QStringLiteral("Working"),
            [&clock] {
                clock.start();
                return true;
            },
            [&] {
                if (clock.elapsed() >= 300 && !cancelled) {
                    auto* progress = window_->findChild<QDialog*>(QStringLiteral("jobProgress"));
                    if (progress && progress->isVisible()) {
                        progress->reject();
                    }
                }
                return !cancelled && clock.elapsed() < 5000;
            },
            [] { return 0; }, [&cancelled] { cancelled = true; }, [] { return false; });
        return cancelled;
    };
    QVERIFY(cancelJob());
    QVERIFY(!beepScheduled());
    // A cancelled job keeps the beep the job before it earned.
    runJob(300);
    QVERIFY(beepScheduled());
    QVERIFY(cancelJob());
    QVERIFY(beepScheduled());
    QTRY_VERIFY(!beepScheduled());
}

void PreferenceBehavioursTest::slidersFreezeDuringADrag()
{
    pictura::ColorState state;
    state.setForeground(QColor(255, 0, 0));
    pictura::ColorPanel panel(&state);
    panel.resize(260, 220);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    auto* plane = panel.findChild<pictura::ColorPlane*>();
    auto* ramp = panel.findChild<pictura::ColorRamp*>();
    QVERIFY(plane && ramp);
    const auto fieldColor = [plane] {
        return plane->grab().toImage().pixelColor(plane->width() / 2, plane->height() / 4);
    };
    const auto rampAt = [ramp](double part) {
        return QPoint(ramp->width() / 2, int(ramp->height() * part));
    };

    const QColor red = fieldColor();
    QTest::mousePress(ramp, Qt::LeftButton, {}, rampAt(0.5));
    const QColor live = fieldColor();
    QVERIFY(live != red);
    QTest::mouseRelease(ramp, Qt::LeftButton, {}, rampAt(0.5));
    QCOMPARE(fieldColor(), live);

    dialog(PreferencesDialog::kGeneral)
        ->setCheckboxForTest(QStringLiteral("dynamicColorSliders"), false);
    const QColor before = state.foreground();
    QTest::mousePress(ramp, Qt::LeftButton, {}, rampAt(0.2));
    QVERIFY(state.foreground() != before);
    QCOMPARE(fieldColor(), live);
    QTest::mouseClick(ramp, Qt::RightButton, {}, rampAt(0.2));
    QCOMPARE(fieldColor(), live);
    QTest::mouseRelease(ramp, Qt::LeftButton, {}, rampAt(0.2));
    const QColor released = fieldColor();
    QVERIFY(released != live);

    // A drag that ends because the panel hides does not leave it frozen.
    QTest::mousePress(ramp, Qt::LeftButton, {}, rampAt(0.7));
    QCOMPARE(fieldColor(), released);
    panel.hide();
    QVERIFY(fieldColor() != released);
}

void PreferenceBehavioursTest::panelLabelsGainAWhiteEdge()
{
    pictura::PanelGroup group;
    auto* panel = new QWidget;
    panel->setObjectName(QStringLiteral("shadowPanel"));
    auto* layout = new QVBoxLayout(panel);
    layout->addWidget(new QLabel(QStringLiteral("Opacity Fill Lock"), panel));
    group.addPanel(panel, QStringLiteral("Shadow"), QIcon());
    group.resize(260, 120);
    group.show();
    QLabel outside(QStringLiteral("Opacity Fill Lock"));
    outside.resize(260, 40);
    outside.show();
    QLabel opened(QStringLiteral("Opacity Fill Lock"), panel, Qt::Dialog);
    opened.resize(260, 40);
    opened.show();
    QVERIFY(QTest::qWaitForWindowExposed(&group));
    QVERIFY(QTest::qWaitForWindowExposed(&outside));
    QVERIFY(QTest::qWaitForWindowExposed(&opened));

    auto* prefs = dialog(PreferencesDialog::kInterface);
    const QImage plain = shown(&group);
    const QImage plainOutside = shown(&outside);
    const QImage plainOpened = shown(&opened);
    QVERIFY(!plain.isNull());
    prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), true);
    const auto off = qScopeGuard(
        [prefs] { prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), false); });
    QVERIFY(brightness(shown(&group)) > brightness(plain));
    QCOMPARE(shown(&outside), plainOutside);
    QCOMPARE(shown(&opened), plainOpened);
    prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), false);
    QCOMPARE(shown(&group), plain);
}

void PreferenceBehavioursTest::saveAsUsesTheChosenExtensionCase()
{
    const QString path = files_.filePath(QStringLiteral("shot.png"));
    QVERIFY(seed().save(path, "PNG") && window_->openDocumentAtPath(path));
    const int png = pictura::saveFileFilters().indexOf(QStringLiteral("PNG (*.PNG)"));
    QVERIFY(png >= 0);
    QString proposed;
    pictura::setSaveFileNameProviderForTest(
        [&proposed](QWidget*, const QString&, const QString& dir, const QStringList&, QString*) {
            proposed = dir;
            return QString();
        });
    const auto restore = qScopeGuard([] { pictura::setSaveFileNameProviderForTest({}); });
    const auto propose = [&] {
        window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FileSaveAs));
        return proposed;
    };
    auto* extension = dialog(PreferencesDialog::kFileHandling)
                          ->findChild<QComboBox*>(QStringLiteral("preferencesFileExtension"));
    QVERIFY(extension);

    extension->setCurrentIndex(1);
    const QString upper = files_.filePath(QStringLiteral("shot.PNG"));
    QCOMPARE(propose(), upper);
    QCOMPARE(pictura::pathForSaveFilter(path, png, 0), upper);
    QCOMPARE(pictura::pathForSaveFilter(files_.filePath(QStringLiteral("notes.v2")),
                                        int(pictura::saveFileFilters().size()) - 1, 0),
             files_.filePath(QStringLiteral("notes.v2")));
    QVERIFY(window_->saveActiveAs(upper));
    QVERIFY(QDir(files_.path()).entryList(QDir::Files).contains(QStringLiteral("shot.PNG")));
    extension->setCurrentIndex(0);
    QCOMPARE(window_->activeFilePath(), upper);
    QCOMPARE(propose(), path);
    QCOMPARE(pictura::pathForSaveFilter(upper, png, 0), path);
}

void PreferenceBehavioursTest::theSaveDialogShowsTheNameItWrites()
{
    const QString path = files_.filePath(QStringLiteral("shown.png"));
    QVERIFY(seed().save(path, "PNG") && window_->openDocumentAtPath(path));
    // The names Qt's own dialog shows at first and after the type changes.
    const auto shownNames = [this] {
        QStringList names;
        QTimer::singleShot(0, window_.get(), [&names] {
            for (QWidget* widget : QApplication::topLevelWidgets()) {
                auto* files = qobject_cast<QFileDialog*>(widget);
                if (!files || !files->isVisible()) {
                    continue;
                }
                auto* name = files->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"));
                auto* types = files->findChild<QComboBox*>(QStringLiteral("fileTypeCombo"));
                if (name && types) {
                    names << name->text();
                    types->setFocus();
                    QTest::keyClick(types, Qt::Key_Down);
                    QTest::keyClick(types, Qt::Key_Up);
                    QTest::qWait(0);
                    names << name->text();
                }
                files->reject();
            }
        });
        window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FileSaveAs));
        return names;
    };
    QCOMPARE(shownNames(), QStringList({QStringLiteral("shown.png"), QStringLiteral("shown.png")}));
    dialog(PreferencesDialog::kFileHandling)
        ->findChild<QComboBox*>(QStringLiteral("preferencesFileExtension"))
        ->setCurrentIndex(1);
    QCOMPARE(shownNames(), QStringList({QStringLiteral("shown.PNG"), QStringLiteral("shown.PNG")}));
}

void PreferenceBehavioursTest::theOverwriteQuestionNamesTheFileWritten()
{
    const QString lower = files_.filePath(QStringLiteral("asked.png"));
    const QString upper = files_.filePath(QStringLiteral("asked.PNG"));
    QVERIFY(seed().save(lower, "PNG") && seed().save(upper, "PNG"));
    if (QDir(files_.path()).entryList({QStringLiteral("asked.*")}, QDir::Files).size() != 2) {
        QSKIP("the file system ignores case");
    }
    QVERIFY(window_->openDocumentAtPath(lower));
    // Type a name, press Save and refuse to replace; the dialog stays open.
    const auto question = [this](const QString& typed) {
        QString asked;
        bool open = false;
        QTimer::singleShot(0, window_.get(), [&] {
            for (QWidget* widget : QApplication::topLevelWidgets()) {
                auto* files = qobject_cast<QFileDialog*>(widget);
                if (!files || !files->isVisible()) {
                    continue;
                }
                files->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"))->setText(typed);
                QTimer::singleShot(0, files, [&asked, files] {
                    if (auto* box = files->findChild<QMessageBox*>()) {
                        asked = box->text();
                        box->button(QMessageBox::No)->click();
                    }
                });
                QMetaObject::invokeMethod(files, "accept");
                open = files->isVisible();
                files->reject();
            }
        });
        window_->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FileSaveAs));
        return open ? asked : QStringLiteral("closed");
    };
    for (const char* typed : {"asked.png", "asked.PNG", "asked"}) {
        QVERIFY2(question(QString::fromLatin1(typed)).startsWith(QStringLiteral("asked.png ")),
                 typed);
    }
    dialog(PreferencesDialog::kFileHandling)
        ->findChild<QComboBox*>(QStringLiteral("preferencesFileExtension"))
        ->setCurrentIndex(1);
    QVERIFY(question(QStringLiteral("asked.png")).startsWith(QStringLiteral("asked.PNG ")));
}

void PreferenceBehavioursTest::allFormatsAppendsTheFallbackExtension()
{
    const QStringList& filters = pictura::saveFileFilters();
    const int png = filters.indexOf(QStringLiteral("PNG (*.PNG)"));
    QVERIFY(png > 0);
    const auto chosen = [&](const QStringList& types, const QString& type) {
        QTimer::singleShot(0, window_.get(), [&] {
            for (QWidget* widget : QApplication::topLevelWidgets()) {
                auto* files = qobject_cast<QFileDialog*>(widget);
                if (files && files->isVisible()) {
                    files->selectNameFilter(type);
                    files->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"))
                        ->setText(QStringLiteral("plain"));
                    QMetaObject::invokeMethod(files, "accept");
                }
            }
        });
        QString selected = types.front();
        return QFileInfo(pictura::getSaveFileName(window_.get(), QStringLiteral("Save As"),
                                                  files_.path(), types, &selected, true, {}, png))
            .fileName();
    };
    QCOMPARE(chosen(filters, filters.back()), QStringLiteral("plain.png"));
    dialog(PreferencesDialog::kFileHandling)
        ->findChild<QComboBox*>(QStringLiteral("preferencesFileExtension"))
        ->setCurrentIndex(1);
    // The flattened copy of a read-only document offers PNG alone.
    QCOMPARE(chosen({filters.at(png)}, filters.at(png)), QStringLiteral("plain.PNG"));
}

void PreferenceBehavioursTest::badgesTellTheSliceContent()
{
    Fixture f(*window_, seed(), QStringLiteral("slice_badges"));
    QVERIFY(f.ok());
    auto* prefs = dialog(PreferencesDialog::kGuides);
    f.canvas->setSlicesVisible(true);
    const auto drawn = [&f](bool noImage) {
        f.canvas->setSliceOverlay({{QRectF(40, 40, 160, 120), 1, true, false, noImage}});
        return f.canvas->grab().toImage();
    };
    const QImage image = drawn(false);
    const QImage noImage = drawn(true);
    // Told apart at 100%: a solid shape against thin lines.
    int differing = 0;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            differing += image.pixel(x, y) != noImage.pixel(x, y) ? 1 : 0;
        }
    }
    QVERIFY2(differing >= 18, qPrintable(QString::number(differing)));

    // Without the number the badge takes the corner.
    const QPoint corner = f.canvas->imageToWidget(QPointF(40, 40)).toPoint() + QPoint(2, 2);
    prefs->setCheckboxForTest(QStringLiteral("showSliceNumbers"), false);
    QCOMPARE(drawn(false).pixelColor(corner), QColor(74, 113, 255));
    prefs->setCheckboxForTest(QStringLiteral("showSliceNumbers"), true);

    prefs->setCheckboxForTest(QStringLiteral("showSliceBadges"), false);
    const QImage bare = drawn(false);
    QVERIFY(bare != image);
    QCOMPARE(drawn(true), bare);
    const QPoint number = f.canvas->imageToWidget(QPointF(40, 40)).toPoint() + QPoint(3, 3);
    QCOMPARE(bare.pixelColor(number), QColor(74, 113, 255));
}

PICTURA_QT_TEST_MAIN(PreferenceBehavioursTest)
#include "tst_preference_behaviours.moc"
