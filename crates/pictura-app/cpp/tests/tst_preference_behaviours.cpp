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
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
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
    QVERIFY(cancelled);
    QVERIFY(!beepScheduled());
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
    QTest::mouseRelease(ramp, Qt::LeftButton, {}, rampAt(0.2));
    QVERIFY(fieldColor() != live);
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
    QVERIFY(QTest::qWaitForWindowExposed(&group));
    QVERIFY(QTest::qWaitForWindowExposed(&outside));

    auto* prefs = dialog(PreferencesDialog::kInterface);
    const QImage plain = shown(&group);
    const QImage plainOutside = shown(&outside);
    QVERIFY(!plain.isNull());
    prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), true);
    const auto off = qScopeGuard(
        [prefs] { prefs->setCheckboxForTest(QStringLiteral("textDropShadows"), false); });
    QVERIFY(brightness(shown(&group)) > brightness(plain));
    QCOMPARE(shown(&outside), plainOutside);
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
    // Save keeps the path, whatever the setting says.
    extension->setCurrentIndex(0);
    QCOMPARE(propose(), upper);
    QCOMPARE(pictura::pathForSaveFilter(upper, png, 0), path);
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
    QVERIFY(image != noImage);

    prefs->setCheckboxForTest(QStringLiteral("showSliceBadges"), false);
    const QImage bare = drawn(false);
    QVERIFY(bare != image);
    QCOMPARE(drawn(true), bare);
    const QPoint number = f.canvas->imageToWidget(QPointF(40, 40)).toPoint() + QPoint(3, 3);
    QCOMPARE(bare.pixelColor(number), QColor(74, 113, 255));
}

PICTURA_QT_TEST_MAIN(PreferenceBehavioursTest)
#include "tst_preference_behaviours.moc"
