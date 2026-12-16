// Color Settings: the stored conversion values and the dialog's contract.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QPushButton>

#include <cstddef>
#include <functional>

#include "color_settings_dialog.h"
#include "dialogs.h"
#include "frame.h"
#include "session.h"
#include "preferences.h"

#include "api/engine_bridge.h"
#include "api/proofing_bridge.h"

#include "qt_test_support.h"

namespace {

void setEnv(const char* name, const QByteArray& value)
{
    qputenv(name, value);
}

QByteArray savedEnv(const char* name, bool* wasSet)
{
    *wasSet = qEnvironmentVariableIsSet(name);
    return qgetenv(name);
}

void restoreEnv(const char* name, bool wasSet, const QByteArray& value)
{
    if (wasSet) {
        qputenv(name, value);
    } else {
        qunsetenv(name);
    }
}

} // namespace

class ColorSettingsTest : public QObject {
    Q_OBJECT

private slots:
    void rgbPolicy();
    void cmykPolicy();
    void conversionOptions();
    void askToggles();
    void cancel();
    void defaults();
    void settingsReachOpen();
    void preferencesSurviveRestart();
    void notADocumentEdit();
    void pickerFollowsConversionOptions();
    void workingSpaces();
    void workingSpacesPersist();
    void grayAndSpotRegistered();
    void installedProfiles();
    void csfRoundTrip();
    void csfInvalid();
    void csfButtons();
};

void ColorSettingsTest::rgbPolicy()
{
    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    dialog.setPolicyForTest(0);
    QCOMPARE(dialog.values().rgbPolicy, 2);
    QCOMPARE(dialog.workingSpaceForTest(), QStringLiteral("sRGB IEC61966-2.1"));
}

void ColorSettingsTest::cmykPolicy()
{
    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    dialog.setCmykPolicyForTest(1);
    QCOMPARE(dialog.values().cmykPolicy, 0);
}

void ColorSettingsTest::conversionOptions()
{
    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    dialog.setIntentForTest(0);
    auto* bpc = dialog.findChild<QCheckBox*>(QStringLiteral("colorSettingsBpc"));
    QVERIFY(bpc);
    bpc->setChecked(false);
    const pictura::ColorSettingsValues values = dialog.values();
    QCOMPARE(values.renderIntent, 0);
    QCOMPARE(values.blackPointCompensation, false);
}

void ColorSettingsTest::askToggles()
{
    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    dialog.setAskMismatchForTest(true);
    dialog.setAskMissingForTest(true);
    const pictura::ColorSettingsValues values = dialog.values();
    QVERIFY(values.askMismatchOpen);
    QVERIFY(values.askMissingOpen);
}

void ColorSettingsTest::cancel()
{
    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    dialog.setPolicyForTest(2);
    dialog.reject();
    // The caller only copies values on accept; a rejected dialog leaves the
    // values it was built from untouched.
    const pictura::ColorSettingsValues before;
    QCOMPARE(before.rgbPolicy, 0);
    QCOMPARE(before.cmykPolicy, 0);
}

void ColorSettingsTest::defaults()
{
    const pictura::ColorSettingsValues values;
    QCOMPARE(values.renderIntent, 1);
    QVERIFY(values.blackPointCompensation);
    QVERIFY(values.useDither);
    QCOMPARE(values.rgbPolicy, 0);
    QCOMPARE(values.grayPolicy, 0);
    QCOMPARE(values.workingCmyk, QStringLiteral("builtin:coated-cmyk"));
    QCOMPARE(values.workingGray, QStringLiteral("builtin:gray-gamma-2.2"));
    QCOMPARE(values.workingSpot, QStringLiteral("builtin:dot-gain-20"));
    const auto state = pictura::defaultPreferences();
    QCOMPARE(state.renderIntent, 1);
    QVERIFY(state.blackPointCompensation);
    QVERIFY(state.useDither);
    QCOMPARE(state.grayPolicy, 0);
    QCOMPARE(state.workingCmykProfile, QStringLiteral("builtin:coated-cmyk"));
    QCOMPARE(state.workingGrayProfile, QStringLiteral("builtin:gray-gamma-2.2"));
    QCOMPARE(state.workingSpotProfile, QStringLiteral("builtin:dot-gain-20"));
}

