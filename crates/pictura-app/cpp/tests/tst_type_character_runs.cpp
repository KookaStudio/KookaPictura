// Per-selection type styling (#2015): the options bar and the Character panel
// restyle the selected characters, the caret, or the whole selected layer.

#include <QtTest/QtTest>

#include "api/layers_bridge.h"
#include "api/type_api.h"
#include "commands.h"
#include "panels/character_panel.h"
#include "panels/numeric_field.h"
#include "selftest_paint_fixture.h"
#include "type_action_record.h"
#include "type_style_runs.h"
#include "type_text_edit.h"

#include <QtGui/QFontDatabase>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFontComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QToolButton>

#include "qt_test_support.h"

#include <algorithm>

namespace {

using paint_fixture::Fixture;
using pictura::TypeStyle;

const QString kText = QStringLiteral("one two six");

QImage seed()
{
    QImage image(500, 300, QImage::Format_RGB32);
    image.fill(Qt::white);
    return image;
}

bool dispatch(Fixture& f, const QString& id)
{
    f.frame.registry()->refresh();
    return f.frame.registry()->dispatch(id);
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

pictura::type_api::TypeSpec layerType(const Fixture& f)
{
    return pictura::type_api::readLayer(*f.view, typeLayer(f)).spec;
}

pictura::TypeGroup* bar(const Fixture& f)
{
    return f.tools->optionsFor<pictura::TypeGroup>(pictura::ToolId::HorizontalType);
}

// Each run as "text:value", for a readable comparison.
template <typename Value>
QStringList runs(const pictura::type_api::TypeSpec& spec, Value value)
{
    const pictura::TypeStyleRuns styles(spec);
    QStringList out;
    QVariant last;
    int start = 0;
    for (int i = 0; i <= spec.text.size(); ++i) {
        const QVariant next = i < spec.text.size() ? QVariant(value(styles.at(i))) : QVariant();
        if (i > 0 && next != last) {
            out << spec.text.mid(start, i - start) + QLatin1Char(':') + last.toString();
            start = i;
        }
        last = next;
    }
    return out;
}

QStringList sizes(const pictura::type_api::TypeSpec& spec)
{
    return runs(spec, [](const TypeStyle& s) { return QString::number(s.character.size); });
}

QStringList colors(const pictura::type_api::TypeSpec& spec)
{
    return runs(spec, [](const TypeStyle& s) { return QColor::fromRgba(s.character.color).name(); });
}

QStringList fontStyles(const pictura::type_api::TypeSpec& spec)
{
    return runs(spec, [](const TypeStyle& s) { return s.character.font_style; });
}

void typeInto(QComboBox* combo, const QString& text)
{
    combo->setEditText(text);
    emit combo->lineEdit()->editingFinished();
}

} // namespace

class TypeCharacterRunsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void resizesOnlyTheSelectedWord();
    void attributesApplyToTheSelection();
    void caretStylesTypedText();
    void layerChangeKeepsOtherDifferences();
    void mixedFieldsAreBlank();
    void runsFollowEdits();
    void undoAndActionsKeepRuns();
    void verticalTypeKeepsOneStyle();
    void fontStyleOfOneWordIsKept();
    void fontStyleStaysWithinEachFamily();
    void swatchFillsEveryRun();
    void menuToggleTurnsOnForAll();

private:
    void key(Qt::Key k, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        QTest::keyClick(f_->canvas, k, mods);
    }
    void commit() { key(Qt::Key_Return, Qt::ControlModifier); }
    // Type and commit `kText` at 24 px, black.
    void makeLayer();
    void reopen();
    // Select the middle word of the open session.
    void selectMiddleWord();
    // A committed layer whose middle word is 48 px.
    void makeMixedLayer();
    QComboBox* barSize();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    std::unique_ptr<Fixture> f_;
    pictura::CharacterPanel* panel_ = nullptr;
    pictura::TypeOptions saved_;
    QColor foreground_;
};

void TypeCharacterRunsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    panel_ = window_->findChild<pictura::CharacterPanel*>();
    QVERIFY(panel_);
}

void TypeCharacterRunsTest::init()
{
    f_ = std::make_unique<Fixture>(*window_, seed(), QStringLiteral("pictura_type_runs"));
    QVERIFY2(f_->ok(), "type fixture");
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->activateWindow();
    QCoreApplication::processEvents();
    saved_ = bar(*f_)->get();
    foreground_ = f_->tools->foreground();
    window_->setActiveTool(pictura::ToolId::HorizontalType);
    f_->tools->setForeground(Qt::black);
    pictura::TypeOptions o = bar(*f_)->get();
    o.size = 24.0;
    o.family = QStringLiteral("Liberation Sans");
    bar(*f_)->set(o);
}

void TypeCharacterRunsTest::cleanup()
{
    if (pictura::TextSession* session = f_->tools->textSession(); session && session->textActive()) {
        session->cancelText();
    }
    window_->setActiveTool(pictura::ToolId::Move);
    bar(*f_)->set(saved_);
    f_->tools->setForeground(foreground_);
    f_.reset();
}

void TypeCharacterRunsTest::makeLayer()
{
    f_->drag({QPointF(20, 120)});
    QTest::keyClicks(f_->canvas, kText);
    commit();
    QCOMPARE(sizes(layerType(*f_)), QStringList{kText + QStringLiteral(":24")});
    panel_->setView(f_->view);
}

void TypeCharacterRunsTest::reopen()
{
    f_->drag({QPointF(30, 114)});
    QVERIFY(f_->tools->textSession() && f_->tools->textSession()->textActive());
}

void TypeCharacterRunsTest::selectMiddleWord()
{
    key(Qt::Key_Home, Qt::ControlModifier);
    key(Qt::Key_Right, Qt::ControlModifier);
    key(Qt::Key_Right);
    key(Qt::Key_Right, Qt::ControlModifier | Qt::ShiftModifier);
}

void TypeCharacterRunsTest::makeMixedLayer()
{
    makeLayer();
    reopen();
    selectMiddleWord();
    typeInto(barSize(), QStringLiteral("48"));
    commit();
}

QComboBox* TypeCharacterRunsTest::barSize()
{
    for (auto* combo : window_->findChildren<QComboBox*>(QStringLiteral("optionsTypeSize"))) {
        if (combo->isVisible()) {
            return combo;
        }
    }
    qFatal("no size field");
}

void TypeCharacterRunsTest::resizesOnlyTheSelectedWord()
{
    makeLayer();
    const int base = f_->view->history_index();
    reopen();
    selectMiddleWord();
    typeInto(barSize(), QStringLiteral("96"));
    commit();
    QVERIFY2(f_->committedOnce(base, "Edit Type Layer"), "one Edit Type Layer state");
    QCOMPARE(sizes(layerType(*f_)), QStringList({"one :24", "two:96", " six:24"}));
}

void TypeCharacterRunsTest::attributesApplyToTheSelection()
{
    makeLayer();
    reopen();
    selectMiddleWord();
    panel_->refresh();
    typeInto(panel_->trackingFieldForTest(), QStringLiteral("100"));
    panel_->underlineForTest()->click();
    f_->tools->setForeground(QColor(200, 0, 0));
    auto* family = panel_->findChild<QFontComboBox*>(QStringLiteral("characterFamily"));
    QVERIFY(family);
    const int noto = family->findText(QStringLiteral("Noto Sans"), Qt::MatchFixedString);
    QVERIFY(noto >= 0);
    family->setCurrentIndex(noto);
    commit();

    const pictura::type_api::TypeSpec spec = layerType(*f_);
    QCOMPARE(sizes(spec), QStringList{kText + QStringLiteral(":24")});
    QCOMPARE(colors(spec), QStringList({"one :#000000", "two:#c80000", " six:#000000"}));
    QCOMPARE(runs(spec, [](const TypeStyle& s) { return s.family; }),
             QStringList({"one :Liberation Sans", "two:Noto Sans", " six:Liberation Sans"}));
    QCOMPARE(runs(spec, [](const TypeStyle& s) { return s.character.tracking; }),
             QStringList({"one :0", "two:100", " six:0"}));
    QCOMPARE(runs(spec, [](const TypeStyle& s) { return int(s.character.underline); }),
             QStringList({"one :0", "two:1", " six:0"}));
}

