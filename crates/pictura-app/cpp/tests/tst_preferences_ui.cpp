// Preferences layout controls: the General Brightness spin box, the Edit >
// Preferences menu entry, and the Transparency & Gamut warning appearance
// controls.

#include <QtTest/QtTest>

#include <QtWidgets/QAbstractSpinBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>

#include "commands.h"
#include "frame.h"
#include "preferences.h"
#include "preferences_dialog.h"
#include "theme.h"

#include "qt_test_support.h"

class PreferencesUiTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void brightnessSpinBoxStepsAndAligns();
    void brightnessShortcutStepsLevel();
    void editMenuContainsPreferences();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PreferencesUiTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void PreferencesUiTest::cleanup()
{
    window_->setBrightnessLevel(pictura::Theme::kDefaultLevel);
    if (pictura::PreferencesDialog* dialog = window_->preferencesDialog()) {
        dialog->setBrightnessLevel(pictura::Theme::kDefaultLevel);
        dialog->hide();
    }
}

void PreferencesUiTest::brightnessSpinBoxStepsAndAligns()
{
    window_->showPreferences(pictura::PreferencesDialog::kGeneral);
    auto* dialog = window_->preferencesDialog();
    QVERIFY(dialog);
    auto* field = dialog->findChild<QSpinBox*>(QStringLiteral("preferencesBrightness"));
    QVERIFY2(field, "Brightness is a numeric spin box");
    QVERIFY2(field->buttonSymbols() != QAbstractSpinBox::NoButtons,
             "Brightness has up and down arrows");
    QCOMPARE(field->minimum(), 0);
    QCOMPARE(field->maximum(), pictura::Theme::kLevelCount - 1);
    QCOMPARE(field->value(), window_->brightnessLevel());
    QVERIFY2(!dialog->findChild<QSlider*>(QStringLiteral("preferencesBrightnessSlider")),
             "Brightness has no slider");

    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("preferencesThemeFamily"));
    QVERIFY(theme);
    QCoreApplication::processEvents();
    QCOMPARE(field->geometry().left(), theme->geometry().left());

    field->setValue(3);
    QCOMPARE(window_->brightnessLevel(), 3);
    QCOMPARE(pictura::loadPreferences().brightnessLevel, 3);
    field->stepDown();
    QCOMPARE(field->value(), 2);
    QCOMPARE(window_->brightnessLevel(), 2);
    field->stepUp();
    QCOMPARE(field->value(), 3);
    QCOMPARE(window_->brightnessLevel(), 3);
}

void PreferencesUiTest::brightnessShortcutStepsLevel()
{
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
    window_->setBrightnessLevel(pictura::Theme::kDefaultLevel);
    QTest::keyClick(window_.get(), Qt::Key_F2, Qt::ShiftModifier);
    QCOMPARE(window_->brightnessLevel(), pictura::Theme::kDefaultLevel + 1);
    QTest::keyClick(window_.get(), Qt::Key_F1, Qt::ShiftModifier);
    QCOMPARE(window_->brightnessLevel(), pictura::Theme::kDefaultLevel);
}

void PreferencesUiTest::editMenuContainsPreferences()
{
    QMenu* edit = window_->registry()->menu({QStringLiteral("Edit")});
    QMenu* preferences = window_->registry()->menu(
        {QStringLiteral("Edit"), QStringLiteral("Preferences")});
    QVERIFY2(edit && preferences, "Edit > Preferences submenu exists");
    QVERIFY2(edit->actions().contains(preferences->menuAction()),
             "Edit menu contains the Preferences submenu");
    QCOMPARE(preferences->menuAction()->menuRole(), QAction::NoRole);
    QVERIFY2(window_->registry()->action(
                 QString::fromLatin1(pictura::command_ids::EditPreferencesGeneral)),
             "Edit > Preferences > General is present");
}

PICTURA_QT_TEST_MAIN(PreferencesUiTest)
#include "tst_preferences_ui.moc"