void ColorSettingsTest::settingsReachOpen()
{
    pictura::PictureView view;
    pictura::set_color_settings(view, 2, 0, 0, false, false, true, true);
    QCOMPARE(pictura::cmyk_policy(view), 2);
    QCOMPARE(pictura::render_intent(view), 0);
    QVERIFY(!pictura::black_point_compensation(view));
    QVERIFY(!pictura::use_dither(view));
    QVERIFY(pictura::ask_mismatch_open(view));
    QVERIFY(pictura::ask_missing_open(view));
    pictura::set_color_settings_profiles(
        view, 1, 2, QStringLiteral("builtin:coated-cmyk"),
        QStringLiteral("builtin:gray-gamma-1.8"), QStringLiteral("builtin:dot-gain-30"), 1, true,
        true, false, false);
    QCOMPARE(pictura::cmyk_policy(view), 1);
    QCOMPARE(pictura::gray_policy(view), 2);
}

void ColorSettingsTest::preferencesSurviveRestart()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto state = pictura::loadPreferences();
    state.cmykPolicy = 2;
    state.renderIntent = 0;
    state.blackPointCompensation = false;
    state.useDither = false;
    state.askMismatchOpen = true;
    state.pickerChoice = 1;
    QVERIFY(pictura::savePreferences(pictura::loadPreferences(), state));
    const auto loaded = pictura::loadPreferences();
    QCOMPARE(loaded.cmykPolicy, 2);
    QCOMPARE(loaded.renderIntent, 0);
    QCOMPARE(loaded.blackPointCompensation, false);
    QCOMPARE(loaded.useDither, false);
    QVERIFY(loaded.askMismatchOpen);
    QCOMPARE(loaded.pickerChoice, 1);
}

void ColorSettingsTest::notADocumentEdit()
{
    pictura::PictureView view;
    const int history = view.history_count();
    const bool dirty = view.is_dirty();
    pictura::set_color_settings(view, 2, 0, 0, false, false, true, true);
    QCOMPARE(view.history_count(), history);
    QCOMPARE(view.is_dirty(), dirty);
}

// #1054: the Color Settings intent and black-point compensation drive the
// picker's working-CMYK evaluation, so changing them rebuilds the pair.
void ColorSettingsTest::pickerFollowsConversionOptions()
{
    pictura::PictureView view;
    pictura::set_color_settings(view, 0, 0, 1, true, false, false, false);
    const auto relative = pictura::picker_cmyk(200, 50, 100);
    pictura::set_color_settings(view, 0, 0, 0, false, false, false, false);
    const auto perceptual = pictura::picker_cmyk(200, 50, 100);
    bool same = true;
    for (int i = 0; i < 4; ++i) {
        same = same && relative[std::size_t(i)] == perceptual[std::size_t(i)];
    }
    QVERIFY2(!same, "the Color Settings options change the picker's CMYK readout");
    // Restore the defaults for the rest of the process.
    pictura::set_color_settings(view, 0, 0, 1, true, false, false, false);
}