void TypeCharacterRunsTest::caretStylesTypedText()
{
    makeLayer();
    reopen();
    key(Qt::Key_Home, Qt::ControlModifier);
    key(Qt::Key_Right, Qt::ControlModifier);
    typeInto(barSize(), QStringLiteral("48"));
    QTest::keyClicks(f_->canvas, QStringLiteral("XY"));
    QCOMPARE(bar(*f_)->get().size, 48.0);
    key(Qt::Key_End, Qt::ControlModifier);
    QCOMPARE(bar(*f_)->get().size, 24.0);
    // A size set at a caret that then moves away styles nothing.
    typeInto(barSize(), QStringLiteral("72"));
    key(Qt::Key_Left);
    QTest::keyClicks(f_->canvas, QStringLiteral("Z"));
    commit();
    QCOMPARE(sizes(layerType(*f_)), QStringList({"one:24", "XY:48", " two siZx:24"}));
}

void TypeCharacterRunsTest::layerChangeKeepsOtherDifferences()
{
    makeMixedLayer();
    const int base = f_->view->history_index();
    f_->tools->setForeground(QColor(0, 0, 200));
    QVERIFY2(f_->committedOnce(base, "Edit Type Layer"), "one Edit Type Layer state");
    const QStringList kept({"one :24", "two:48", " six:24"});
    QCOMPARE(sizes(layerType(*f_)), kept);
    QCOMPARE(colors(layerType(*f_)), QStringList{kText + QStringLiteral(":#0000c8")});

    panel_->refresh();
    panel_->underlineForTest()->click();
    QCOMPARE(sizes(layerType(*f_)), kept);
    QVERIFY(layerType(*f_).character.underline);

    // The first run's own size, picked for the blank field, reaches them all.
    QCOMPARE(barSize()->currentText(), QString());
    typeInto(barSize(), QStringLiteral("24"));
    QCOMPARE(sizes(layerType(*f_)), QStringList{kText + QStringLiteral(":24")});
    QCOMPARE(barSize()->currentText(), QStringLiteral("24"));
}

void TypeCharacterRunsTest::mixedFieldsAreBlank()
{
    makeMixedLayer();
    panel_->refresh();
    QCOMPARE(panel_->sizeFieldForTest()->currentText(), QString());
    reopen();
    key(Qt::Key_A, Qt::ControlModifier);
    QCOMPARE(barSize()->currentText(), QString());
    QCOMPARE(panel_->sizeFieldForTest()->currentText(), QString());
    QCOMPARE(panel_->trackingFieldForTest()->currentText(), QStringLiteral("0"));
    QVERIFY(!bar(*f_)->get().colorMixed);
    // Leaving the blank fields changes nothing.
    emit barSize()->lineEdit()->editingFinished();
    emit panel_->sizeFieldForTest()->lineEdit()->editingFinished();
    selectMiddleWord();
    QCOMPARE(barSize()->currentText(), QStringLiteral("48"));
    QCOMPARE(panel_->sizeFieldForTest()->currentText(), QStringLiteral("48 px"));
    const int base = f_->view->history_index();
    commit();
    QVERIFY(f_->view->history_index() - base <= 1);
    QCOMPARE(sizes(layerType(*f_)), QStringList({"one :24", "two:48", " six:24"}));

    // A number typed into a blank numeric box counts even when it is the first
    // run's own value.
    pictura::NumericFieldConfig config;
    pictura::NumericField field(QStringLiteral("x"), config);
    QSignalSpy committed(&field, &pictura::NumericField::valueCommitted);
    field.setValue(40.0);
    field.setBlank(true);
    field.commitPendingEdit();
    QCOMPARE(committed.count(), 0);
    field.findChild<QLineEdit*>()->setText(QStringLiteral("40"));
    field.commitPendingEdit();
    QCOMPARE(committed.count(), 1);
}

