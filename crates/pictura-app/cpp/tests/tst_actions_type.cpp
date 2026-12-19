// Actions recording/playback for type layer creation, type edits, Type-menu
// commands, Dynamic Text, Warp Text, Find And Replace Text, and type styles.

#include <QtTest/QtTest>

#include "api/layers_api.h"
#include "api/transform_api.h"
#include "api/type_api.h"
#include "command_ids.h"
#include "commands.h"
#include "find_replace_dialog.h"
#include "options_bar.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "panels/character_panel.h"
#include "panels/character_styles_panel.h"
#include "panels/properties_panel.h"
#include "paragraph_style_dialog.h"
#include "selftest_paint_fixture.h"
#include "tool_options.h"
#include "tools.h"
#include "type_action_record.h"
#include "type_fonts.h"
#include "warp_text_dialog.h"

#include <QtCore/QByteArray>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>

#include "qt_test_support.h"

namespace {

using paint_fixture::Fixture;

QImage seed()
{
    QImage image(360, 240, QImage::Format_RGB32);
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

QString addType(Fixture& f, const QString& text, double size = 40.0)
{
    pictura::TypeSetting setting{};
    setting.x = 30.0;
    setting.y = 120.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = size;
    const QString path = pictura::type_api::commitLayer(
        *f.view, {text, QStringLiteral("Liberation Sans"), setting, character,
                  pictura::type_api::defaultParagraphSetting()});
    f.frame.selectLayerPath(path);
    f.frame.refresh();
    return path;
}

struct PlaceholderOff {
    pictura::ToolController* tools;
    explicit PlaceholderOff(pictura::ToolController* t)
        : tools(t)
    {
        tools->setTypePlaceholderText(false);
    }
    ~PlaceholderOff() { tools->setTypePlaceholderText(true); }
};

QList<pictura::ActionNodeRow> stepsForAction(pictura::ActionsPanel* panel, const QString& actionId)
{
    QList<pictura::ActionNodeRow> steps;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            steps << row;
        }
    }
    return steps;
}

pictura::WarpTextDialog* openWarpDialog(pictura::PicturaMainWindow& frame)
{
    const QString id = QString::fromLatin1(pictura::command_ids::TypeWarpText);
    frame.registry()->refresh();
    QAction* action = frame.registry()->action(id);
    if (!action || !action->isEnabled() || !frame.registry()->dispatch(id)) {
        return nullptr;
    }
    return frame.findChild<pictura::WarpTextDialog*>(QStringLiteral("warpTextDialog"));
}

void finishWarpDialog(pictura::WarpTextDialog* dialog, bool accept)
{
    if (accept) {
        dialog->accept();
    } else {
        dialog->reject();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

pictura::FindReplaceDialog* openFindReplace(pictura::PicturaMainWindow& frame)
{
    const QString id = QString::fromLatin1(pictura::command_ids::EditFindAndReplaceText);
    frame.registry()->refresh();
    QAction* action = frame.registry()->action(id);
    if (!action || !action->isEnabled() || !frame.registry()->dispatch(id)) {
        return nullptr;
    }
    QCoreApplication::processEvents();
    return frame.findChild<pictura::FindReplaceDialog*>(QStringLiteral("findReplaceDialog"));
}

void closeFindReplace(pictura::FindReplaceDialog* dialog)
{
    dialog->reject();
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    QCoreApplication::processEvents();
}

} // namespace

class ActionsTypeTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void newTypeLayerRecordsAndReplays();
    void typeMaskRecordsAndReplays();
    void typeToolEditRecordsAndReplays();
    void characterPanelEditRecordsAndReplays();
    void typeMenuRecordsAndReplays();
    void dynamicTextRecordsAndReplays();
    void warpTextRecordsAndReplays();
    void findReplaceRecordsAndReplays();
    void styleOperationsRecordAndReplay();
    void truncatedDefaultsLeaveOutputsAlone();

private:
    QString startRecordingAction(const QString& setName, const QString& actionName);
    void stopRecording();
    void playAction(const QString& actionId);
    QString setIdFor(const QString& name) const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsTypeTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    window_->actionsPanel()->refresh();
}

void ActionsTypeTest::cleanup()
{
    for (auto* dialog : window_->findChildren<pictura::WarpTextDialog*>()) {
        finishWarpDialog(dialog, false);
    }
    for (auto* dialog : window_->findChildren<pictura::FindReplaceDialog*>()) {
        closeFindReplace(dialog);
    }
    for (auto* dialog : window_->findChildren<pictura::ParagraphStyleDialog*>()) {
        dialog->reject();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    if (window_->actionsPanel()) {
        window_->actionsPanel()->cancelPlaybackForTest();
    }
    window_->setActiveTool(pictura::ToolId::Move);
}

QString ActionsTypeTest::setIdFor(const QString& name) const
{
    for (const pictura::ActionNodeRow& row : window_->actionsPanel()->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindSet() && row.name == name) {
            return row.id;
        }
    }
    return {};
}