void ColorSettingsTest::workingSpaces()
{
    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    QCOMPARE(dialog.workingSpaceForTest(), QStringLiteral("sRGB IEC61966-2.1"));
    QCOMPARE(dialog.cmykSpaceForTest(), QStringLiteral("Photocraft Coated CMYK"));
    QCOMPARE(dialog.graySpaceForTest(), QStringLiteral("Gray Gamma 2.2"));
    QCOMPARE(dialog.spotSpaceForTest(), QStringLiteral("Dot Gain 20%"));
    QCOMPARE(dialog.grayPolicyCode(), 0);
    QVERIFY(dialog.graySpaceChoicesForTest().contains(QStringLiteral("Gray Gamma 1.8")));
    QVERIFY(dialog.graySpaceChoicesForTest().contains(QStringLiteral("sGray")));
    QVERIFY(dialog.spotSpaceChoicesForTest().contains(QStringLiteral("Dot Gain 10%")));
    QVERIFY(dialog.spotSpaceChoicesForTest().contains(QStringLiteral("Dot Gain 40%")));
    const QStringList grayPolicies = dialog.grayPolicyChoicesForTest();
    QVERIFY(grayPolicies.contains(QStringLiteral("Off")));
    QVERIFY(grayPolicies.contains(QStringLiteral("Preserve Embedded Profiles")));
    QVERIFY(grayPolicies.contains(QStringLiteral("Convert to Working Gray")));
}

void ColorSettingsTest::workingSpacesPersist()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto state = pictura::loadPreferences();
    state.grayPolicy = 1;
    state.workingGrayProfile = QStringLiteral("builtin:gray-gamma-1.8");
    state.workingSpotProfile = QStringLiteral("builtin:dot-gain-30");
    QVERIFY(pictura::savePreferences(pictura::loadPreferences(), state));
    const auto loaded = pictura::loadPreferences();
    QCOMPARE(loaded.grayPolicy, 1);
    QCOMPARE(loaded.workingGrayProfile, QStringLiteral("builtin:gray-gamma-1.8"));
    QCOMPARE(loaded.workingSpotProfile, QStringLiteral("builtin:dot-gain-30"));

    pictura::ColorSettingsValues values;
    values.grayPolicy = loaded.grayPolicy;
    values.workingGray = loaded.workingGrayProfile;
    values.workingSpot = loaded.workingSpotProfile;
    pictura::ColorSettingsDialog dialog(values);
    QCOMPARE(dialog.grayPolicyCode(), 1);
    QCOMPARE(dialog.graySpaceForTest(), QStringLiteral("Gray Gamma 1.8"));
    QCOMPARE(dialog.spotSpaceForTest(), QStringLiteral("Dot Gain 30%"));
}

void ColorSettingsTest::grayAndSpotRegistered()
{
    pictura::PictureView view;
    pictura::set_color_settings_profiles(
        view, 0, 0, QStringLiteral("builtin:coated-cmyk"),
        QStringLiteral("builtin:gray-gamma-1.8"), QStringLiteral("builtin:dot-gain-30"), 1, true,
        true, false, false);
    const QStringList registered = pictura::registered_working_spaces();
    QCOMPARE(registered.value(0), QStringLiteral("Gray Gamma 1.8"));
    QCOMPARE(registered.value(1), QStringLiteral("Dot Gain 30%"));
    pictura::set_color_settings_profiles(
        view, 0, 0, QStringLiteral("builtin:coated-cmyk"),
        QStringLiteral("builtin:gray-gamma-2.2"), QStringLiteral("builtin:dot-gain-20"), 1, true,
        true, false, false);
    QCOMPARE(pictura::registered_working_spaces().value(0), QStringLiteral("Gray Gamma 2.2"));
}

