#include <QtTest/QtTest>
#include <QtCore/QJsonArray>
#include <QtCore/QTimer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>

#include "api/document_bridge.h"
#include "commands.h"
#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "qt_test_support.h"

class ConditionalModeChangeTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void recordSettings();
    void matchingPlaybackConverts();
    void unavailableConversion();
    void sameMode();
    void noDocument();
    void refreshedFacts();
    void existingConditionalUsesActualMode();
    void specialModeDispatch();
    void indexedPreservesTransparency();
    void outsideRecording();
private:
    QString record(const QStringList& source, const QString& target, bool firstGray = false);
    bool play(const QString& action);
    pictura::test::ScopedStateHome home_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::ActionsPanel* panel_ = nullptr;
    int serial_ = 0;
};

void ConditionalModeChangeTest::init()
{
    QVERIFY(home_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    panel_ = window_->actionsPanel();
    QVERIFY(panel_);
    panel_->setPersistEnabledForTest(false);
}

QString ConditionalModeChangeTest::record(const QStringList& source, const QString& target,
                                           bool firstGray)
{
    auto* engine = panel_->engineForTest();
    const QString set = engine->createSet(QStringLiteral("Conditional %1").arg(++serial_));
    const QString action = engine->createAction(set, QStringLiteral("Convert"), 0, false, false, 0);
    if (!engine->startRecording(action, -1)) {
        return {};
    }
    if (firstGray) {
        engine->recordCommand(QStringLiteral("image.mode.grayscale"), {});
    }
    QJsonArray modes;
    for (const auto& mode : source) {
        modes.append(mode);
    }
    engine->recordCommand(QStringLiteral("file.automate.conditional.mode.change"),
                          {{QStringLiteral("source_modes"), modes},
                           {QStringLiteral("target_mode"), target}});
    engine->stopRecording();
    panel_->refresh();
    return action;
}

bool ConditionalModeChangeTest::play(const QString& action)
{
    if (!panel_->playActionForTest(action)) {
        return false;
    }
    while (panel_->isPlaying()) {
        panel_->advancePlaybackForTest();
    }
    return panel_->lastErrorForTest().isEmpty();
}

void ConditionalModeChangeTest::recordSettings()
{
    auto* engine = panel_->engineForTest();
    const QString set = engine->createSet(QStringLiteral("Dialog"));
    const QString action = engine->createAction(set, QStringLiteral("Convert"), 0, false, false, 0);
    QVERIFY(engine->startRecording(action, -1));
    window_->registry()->refresh();
    QTimer::singleShot(0, window_.get(), [this] {
        auto* dialog = window_->findChild<QDialog*>(QStringLiteral("conditionalModeDialog"));
        QVERIFY(dialog);
        auto* rgb = dialog->findChild<QCheckBox*>(QStringLiteral("conditionalSource_rgb"));
        auto* target = dialog->findChild<QComboBox*>(QStringLiteral("conditionalTarget"));
        QVERIFY(rgb);
        QVERIFY(target);
        rgb->setChecked(false);
        target->setCurrentIndex(target->findData(QStringLiteral("grayscale")));
        dialog->accept();
    });
    QVERIFY(window_->registry()->dispatch(QStringLiteral("file.automate.conditional.mode.change")));
    engine->stopRecording();
    panel_->refresh();
    const auto steps = panel_->modelForTest()->stepIdsForAction(action);
    QCOMPARE(steps.size(), 1);
    const auto row = panel_->modelForTest()->rowForId(steps.first());
    QCOMPARE(row.params.value(QStringLiteral("target_mode")).toString(), QStringLiteral("grayscale"));
    const auto selected = row.params.value(QStringLiteral("source_modes")).toArray();
    QVERIFY(!selected.contains(QStringLiteral("rgb")));
    QVERIFY(selected.contains(QStringLiteral("lab")));
}

void ConditionalModeChangeTest::matchingPlaybackConverts()
{
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    const QString action = record({QStringLiteral("rgb")}, QStringLiteral("grayscale"));
    QVERIFY(play(action));
    QCOMPARE(pictura::image_mode(*window_->activeView()), QStringLiteral("grayscale"));
}

void ConditionalModeChangeTest::unavailableConversion()
{
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    const QString action = record({QStringLiteral("rgb")}, QStringLiteral("bitmap"));
    QVERIFY(!play(action));
    QCOMPARE(pictura::image_mode(*window_->activeView()), QStringLiteral("rgb"));
}

void ConditionalModeChangeTest::sameMode()
{
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    const int history = view->history_count();
    QVERIFY(play(record({QStringLiteral("rgb")}, QStringLiteral("rgb"))));
    QCOMPARE(view->history_count(), history);
}

void ConditionalModeChangeTest::noDocument()
{
    QVERIFY(!play(record({QStringLiteral("rgb")}, QStringLiteral("grayscale"))));
    QVERIFY(!panel_->lastErrorForTest().isEmpty());
}

void ConditionalModeChangeTest::refreshedFacts()
{
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    QVERIFY(play(record({QStringLiteral("grayscale")}, QStringLiteral("rgb"), true)));
    QCOMPARE(pictura::image_mode(*window_->activeView()), QStringLiteral("rgb"));
}

void ConditionalModeChangeTest::existingConditionalUsesActualMode()
{
    auto* engine = panel_->engineForTest();
    const QString set = engine->createSet(QStringLiteral("Existing condition"));
    const QString yes = engine->createAction(set, QStringLiteral("Then"), 0, false, false, 0);
    const QString no = engine->createAction(set, QStringLiteral("Else"), 0, false, false, 0);
    QVERIFY(engine->startRecording(yes, -1));
    engine->recordCommand(QStringLiteral("edit.copy"), {});
    engine->stopRecording();
    QVERIFY(engine->startRecording(no, -1));
    engine->recordCommand(QStringLiteral("edit.cut"), {});
    engine->stopRecording();
    const QString caller = engine->createAction(set, QStringLiteral("Choose"), 0, false, false, 0);
    QString error;
    QVERIFY(engine->createConditionalStep(caller, QStringLiteral("mode:rgb"), yes, no, &error));
    panel_->refresh();
    QString seen;
    panel_->setStepExecutorForTest([this, &seen](const pictura::ActionNodeRow& step, QJsonObject* params, bool) {
        if (step.commandId.startsWith(QLatin1String("image.mode."))) {
            pictura::CommandParams command{*params};
            return window_->registry()->executeRecorded(step.commandId, command, pictura::CommandMode::Replay);
        }
        seen = step.commandId;
        return true;
    });
    for (const QString& mode : {QStringLiteral("rgb"), QStringLiteral("cmyk"), QStringLiteral("indexed")}) {
        QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
        if (mode == QLatin1String("cmyk")) {
            QVERIFY(pictura::convert_image_mode(*window_->activeView(), mode));
        } else if (mode == QLatin1String("indexed")) {
            QVERIFY(window_->registry()->executeRecorded(QStringLiteral("image.mode.indexed.color"), pictura::CommandParams{}, pictura::CommandMode::Replay));
        }
        seen.clear();
        QVERIFY(play(caller));
        QCOMPARE(seen, mode == QLatin1String("rgb") ? QStringLiteral("edit.copy") : QStringLiteral("edit.cut"));
    }
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    const QString changed = engine->createAction(set, QStringLiteral("Convert then choose"), 0, false, false, 0);
    QVERIFY(engine->startRecording(changed, -1));
    engine->recordCommand(QStringLiteral("image.mode.grayscale"), {});
    engine->stopRecording();
    panel_->refresh();
    const auto steps = panel_->modelForTest()->stepIdsForAction(changed);
    QVERIFY(!steps.isEmpty());
    QVERIFY(engine->createConditionalStep(steps.first(), QStringLiteral("mode:grayscale"), yes, no, &error));
    panel_->refresh();
    seen.clear();
    QVERIFY(play(changed));
    QCOMPARE(seen, QStringLiteral("edit.copy"));
}

void ConditionalModeChangeTest::specialModeDispatch()
{
    for (const QString& target : {QStringLiteral("indexed"), QStringLiteral("multichannel")}) {
        QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("white")));
        QVERIFY(play(record({QStringLiteral("rgb")}, target)));
        QCOMPARE(pictura::image_mode(*window_->activeView()), target);
    }
    QVERIFY(window_->newDocument(QStringLiteral("Source"), 16, 12, QStringLiteral("grayscale"), 8, QStringLiteral("white")));
    QVERIFY(play(record({QStringLiteral("grayscale")}, QStringLiteral("bitmap"))));
    QCOMPARE(pictura::image_mode(*window_->activeView()), QStringLiteral("bitmap"));
}

void ConditionalModeChangeTest::indexedPreservesTransparency()
{
    QVERIFY(window_->newDocument(QStringLiteral("Transparent"), 16, 12, QStringLiteral("rgb"), 8, QStringLiteral("transparent")));
    auto* view = window_->activeView();
    QCOMPARE(qAlpha(view->composite_argb(0, 0)), 0);
    QVERIFY(play(record({QStringLiteral("rgb")}, QStringLiteral("indexed"))));
    QCOMPARE(pictura::image_mode(*view), QStringLiteral("indexed"));
    QCOMPARE(qAlpha(view->composite_argb(0, 0)), 0);
}

void ConditionalModeChangeTest::outsideRecording()
{
    window_->registry()->refresh();
    auto* action = window_->registry()->action(QStringLiteral("file.automate.conditional.mode.change"));
    QVERIFY(action);
    QVERIFY(!action->isEnabled());
}

PICTURA_QT_TEST_MAIN(ConditionalModeChangeTest)
#include "tst_conditional_mode_change.moc"
