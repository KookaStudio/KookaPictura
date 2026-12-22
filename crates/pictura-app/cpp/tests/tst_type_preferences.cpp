// The Type preferences pane (#517/#518/#887): the East Asian and Middle
// Eastern options gate the panel controls, and Missing Glyph Protection gates
// per-character font fallback. The settings are process-wide and persist in the
// session store.

#include <QtTest/QtTest>

#include "commands.h"
#include "font_combo.h"
#include "frame.h"
#include "fonts.h"
#include "panels/character_panel.h"
#include "panels/paragraph_panel.h"
#include "panels/numeric_field.h"
#include "preferences_dialog.h"
#include "selftest_paint_fixture.h"
#include "session.h"
#include "preferences.h"
#include "type_fonts.h"
#include "type_key_filter.h"

#include "api/view_bridge.h"

#include "api/type_api.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QRadioButton>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

QImage seed()
{
    QImage image(200, 160, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

QString typeLayer(const Fixture& f)
{
    for (int i = 0; i < f.view->layer_count(); ++i) {
        if (pictura::type_api::readLayer(*f.view, QString::number(i)).isType) {
            return QString::number(i);
        }
    }
    return QString();
}

} // namespace

class TypePreferencesTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void defaults();
    void persists();
    void typePageUsesPhotoshopTwoColumnLayout();
    void engineTogglesPanelVisibility();
    void tsumeAppearsWithAsianOptions();
    void directionAppearsWithMiddleEastern();
    void hidingKeepsStoredValue();
    void glyphProtectionTogglesFallback();
    void smartQuotesConvertTypedQuotes();
    void showFontNamesInEnglishAffectsFontLists();
    void escKeyCommitsTextWhenEnabled();

private:
    void showFrame();
    void openTypePreferences();
    QString makeTypeLayer(Fixture& f, const QString& text = QStringLiteral("Hello"));

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void TypePreferencesTest::initTestCase()
{
    pictura::registerBundledFonts();
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void TypePreferencesTest::cleanup()
{
    pictura::setUseSmartQuotes(true);
    pictura::setEscKeyCommitsText(false);
    pictura::setShowFontNamesInEnglish(false);
    pictura::type_api::setMissingGlyphProtection(true);
}

void TypePreferencesTest::showFrame()
{
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
}

void TypePreferencesTest::openTypePreferences()
{
    window_->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::EditPreferencesType));
    QCoreApplication::processEvents();
}

QString TypePreferencesTest::makeTypeLayer(Fixture& f, const QString& text)
{
    window_->setActiveTool(pictura::ToolId::HorizontalType);
    pictura::TypeOptions o =
        f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType)->get();
    o.size = 30.0;
    f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType)->set(o);
    f.drag({QPointF(10, 60)});
    QTest::keyClicks(f.canvas, text);
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    return typeLayer(f);
}

void TypePreferencesTest::defaults()
{
    pictura::PreferencesDialog dialog;
    QVERIFY(dialog.checkboxForTest(QStringLiteral("useSmartQuotes")));
    QVERIFY(dialog.checkboxForTest(QStringLiteral("missingGlyphProtection")));
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("showFontNamesInEnglish")));
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("useEscKeyToCommit")));
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("showAsianTextOptions")));
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("middleEastern")));
}

void TypePreferencesTest::persists()
{
    auto state = pictura::loadPreferences();
    state.typeShowAsianOptions = true;
    state.typeMiddleEastern = true;
    state.typeMissingGlyphProtection = false;
    state.typeUseSmartQuotes = false;
    state.typeShowFontNamesInEnglish = true;
    state.typeUseEscKeyToCommit = true;
    QVERIFY(pictura::savePreferences(pictura::loadPreferences(), state));

    const auto loaded = pictura::loadPreferences();
    QVERIFY(loaded.typeShowAsianOptions);
    QVERIFY(loaded.typeMiddleEastern);
    QVERIFY(!loaded.typeMissingGlyphProtection);
    QVERIFY(!loaded.typeUseSmartQuotes);
    QVERIFY(loaded.typeShowFontNamesInEnglish);
    QVERIFY(loaded.typeUseEscKeyToCommit);

    pictura::type_api::setMissingGlyphProtection(loaded.typeMissingGlyphProtection);
    QVERIFY(!pictura::type_api::missingGlyphProtection());
    pictura::type_api::setMissingGlyphProtection(true);
}