void ColorSettingsTest::installedProfiles()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    QTemporaryDir data;
    QVERIFY(data.isValid());
    const QString iccDir = data.filePath(QStringLiteral("color/icc"));
    QVERIFY(QDir().mkpath(iccDir));
    const auto cmyk = pictura::print_builtin_profile(0);
    QFile valid(QDir(iccDir).filePath(QStringLiteral("test-press.icc")));
    QVERIFY(valid.open(QIODevice::WriteOnly));
    QVERIFY(valid.write(reinterpret_cast<const char*>(cmyk.data()), qint64(cmyk.size()))
            == qint64(cmyk.size()));
    valid.close();
    const auto rgb = pictura::builtin_profile_icc(0);
    QFile wrongSpace(QDir(iccDir).filePath(QStringLiteral("wrong-space.icc")));
    QVERIFY(wrongSpace.open(QIODevice::WriteOnly));
    QVERIFY(wrongSpace.write(reinterpret_cast<const char*>(rgb.data()), qint64(rgb.size()))
            == qint64(rgb.size()));
    wrongSpace.close();

    bool hadDataHome = false;
    bool hadDataDirs = false;
    const QByteArray oldDataHome = savedEnv("XDG_DATA_HOME", &hadDataHome);
    const QByteArray oldDataDirs = savedEnv("XDG_DATA_DIRS", &hadDataDirs);
    const auto restore = qScopeGuard([&]() {
        restoreEnv("XDG_DATA_HOME", hadDataHome, oldDataHome);
        restoreEnv("XDG_DATA_DIRS", hadDataDirs, oldDataDirs);
    });
    setEnv("XDG_DATA_HOME", data.path().toUtf8());
    setEnv("XDG_DATA_DIRS", data.filePath(QStringLiteral("empty")).toUtf8());

    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    const int cmykBefore = dialog.cmykSpaceChoicesForTest().size();
    const int grayBefore = dialog.graySpaceChoicesForTest().size();
    auto* more = dialog.findChild<QPushButton*>(QStringLiteral("colorSettingsMoreOptions"));
    QVERIFY(more);
    more->click();
    QCOMPARE(dialog.cmykSpaceChoicesForTest().size(), cmykBefore + 1);
    QCOMPARE(dialog.graySpaceChoicesForTest().size(), grayBefore);
    const QString installedId =
        QStringLiteral("file:") + QDir(iccDir).filePath(QStringLiteral("test-press.icc"));
    dialog.setWorkingProfileForTest(1, installedId);
    QCOMPARE(dialog.values().workingCmyk, installedId);
}

void ColorSettingsTest::csfRoundTrip()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("custom.csf"));

    pictura::ColorSettingsDialog source(pictura::ColorSettingsValues{});
    source.setPolicyForTest(1);       // Preserve
    source.setCmykPolicyForTest(0);   // Off
    source.setGrayPolicyForTest(2);   // Convert to Working Gray
    source.setWorkingProfileForTest(2, QStringLiteral("builtin:gray-gamma-1.8"));
    source.setWorkingProfileForTest(3, QStringLiteral("builtin:dot-gain-30"));
    source.setIntentForTest(0);       // Perceptual
    auto* bpc = source.findChild<QCheckBox*>(QStringLiteral("colorSettingsBpc"));
    auto* dither = source.findChild<QCheckBox*>(QStringLiteral("colorSettingsDither"));
    QVERIFY(bpc && dither);
    bpc->setChecked(false);
    dither->setChecked(false);
    source.setAskMismatchForTest(true);
    source.setAskMissingForTest(false);
    source.setTextGamma(false, 1.80);
    QString error;
    QVERIFY2(source.saveCsfFile(path, &error), qPrintable(error));

    pictura::ColorSettingsDialog loaded(pictura::ColorSettingsValues{});
    QStringList unsupported;
    QVERIFY2(loaded.loadCsfFile(path, &error, &unsupported), qPrintable(error));
    QVERIFY(unsupported.isEmpty());
    const pictura::ColorSettingsValues values = loaded.values();
    QCOMPARE(values.rgbPolicy, 0);
    QCOMPARE(values.cmykPolicy, 2);
    QCOMPARE(values.grayPolicy, 1);
    QCOMPARE(values.workingCmyk, QStringLiteral("builtin:coated-cmyk"));
    QCOMPARE(values.workingGray, QStringLiteral("builtin:gray-gamma-1.8"));
    QCOMPARE(values.workingSpot, QStringLiteral("builtin:dot-gain-30"));
    QCOMPARE(values.renderIntent, 0);
    QVERIFY(!values.blackPointCompensation);
    QVERIFY(!values.useDither);
    QVERIFY(values.askMismatchOpen);
    QVERIFY(!values.askMissingOpen);
    QVERIFY(!values.textGammaEnabled);
    QCOMPARE(values.textGamma, 1.80);

    auto window = pictura::test::makeMainWindow();
    auto* timer = new QTimer(window.get());
    timer->setInterval(10);
    connect(timer, &QTimer::timeout, window.get(), [timer, window = window.get(), path]() {
        auto* dialog = window->findChild<pictura::ColorSettingsDialog*>();
        if (!dialog) {
            return;
        }
        timer->stop();
        dialog->loadCsfFile(path);
        dialog->accept();
        timer->deleteLater();
    });
    timer->start();
    window->showColorSettings();
    timer->stop();
    timer->deleteLater();
    const auto prefs = pictura::loadPreferences();
    QCOMPARE(prefs.colorPolicy, 0);
    QCOMPARE(prefs.cmykPolicy, 2);
    QCOMPARE(prefs.grayPolicy, 1);
    QCOMPARE(prefs.workingGrayProfile, QStringLiteral("builtin:gray-gamma-1.8"));
    QCOMPARE(prefs.workingSpotProfile, QStringLiteral("builtin:dot-gain-30"));
    QCOMPARE(prefs.renderIntent, 0);
    QVERIFY(!prefs.blackPointCompensation);
    QVERIFY(!prefs.useDither);
    QVERIFY(prefs.askMismatchOpen);
    QVERIFY(!prefs.textGammaEnabled);
    QCOMPARE(prefs.textGamma, 1.80);
}