QString ActionsTypeTest::startRecordingAction(const QString& setName, const QString& actionName)
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    if (setIdFor(setName).isEmpty() && !panel->createSetForTest(setName)) {
        return {};
    }
    const QString setId = setIdFor(setName);
    if (setId.isEmpty()
        || !panel->createActionForTest(actionName, setId, 0, false, false, 0, true)
        || !panel->engineForTest()->isRecording()) {
        return {};
    }
    return panel->actionIdFor(setName, actionName);
}

void ActionsTypeTest::stopRecording()
{
    QCoreApplication::processEvents();
    window_->actionsPanel()->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!window_->actionsPanel()->engineForTest()->isRecording());
}

void ActionsTypeTest::playAction(const QString& actionId)
{
    QVERIFY(!actionId.isEmpty());
    QVERIFY2(window_->actionsPanel()->playActionForTest(actionId),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    int guard = 0;
    while (window_->actionsPanel()->isPlaying() && guard++ < 100) {
        window_->actionsPanel()->advancePlaybackForTest();
    }
    QVERIFY2(!window_->actionsPanel()->isPlaying(), "playback should finish");
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
}

void ActionsTypeTest::truncatedDefaultsLeaveOutputsAlone()
{
    pictura::type_api::TypeSpec spec{};
    spec.font = QStringLiteral("Liberation Sans");
    spec.character = pictura::type_api::defaultCharacterSetting();
    spec.paragraph = pictura::type_api::defaultParagraphSetting();
    QByteArray bytes =
        QByteArray::fromBase64(pictura::type_action::encodeDefaults(spec).toLatin1());
    QVERIFY(bytes.size() > 8);
    bytes.chop(8);
    const QString truncated = QString::fromLatin1(bytes.toBase64());

    QString font = QStringLiteral("Keep Font");
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 123.0;
    character.color = 0xff112233u;
    pictura::ParagraphSetting paragraph = pictura::type_api::defaultParagraphSetting();
    paragraph.justify = 2;
    QVERIFY(!pictura::type_action::decodeDefaults(truncated, font, character, paragraph));
    QCOMPARE(font, QStringLiteral("Keep Font"));
    QCOMPARE(character.size, 123.0);
    QCOMPARE(character.color, 0xff112233u);
    QCOMPARE(paragraph.justify, 2);
}

void ActionsTypeTest::newTypeLayerRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    pictura::type_api::TypeSpec recorded;
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_new"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::HorizontalType);
        frame.refresh();
        const PlaceholderOff empty(f.tools);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("New Type Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(30, 120)});
        QVERIFY(f.tools->textSession() && f.tools->textSession()->textActive());
        QTest::keyClicks(f.canvas, QStringLiteral("Hello"));
        QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(f.view->layer_count() == 2);
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId, QStringLiteral("type.new.layer"));
    QCOMPARE(steps.first().params.value(QStringLiteral("text")).toString(),
             QStringLiteral("Hello"));
    QVERIFY(pictura::type_action::specFromParams(steps.first().params, recorded));
    QCOMPARE(recorded.text, QStringLiteral("Hello"));

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_new_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->layer_count(), 2);
        const QString path = typeLayer(f);
        QVERIFY(!path.isEmpty());
        const pictura::type_api::LayerType layer = pictura::type_api::readLayer(*f.view, path);
        QCOMPARE(layer.spec.text, QStringLiteral("Hello"));
        QCOMPARE(layer.spec.font, recorded.font);
        QCOMPARE(layer.spec.setting.x, recorded.setting.x);
        QCOMPARE(layer.spec.setting.y, recorded.setting.y);
        QCOMPARE(layer.spec.character.size, recorded.character.size);
    }
}

void ActionsTypeTest::typeMaskRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_mask"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::HorizontalTypeMask);
        frame.refresh();
        const PlaceholderOff empty(f.tools);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Type Mask Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(30, 120)});
        QTest::keyClicks(f.canvas, QStringLiteral("MASK"));
        QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
        QVERIFY(f.view->has_selection());
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId, QStringLiteral("type.new.mask"));
    QCOMPARE(steps.first().params.value(QStringLiteral("text")).toString(),
             QStringLiteral("MASK"));
    QCOMPARE(steps.first().params.value(QStringLiteral("mode")).toString(),
             QStringLiteral("new"));

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_mask_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QVERIFY(f.view->has_selection());
        QVERIFY(f.view->selection_count() > 50);
        QCOMPARE(f.view->selection_coverage(5, 5), 0);
    }
}