void TypePreferencesTest::typePageUsesPhotoshopTwoColumnLayout()
{
    pictura::PreferencesDialog dialog;
    auto* options = dialog.findChild<QGroupBox*>(
        QStringLiteral("preferencesTypeOptionsGroup"));
    auto* engines = dialog.findChild<QGroupBox*>(
        QStringLiteral("preferencesTextEngineOptionsGroup"));
    QVERIFY2(options && engines, "both Type groups are present");
    QCOMPARE(options->title(), QStringLiteral("Type Options"));
    QCOMPARE(engines->title(), QStringLiteral("Choose Text Engine Options"));
    for (const char* key : {"useSmartQuotes", "missingGlyphProtection",
                            "showFontNamesInEnglish", "useEscKeyToCommit",
                            "fillPlaceholderText"}) {
        auto* box = dialog.findChild<QCheckBox*>(
            QStringLiteral("preferences_") + QString::fromLatin1(key));
        QVERIFY2(box, key);
        QVERIFY2(options->isAncestorOf(box), key);
    }
    auto* east = dialog.findChild<QRadioButton*>(
        QStringLiteral("preferencesEastAsianTextEngine"));
    auto* middle = dialog.findChild<QRadioButton*>(
        QStringLiteral("preferencesMiddleEasternTextEngine"));
    QVERIFY(east && middle);
    QVERIFY(engines->isAncestorOf(east) && engines->isAncestorOf(middle));
    QCOMPARE(east->text(), QStringLiteral("East Asian"));
    QCOMPARE(middle->text(), QStringLiteral("Middle Eastern and South Asian"));
    auto* note = dialog.findChild<QLabel*>(QStringLiteral("preferencesTextEngineNote"));
    QVERIFY(note);
    QCOMPARE(note->text(),
             QStringLiteral("Changes will take effect the next time you create a document."));

    east->click();
    QVERIFY(dialog.checkboxForTest(QStringLiteral("showAsianTextOptions")));
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("middleEastern")));
    middle->click();
    QVERIFY(dialog.checkboxForTest(QStringLiteral("middleEastern")));
    QVERIFY(dialog.checkboxForTest(QStringLiteral("showAsianTextOptions")));
    middle->click();
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("middleEastern")));
    QVERIFY(dialog.checkboxForTest(QStringLiteral("showAsianTextOptions")));
    east->click();
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("showAsianTextOptions")));
    QVERIFY(!dialog.checkboxForTest(QStringLiteral("middleEastern")));
}

void TypePreferencesTest::engineTogglesPanelVisibility()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_prefs_panels"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    QVERIFY(!makeTypeLayer(f).isEmpty());
    auto* paragraph = frame.findChild<pictura::ParagraphPanel*>();
    QVERIFY(paragraph);
    paragraph->setView(f.view);
    paragraph->setMiddleEastern(false);
    QVERIFY(!paragraph->directionVisibleForTest());

    openTypePreferences();
    auto* prefs = frame.findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    prefs->setCheckboxForTest(QStringLiteral("middleEastern"), true);
    QVERIFY(paragraph->directionVisibleForTest());
    prefs->setCheckboxForTest(QStringLiteral("middleEastern"), false);
    QVERIFY(!paragraph->directionVisibleForTest());
}

void TypePreferencesTest::tsumeAppearsWithAsianOptions()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_prefs_tsume"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    QVERIFY(!makeTypeLayer(f).isEmpty());
    auto* character = frame.findChild<pictura::CharacterPanel*>();
    QVERIFY(character);
    character->setView(f.view);
    character->setShowAsianOptions(false);
    QVERIFY(!character->tsumeFieldForTest()->isVisibleTo(character));

    openTypePreferences();
    auto* prefs = frame.findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    prefs->setCheckboxForTest(QStringLiteral("showAsianTextOptions"), true);
    QVERIFY(character->tsumeFieldForTest()->isVisibleTo(character));
    prefs->setCheckboxForTest(QStringLiteral("showAsianTextOptions"), false);
}

void TypePreferencesTest::directionAppearsWithMiddleEastern()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_prefs_direction"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    QVERIFY(!makeTypeLayer(f).isEmpty());
    auto* paragraph = frame.findChild<pictura::ParagraphPanel*>();
    QVERIFY(paragraph);
    paragraph->setView(f.view);
    paragraph->setMiddleEastern(false);
    QVERIFY(!paragraph->directionVisibleForTest());
    paragraph->setMiddleEastern(true);
    QVERIFY(paragraph->directionVisibleForTest());
    paragraph->setMiddleEastern(false);
}

void TypePreferencesTest::hidingKeepsStoredValue()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_prefs_tsume_kept"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    const QString path = makeTypeLayer(f);
    QVERIFY(!path.isEmpty());
    auto* character = frame.findChild<pictura::CharacterPanel*>();
    QVERIFY(character);
    character->setShowAsianOptions(true);
    character->setView(f.view);
    character->refresh();
    character->tsumeFieldForTest()->setValue(50.0);
    emit character->tsumeFieldForTest()->valueCommitted(50.0);
    QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.character.tsume, 50.0);

    character->setShowAsianOptions(false);
    character->setShowAsianOptions(true);
    QCOMPARE(character->tsumeFieldForTest()->value(), 50.0);
    character->setShowAsianOptions(false);
}