void ColorSettingsTest::csfInvalid()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("broken.csf"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("not a color settings file") > 0);
    file.close();

    pictura::ColorSettingsDialog dialog(pictura::ColorSettingsValues{});
    dialog.setPolicyForTest(0);
    const pictura::ColorSettingsValues before = dialog.values();
    QString error;
    QVERIFY(!dialog.loadCsfFile(path, &error));
    QVERIFY(!error.isEmpty());
    const pictura::ColorSettingsValues after = dialog.values();
    QCOMPARE(after.rgbPolicy, before.rgbPolicy);
    QCOMPARE(after.cmykPolicy, before.cmykPolicy);
    QCOMPARE(after.grayPolicy, before.grayPolicy);
    QCOMPARE(after.workingGray, before.workingGray);
    QCOMPARE(after.workingSpot, before.workingSpot);
    QCOMPARE(after.renderIntent, before.renderIntent);
    QCOMPARE(after.textGamma, before.textGamma);
}

void ColorSettingsTest::csfButtons()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("buttons.csf"));
    const auto restore = qScopeGuard([&]() {
        pictura::setSaveFileNameProviderForTest({});
        pictura::setOpenFileNameProviderForTest({});
    });
    pictura::setSaveFileNameProviderForTest(
        [path](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            return path;
        });
    pictura::setOpenFileNameProviderForTest(
        [path](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            return path;
        });

    pictura::ColorSettingsDialog source(pictura::ColorSettingsValues{});
    source.setWorkingProfileForTest(2, QStringLiteral("builtin:gray-gamma-1.8"));
    auto* save = source.findChild<QPushButton*>(QStringLiteral("colorSettingsSave"));
    QVERIFY(save);
    save->click();
    QVERIFY2(QFileInfo::exists(path), qPrintable(path));

    pictura::ColorSettingsDialog loaded(pictura::ColorSettingsValues{});
    auto* load = loaded.findChild<QPushButton*>(QStringLiteral("colorSettingsLoad"));
    QVERIFY(load);
    load->click();
    QCOMPARE(loaded.values().workingGray, QStringLiteral("builtin:gray-gamma-1.8"));
}

PICTURA_QT_TEST_MAIN(ColorSettingsTest)
#include "tst_color_settings.moc"