void TypeCharacterRunsTest::runsFollowEdits()
{
    TypeStyle small{QStringLiteral("Liberation Sans"), pictura::type_api::defaultCharacterSetting()};
    small.character.size = 10.0;
    pictura::TypeTextEdit edit;
    edit.reset(kText, 0, pictura::TypeStyleRuns(small, int(kText.size())));
    const auto shape = [&edit]() {
        pictura::type_api::TypeSpec spec{};
        spec.text = edit.text();
        edit.styles().store(spec);
        return sizes(spec);
    };
    edit.selectWord(5);
    edit.editStyle([](TypeStyle& s) { s.character.size = 20.0; }, false);
    QCOMPARE(shape(), QStringList({"one :10", "two:20", " six:10"}));
    edit.moveTo(0, false);
    edit.insert(QStringLiteral("A"));
    edit.moveTo(6, false);
    edit.insert(QStringLiteral("\U0001F600"));
    edit.moveTo(int(edit.text().size()), false);
    edit.insert(QStringLiteral("\nB"));
    QCOMPARE(shape(), QStringList({"Aone :10", QStringLiteral("t\U0001F600wo:20"), " six\rB:10"}));
    QCOMPARE(edit.styles().length(), int(edit.text().size()));
    edit.moveTo(8, false);
    edit.backspace(); // the emoji's second half steps back over both
    edit.moveTo(4, false);
    edit.moveTo(6, true);
    edit.insert(QString());
    QCOMPARE(edit.styles().length(), int(edit.text().size()));
    // Replacing across runs takes the first style; an emptied text keeps one.
    edit.selectAll();
    edit.insert(QString());
    QCOMPARE(edit.styles().length(), 0);
    edit.insert(QStringLiteral("new"));
    QCOMPARE(shape(), QStringList{QStringLiteral("new:10")});
}

void TypeCharacterRunsTest::undoAndActionsKeepRuns()
{
    makeMixedLayer();
    const QStringList mixed({"one :24", "two:48", " six:24"});
    const QStringList plain{kText + QStringLiteral(":24")};
    const pictura::type_api::TypeSpec made = layerType(*f_);
    QCOMPARE(sizes(made), mixed);
    QVERIFY(f_->view->undo());
    QCOMPARE(sizes(layerType(*f_)), plain);
    QVERIFY(f_->view->redo());
    QCOMPARE(sizes(layerType(*f_)), mixed);
    QVERIFY(f_->view->undo());

    pictura::type_api::TypeSpec replayed{};
    QVERIFY(pictura::type_action::specFromParams(pictura::type_action::specParams(made), replayed));
    QVERIFY(pictura::type_api::updateLayer(*f_->view, typeLayer(*f_), replayed));
    QCOMPARE(sizes(layerType(*f_)), mixed);
}

void TypeCharacterRunsTest::verticalTypeKeepsOneStyle()
{
    window_->setActiveTool(pictura::ToolId::VerticalType);
    f_->drag({QPointF(200, 20)});
    QTest::keyClicks(f_->canvas, QStringLiteral("abc"));
    key(Qt::Key_Up, Qt::ShiftModifier);
    typeInto(barSize(), QStringLiteral("40"));
    commit();
    QCOMPARE(sizes(layerType(*f_)), QStringList{QStringLiteral("abc:40")});
}