void TypePreferencesTest::glyphProtectionTogglesFallback()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_prefs_glyph"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    pictura::registerTypeFallbacks();
    const QString text = QStringLiteral("A") + QChar(0x0370);
    pictura::TypeSetting setting{};
    setting.x = 30.0;
    setting.y = 120.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 48.0;
    QVERIFY(!pictura::type_api::commitLayer(*f.view, {text, QStringLiteral("Liberation Sans"), setting, character, pictura::type_api::defaultParagraphSetting()}).isEmpty());
    f.frame.refresh();
    const QImage on = f.canvas->image();

    pictura::type_api::setMissingGlyphProtection(false);
    pictura::type_api::refreshMissingGlyphProtection(*f.view);
    f.frame.refresh();
    const QImage off = f.canvas->image();
    pictura::type_api::setMissingGlyphProtection(true);
    pictura::type_api::refreshMissingGlyphProtection(*f.view);
    QVERIFY2(on != off, "the fallback face changes the uncovered glyph");
}

void TypePreferencesTest::smartQuotesConvertTypedQuotes()
{
    QCOMPARE(pictura::applySmartQuotes(QStringLiteral("\"Hello\" 'x' don't"), QChar()),
             QStringLiteral("“Hello” ‘x’ don’t"));

    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_smart_quotes"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    frame.setActiveTool(pictura::ToolId::HorizontalType);
    pictura::TypeOptions o =
        f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType)->get();
    o.size = 30.0;
    f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType)->set(o);
    const auto texts = [&f]() {
        QStringList out;
        for (int i = 0; i < f.view->layer_count(); ++i) {
            const auto spec = pictura::type_api::readLayer(*f.view, QString::number(i));
            if (spec.isType) {
                out.append(spec.spec.text);
            }
        }
        return out;
    };

    pictura::setUseSmartQuotes(true);
    f.drag({QPointF(10, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("\"Hi\""));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    QVERIFY2(texts().contains(QStringLiteral("“Hi”")), "smart quotes convert typed quotes");

    pictura::setUseSmartQuotes(false);
    f.drag({QPointF(10, 120)});
    QTest::keyClicks(f.canvas, QStringLiteral("\"Bye\""));
    QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
    QVERIFY2(texts().contains(QStringLiteral("\"Bye\"")),
             "straight quotes stay straight when the option is off");
    QVERIFY(!texts().contains(QStringLiteral("“Bye”")));
}

void TypePreferencesTest::showFontNamesInEnglishAffectsFontLists()
{
    QCOMPARE(pictura::englishFamilyName(QStringLiteral("Noto Sans")),
             QStringLiteral("Noto Sans"));
    QCOMPARE(pictura::englishFamilyName(QStringLiteral("Pictura Missing Face")),
             QStringLiteral("Pictura Missing Face"));

    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_english_names"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    openTypePreferences();
    auto* prefs = frame.findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    prefs->setCheckboxForTest(QStringLiteral("showFontNamesInEnglish"), true);
    QVERIFY(pictura::showFontNamesInEnglish());
    QVERIFY(prefs->checkboxForTest(QStringLiteral("showFontNamesInEnglish")));
    prefs->setCheckboxForTest(QStringLiteral("showFontNamesInEnglish"), false);
    QVERIFY(!pictura::showFontNamesInEnglish());
    prefs->hide();
}

void TypePreferencesTest::escKeyCommitsTextWhenEnabled()
{
    pictura::PicturaMainWindow& frame = *window_;
    Fixture f(frame, seed(), QStringLiteral("pictura_type_esc_commit"));
    QVERIFY2(f.ok(), "type fixture");
    showFrame();
    frame.setActiveTool(pictura::ToolId::HorizontalType);
    pictura::TypeOptions o =
        f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType)->get();
    o.size = 30.0;
    f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType)->set(o);
    const auto texts = [&f]() {
        QStringList out;
        for (int i = 0; i < f.view->layer_count(); ++i) {
            const auto spec = pictura::type_api::readLayer(*f.view, QString::number(i));
            if (spec.isType) {
                out.append(spec.spec.text);
            }
        }
        return out;
    };

    openTypePreferences();
    auto* prefs = frame.findChild<pictura::PreferencesDialog*>();
    QVERIFY(prefs);
    prefs->setCheckboxForTest(QStringLiteral("useEscKeyToCommit"), true);
    QVERIFY(pictura::escKeyCommitsText());

    const int layers = f.view->layer_count();
    f.drag({QPointF(10, 60)});
    QTest::keyClicks(f.canvas, QStringLiteral("commit"));
    QTest::keyClick(f.canvas, Qt::Key_Escape);
    QVERIFY(!f.tools->textSession() || !f.tools->textSession()->textActive());
    QVERIFY(f.view->layer_count() > layers);
    QVERIFY(texts().contains(QStringLiteral("commit")));

    prefs->setCheckboxForTest(QStringLiteral("useEscKeyToCommit"), false);
    QVERIFY(!pictura::escKeyCommitsText());
    const int afterCommit = f.view->layer_count();
    f.drag({QPointF(10, 120)});
    QTest::keyClicks(f.canvas, QStringLiteral("cancel"));
    QTest::keyClick(f.canvas, Qt::Key_Escape);
    QCOMPARE(f.view->layer_count(), afterCommit);
    prefs->hide();
}

PICTURA_QT_TEST_MAIN(TypePreferencesTest)
#include "tst_type_preferences.moc"
