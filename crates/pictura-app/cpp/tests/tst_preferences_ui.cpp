// Preferences layout controls: the Interface Brightness spin box, the Edit >
// Preferences menu entry, and the Transparency & Gamut warning appearance
// controls.

#include <QtTest/QtTest>

#include <QtWidgets/QAbstractSpinBox>
#include <QtWidgets/QApplication>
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
    void themeComboOffersMidnight();
    void themeComboOffersSand();
    void themeComboOffersBusinessClass();
    void themeComboOffersFlamingo();
    void themeComboOffersCorrosion();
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
    window_->setThemeFamily(0);
    window_->setBrightnessLevel(pictura::Theme::kDefaultLevel);
    if (pictura::PreferencesDialog* dialog = window_->preferencesDialog()) {
        dialog->setThemeFamily(0);
        dialog->setBrightnessLevel(pictura::Theme::kDefaultLevel);
        dialog->hide();
    }
}

void PreferencesUiTest::brightnessSpinBoxStepsAndAligns()
{
    window_->showPreferences(pictura::PreferencesDialog::kInterface);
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

void PreferencesUiTest::themeComboOffersMidnight()
{
    window_->setThemeFamily(0);
    window_->showPreferences(pictura::PreferencesDialog::kInterface);
    auto* dialog = window_->preferencesDialog();
    QVERIFY(dialog);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("preferencesThemeFamily"));
    QVERIFY(theme);
    QCOMPARE(theme->itemText(0), QStringLiteral("Dark"));
    QCOMPARE(theme->itemData(0).toInt(), 0);
    QCOMPARE(theme->itemText(1), QStringLiteral("Light"));
    QCOMPARE(theme->itemData(1).toInt(), 1);
    QCOMPARE(theme->itemText(2), QStringLiteral("Midnight"));
    QCOMPARE(theme->itemData(2).toInt(), 2);

    theme->setCurrentIndex(theme->findData(2));
    QCOMPARE(window_->themeFamily(), 2);
    QCOMPARE(pictura::loadPreferences().themeFamily, 2);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Midnight);
    QCOMPARE(qApp->styleSheet(),
             pictura::Theme::styleSheet(pictura::Theme::ThemeFamily::Midnight,
                                        window_->brightnessLevel()));

    theme->setCurrentIndex(theme->findData(0));
    QCOMPARE(window_->themeFamily(), 0);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Dark);
}

void PreferencesUiTest::themeComboOffersSand()
{
    window_->setThemeFamily(0);
    window_->showPreferences(pictura::PreferencesDialog::kInterface);
    auto* dialog = window_->preferencesDialog();
    QVERIFY(dialog);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("preferencesThemeFamily"));
    QVERIFY(theme);
    QCOMPARE(theme->itemText(3), QStringLiteral("Sand"));
    QCOMPARE(theme->itemData(3).toInt(), 3);

    theme->setCurrentIndex(theme->findData(3));
    QCOMPARE(window_->themeFamily(), 3);
    QCOMPARE(pictura::loadPreferences().themeFamily, 3);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Sand);
    QCOMPARE(qApp->styleSheet(),
             pictura::Theme::styleSheet(pictura::Theme::ThemeFamily::Sand,
                                        window_->brightnessLevel()));

    theme->setCurrentIndex(theme->findData(0));
    QCOMPARE(window_->themeFamily(), 0);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Dark);
}

void PreferencesUiTest::themeComboOffersBusinessClass()
{
    window_->setThemeFamily(0);
    window_->showPreferences(pictura::PreferencesDialog::kInterface);
    auto* dialog = window_->preferencesDialog();
    QVERIFY(dialog);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("preferencesThemeFamily"));
    QVERIFY(theme);
    QCOMPARE(theme->itemText(4), QStringLiteral("Business Class"));
    QCOMPARE(theme->itemData(4).toInt(), 4);

    theme->setCurrentIndex(theme->findData(4));
    QCOMPARE(window_->themeFamily(), 4);
    QCOMPARE(pictura::loadPreferences().themeFamily, 4);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::BusinessClass);
    QCOMPARE(qApp->styleSheet(),
             pictura::Theme::styleSheet(pictura::Theme::ThemeFamily::BusinessClass,
                                        window_->brightnessLevel()));

    theme->setCurrentIndex(theme->findData(0));
    QCOMPARE(window_->themeFamily(), 0);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Dark);
}

void PreferencesUiTest::themeComboOffersFlamingo()
{
    window_->setThemeFamily(0);
    window_->showPreferences(pictura::PreferencesDialog::kInterface);
    auto* dialog = window_->preferencesDialog();
    QVERIFY(dialog);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("preferencesThemeFamily"));
    QVERIFY(theme);
    QCOMPARE(theme->itemText(5), QStringLiteral("Flamingo"));
    QCOMPARE(theme->itemData(5).toInt(), 5);

    theme->setCurrentIndex(theme->findData(5));
    QCOMPARE(window_->themeFamily(), 5);
    QCOMPARE(pictura::loadPreferences().themeFamily, 5);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Flamingo);
    QCOMPARE(qApp->styleSheet(),
             pictura::Theme::styleSheet(pictura::Theme::ThemeFamily::Flamingo,
                                        window_->brightnessLevel()));

    theme->setCurrentIndex(theme->findData(0));
    QCOMPARE(window_->themeFamily(), 0);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Dark);
}

void PreferencesUiTest::themeComboOffersCorrosion()
{
    window_->setThemeFamily(0);
    window_->showPreferences(pictura::PreferencesDialog::kInterface);
    auto* dialog = window_->preferencesDialog();
    QVERIFY(dialog);
    auto* theme = dialog->findChild<QComboBox*>(QStringLiteral("preferencesThemeFamily"));
    QVERIFY(theme);
    QCOMPARE(theme->itemText(6), QStringLiteral("Corrosion"));
    QCOMPARE(theme->itemData(6).toInt(), 6);

    theme->setCurrentIndex(theme->findData(6));
    QCOMPARE(window_->themeFamily(), 6);
    QCOMPARE(pictura::loadPreferences().themeFamily, 6);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Corrosion);
    QCOMPARE(qApp->styleSheet(),
             pictura::Theme::styleSheet(pictura::Theme::ThemeFamily::Corrosion,
                                        window_->brightnessLevel()));

    theme->setCurrentIndex(theme->findData(0));
    QCOMPARE(window_->themeFamily(), 0);
    QCOMPARE(pictura::Theme::currentFamily(), pictura::Theme::ThemeFamily::Dark);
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