void TypeCharacterRunsTest::fontStyleOfOneWordIsKept()
{
    makeLayer();
    reopen();
    selectMiddleWord();
    panel_->refresh();
    auto* style = panel_->findChild<QComboBox*>(QStringLiteral("characterStyle"));
    QVERIFY(style);
    const int bold = style->findText(QStringLiteral("Bold"), Qt::MatchFixedString);
    QVERIFY(bold >= 0);
    style->setCurrentIndex(bold);
    commit();
    QCOMPARE(fontStyles(layerType(*f_)), QStringList({"one :", "two:Bold", " six:"}));
}

void TypeCharacterRunsTest::fontStyleStaysWithinEachFamily()
{
    makeLayer();
    pictura::type_api::TypeSpec spec = layerType(*f_);
    const QStringList first = QFontDatabase::styles(spec.font);
    QString other;
    QString picked;
    for (const QString& family : QFontDatabase::families()) {
        const QStringList has = QFontDatabase::styles(family);
        const auto missing = std::find_if(first.begin(), first.end(),
                                          [&](const QString& s) { return !has.contains(s); });
        if (missing != first.end() && has.contains(QStringLiteral("Regular"))
            && QFontDatabase::isSmoothlyScalable(family)) {
            other = family;
            picked = *missing;
            break;
        }
    }
    if (picked.isEmpty()) {
        QSKIP("no installed family lacks one of the first family's styles");
    }
    pictura::TypeStyleRuns styles(spec);
    styles.edit(4, 7, [&](TypeStyle& s) {
        s.family = other;
        s.character.font_style = QStringLiteral("Regular");
    });
    styles.store(spec);
    QVERIFY(pictura::type_api::updateLayer(*f_->view, typeLayer(*f_), spec));

    panel_->refresh();
    auto* style = panel_->findChild<QComboBox*>(QStringLiteral("characterStyle"));
    QVERIFY(style);
    const int index = style->findText(picked);
    QVERIFY(index >= 0);
    style->setCurrentIndex(index);
    QCOMPARE(fontStyles(layerType(*f_)),
             QStringList({"one :" + picked, "two:Regular", " six:" + picked}));
}

void TypeCharacterRunsTest::swatchFillsEveryRun()
{
    makeMixedLayer();
    const int base = f_->view->history_index();
    pictura::apply_swatch_to_selected_layers(*f_->view, qRgb(200, 0, 0));
    QVERIFY2(f_->committedOnce(base, "Apply Swatch"), "one Apply Swatch state");
    QCOMPARE(colors(layerType(*f_)), QStringList{kText + QStringLiteral(":#c80000")});
    QCOMPARE(sizes(layerType(*f_)), QStringList({"one :24", "two:48", " six:24"}));
}

void TypeCharacterRunsTest::menuToggleTurnsOnForAll()
{
    makeLayer();
    pictura::type_api::TypeSpec spec = layerType(*f_);
    pictura::TypeStyleRuns styles(spec);
    styles.edit(0, 3, [](TypeStyle& s) { s.character.swash = true; });
    styles.store(spec);
    QVERIFY(pictura::type_api::updateLayer(*f_->view, typeLayer(*f_), spec));
    const auto swash = [this] {
        return runs(layerType(*f_), [](const TypeStyle& s) { return int(s.character.swash); });
    };
    QCOMPARE(swash(), QStringList({"one:1", " two six:0"}));
    QVERIFY(dispatch(*f_, QStringLiteral("type.openType.swash")));
    QCOMPARE(swash(), QStringList{kText + QStringLiteral(":1")});
    QVERIFY(dispatch(*f_, QStringLiteral("type.openType.swash")));
    QCOMPARE(swash(), QStringList{kText + QStringLiteral(":0")});
}

PICTURA_QT_TEST_MAIN(TypeCharacterRunsTest)
#include "tst_type_character_runs.moc"