void ActionsTypeTest::typeToolEditRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_edit"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Session"));
        QVERIFY(!path.isEmpty());
        const QStringList rect
            = pictura::transform_api::layerRect(*f.view, path).toString().split(QLatin1Char(' '));
        QCOMPARE(rect.size(), 4);
        window_->setActiveTool(pictura::ToolId::HorizontalType);
        frame.refresh();
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Edit Type Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF((rect[0].toDouble() + rect[2].toDouble()) / 2.0,
                        (rect[1].toDouble() + rect[3].toDouble()) / 2.0)});
        QVERIFY(f.tools->textSession() && f.tools->textSession()->textActive());
        QTest::keyClick(f.canvas, Qt::Key_End);
        QTest::keyClicks(f.canvas, QStringLiteral("!"));
        QTest::keyClick(f.canvas, Qt::Key_Return, Qt::ControlModifier);
        QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.text,
                 QStringLiteral("Session!"));
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId, QStringLiteral("type.edit.layer"));
    QCOMPARE(steps.first().params.value(QStringLiteral("text")).toString(),
             QStringLiteral("Session!"));

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_edit_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Session"));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.text,
                 QStringLiteral("Session!"));
    }
}

void ActionsTypeTest::characterPanelEditRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* character = frame.findChild<pictura::CharacterPanel*>();
    QVERIFY(character != nullptr);
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_char_panel"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Panel"), 30.0);
        character->setView(f.view);
        character->refresh();
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Character Panel Action"));
        QVERIFY(!actionId.isEmpty());
        QComboBox* size = character->sizeFieldForTest();
        size->setEditText(QStringLiteral("48"));
        emit size->lineEdit()->editingFinished();
        QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.character.size, 48.0);
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId, QStringLiteral("type.edit.layer"));

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_char_panel_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Panel"), 30.0);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.character.size, 48.0);
    }
}

void ActionsTypeTest::typeMenuRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    const QString convert = pictura::commandIdForPath(
        {QStringLiteral("Type"), QStringLiteral("Convert To Paragraph Text")});
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_menu"));
        QVERIFY2(f.ok(), "fixture");
        addType(f, QStringLiteral("Point"));
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Type Menu Action"));
        QVERIFY(!actionId.isEmpty());
        frame.registry()->refresh();
        QVERIFY(frame.registry()->dispatch(convert));
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId, convert);

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_menu_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Point"));
        QVERIFY(!pictura::type_api::isParagraph(*f.view, path));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QVERIFY(pictura::type_api::isParagraph(*f.view, path));
    }
}

void ActionsTypeTest::dynamicTextRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_dynamic"));
        QVERIFY2(f.ok(), "fixture");
        addType(f, QStringLiteral("Dynamic"));
        window_->setActiveTool(pictura::ToolId::HorizontalType);
        frame.refresh();
        auto* bar = frame.findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
        QVERIFY(bar != nullptr);
        QWidget* page = bar->pageForTest(pictura::ToolId::HorizontalType);
        auto* button = page ? page->findChild<QToolButton*>(QStringLiteral("optionsDynamicText"))
                            : nullptr;
        QVERIFY(button != nullptr && button->menu() != nullptr);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Dynamic Text Action"));
        QVERIFY(!actionId.isEmpty());
        QAction* circle = button->menu()->actions().value(1);
        QVERIFY(circle != nullptr && circle->isEnabled());
        circle->trigger();
        QCoreApplication::processEvents();
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId, QStringLiteral("type.dynamic"));
    QCOMPARE(steps.first().params.value(QStringLiteral("shape")).toInt(), 1);

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_dynamic_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Dynamic"));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(int(pictura::type_api::layerDynamic(*f.view, path).shape), 1);
    }
}

void ActionsTypeTest::warpTextRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_warp"));
        QVERIFY2(f.ok(), "fixture");
        addType(f, QStringLiteral("Warp me"));
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Warp Text Action"));
        QVERIFY(!actionId.isEmpty());
        pictura::WarpTextDialog* dialog = openWarpDialog(frame);
        QVERIFY(dialog != nullptr);
        auto* style = dialog->findChild<QComboBox*>(QStringLiteral("warpTextStyle"));
        QVERIFY(style != nullptr);
        style->setCurrentIndex(style->findData(QStringLiteral("arc")));
        finishWarpDialog(dialog, true);
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId,
             QString::fromLatin1(pictura::command_ids::TypeWarpText));
    QCOMPARE(steps.first().params.value(QStringLiteral("style")).toString(),
             QStringLiteral("arc"));
    QCOMPARE(steps.first().params.value(QStringLiteral("bend")).toDouble(), 50.0);

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_warp_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Warp me"));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        const pictura::type_api::WarpSetting warp = pictura::type_api::layerWarp(*f.view, path);
        QCOMPARE(warp.style, QStringLiteral("arc"));
        QCOMPARE(warp.bend, 50.0);
    }
}

void ActionsTypeTest::findReplaceRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_find_replace"));
        QVERIFY2(f.ok(), "fixture");
        addType(f, QStringLiteral("Hello World"));
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Find Replace Action"));
        QVERIFY(!actionId.isEmpty());
        pictura::FindReplaceDialog* dialog = openFindReplace(frame);
        QVERIFY(dialog != nullptr);
        dialog->findChild<QLineEdit*>(QStringLiteral("findReplaceFind"))
            ->setText(QStringLiteral("World"));
        dialog->findChild<QLineEdit*>(QStringLiteral("findReplaceReplace"))
            ->setText(QStringLiteral("Type"));
        QPushButton* replaceAll
            = dialog->findChild<QPushButton*>(QStringLiteral("findReplaceReplaceAll"));
        QVERIFY(replaceAll != nullptr && replaceAll->isEnabled());
        replaceAll->click();
        QCoreApplication::processEvents();
        closeFindReplace(dialog);
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QCOMPARE(steps.size(), 1);
    QCOMPARE(steps.first().commandId,
             QString::fromLatin1(pictura::command_ids::EditFindAndReplaceText));
    QCOMPARE(steps.first().params.value(QStringLiteral("find")).toString(),
             QStringLiteral("World"));
    QCOMPARE(steps.first().params.value(QStringLiteral("replace")).toString(),
             QStringLiteral("Type"));

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_find_replace_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Hello World"));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.text,
                 QStringLiteral("Hello Type"));
    }
}

void ActionsTypeTest::styleOperationsRecordAndReplay()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* styles = frame.findChild<pictura::CharacterStylesPanel*>();
    QVERIFY(styles != nullptr);
    QString actionId;
    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_styles"));
        QVERIFY2(f.ok(), "fixture");
        addType(f, QStringLiteral("Styled"), 30.0);
        styles->setView(f.view);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Type Styles Action"));
        QVERIFY(!actionId.isEmpty());

        QTimer::singleShot(0, [&frame] {
            auto* dialog = frame.findChild<pictura::ParagraphStyleDialog*>();
            if (!dialog) {
                return;
            }
            dialog->findChild<QLineEdit*>(QStringLiteral("paragraphStyleName"))
                ->setText(QStringLiteral("Recorded Style"));
            dialog->findChild<QDoubleSpinBox*>(QStringLiteral("paragraphStyleSize"))
                ->setValue(48.0);
            dialog->accept();
        });
        QVERIFY(styles->createStyle());
        styles->applyRowForTest(0);

        QTimer::singleShot(0, [&frame] {
            auto* dialog = frame.findChild<pictura::ParagraphStyleDialog*>();
            if (!dialog) {
                return;
            }
            dialog->findChild<QDoubleSpinBox*>(QStringLiteral("paragraphStyleSize"))
                ->setValue(55.0);
            dialog->accept();
        });
        QVERIFY(styles->editStyle(0));
        styles->listForTest()->setCurrentRow(0);
        QVERIFY(styles->deleteSelectedStyle());
        stopRecording();
    }
    const QList<pictura::ActionNodeRow> steps = stepsForAction(panel, actionId);
    QStringList commands;
    for (const pictura::ActionNodeRow& row : steps) {
        commands << row.commandId;
    }
    QCOMPARE(commands,
             (QStringList{QStringLiteral("type.create.character.style"),
                          QStringLiteral("type.apply.style"),
                          QStringLiteral("type.edit.character.style"),
                          QStringLiteral("type.delete.character.style")}));

    {
        Fixture f(frame, seed(), QStringLiteral("actions_type_styles_replay"));
        QVERIFY2(f.ok(), "fixture");
        const QString path = addType(f, QStringLiteral("Styled"), 30.0);
        styles->setView(f.view);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(pictura::type_api::readLayer(*f.view, path).spec.character.size, 55.0);
        QVERIFY(pictura::type_api::characterStyles(*f.view).isEmpty());
    }
}

PICTURA_QT_TEST_MAIN(ActionsTypeTest)
#include "tst_actions_type.moc"
