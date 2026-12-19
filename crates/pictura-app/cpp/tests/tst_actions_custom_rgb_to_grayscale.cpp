// Actions panel checks for the compiled-in Custom RGB to Grayscale default action.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtWidgets/QApplication>

#include "commands.h"
#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "api/paint_bridge.h"
#include "session.h"

#include "qt_test_support.h"

namespace {

QStringList paramNamesForStep(pictura::ActionsTreeModel* model, const QModelIndex& stepIndex)
{
    QStringList names;
    const QModelIndex firstColumn = stepIndex.siblingAtColumn(0);
    for (int row = 0; row < model->rowCount(firstColumn); ++row) {
        names << model->index(row, 2, firstColumn).data(Qt::DisplayRole).toString();
    }
    return names;
}

QStringList defaultActionNames(pictura::ActionsPanel* panel)
{
    QStringList actions;
    bool inDefaultSet = false;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindSet()) {
            inDefaultSet = row.name == QStringLiteral("Default Actions");
            continue;
        }
        if (inDefaultSet && row.kind == pictura::actionKindAction()) {
            actions << row.name;
        }
    }
    return actions;
}

} // namespace

class ActionsCustomRgbToGrayscaleTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void customRgbToGrayscaleDefaultActionExists();
    void oldPalettePicksUpCustomRgbToGrayscale();
    void customRgbToGrayscaleReplays();

private:
    void playAction(const QString& actionId);
    QString customRgbToGrayscaleActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsCustomRgbToGrayscaleTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsCustomRgbToGrayscaleTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
    if (window_->actionsPanel()) {
        window_->actionsPanel()->cancelPlaybackForTest();
    }
}

QString ActionsCustomRgbToGrayscaleTest::customRgbToGrayscaleActionId() const
{
    return window_->actionsPanel()->actionIdFor(
        QStringLiteral("Default Actions"), QStringLiteral("Custom RGB to Grayscale"));
}

void ActionsCustomRgbToGrayscaleTest::playAction(const QString& actionId)
{
    QVERIFY(!actionId.isEmpty());
    QVERIFY2(window_->actionsPanel()->playActionForTest(actionId),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    int guard = 0;
    while (window_->actionsPanel()->isPlaying() && guard++ < 100) {
        window_->actionsPanel()->advancePlaybackForTest();
    }
    QVERIFY2(!window_->actionsPanel()->isPlaying(), "playback should finish");
}

void ActionsCustomRgbToGrayscaleTest::customRgbToGrayscaleDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = customRgbToGrayscaleActionId();
    QVERIFY2(!actionId.isEmpty(),
             "the Default Actions set ships Custom RGB to Grayscale");

    const QStringList actions = defaultActionNames(panel);
    QCOMPARE(actions.value(0), QStringLiteral("Vignette (selection)"));
    QCOMPARE(actions.value(1), QStringLiteral("Frame Channel - 50 pixel"));
    QCOMPARE(actions.value(2), QStringLiteral("Wood Frame - 50 pixel"));
    QCOMPARE(actions.value(3), QStringLiteral("Cast Shadow (type)"));
    QCOMPARE(actions.value(4), QStringLiteral("Water Reflection (type)"));
    QCOMPARE(actions.value(5), QStringLiteral("Custom RGB to Grayscale"));
    QCOMPARE(actions.value(6), QStringLiteral("Molten Lead"));
    QCOMPARE(actions.value(7), QStringLiteral("Sepia Toning (layer)"));
    QCOMPARE(actions.value(8), QStringLiteral("Quadrant Colors"));
    QCOMPARE(actions.value(9), QStringLiteral("Save as Photoshop PDF"));
    QCOMPARE(actions.value(10), QStringLiteral("Gradient Map"));
    QCOMPARE(actions.value(11), QStringLiteral("Duplicate Layer"));

    pictura::ActionsTreeModel* model = panel->modelForTest();
    const QModelIndex actionIndex = model->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    QCOMPARE(model->rowCount(actionIndex), 3);
    QStringList stepNames;
    for (int row = 0; row < 3; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{QStringLiteral("Make snapshot"), QStringLiteral("Channel Mixer"),
                          QStringLiteral("Convert Mode")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             (QStringList{QStringLiteral("With Monochromatic"),
                          QStringLiteral("Output Black: is a mixture of"),
                          QStringLiteral("Red: 24"), QStringLiteral("Green: 68"),
                          QStringLiteral("Blue: 8")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(2)),
             QStringList{QStringLiteral("To: grayscale mode")});
}

void ActionsCustomRgbToGrayscaleTest::oldPalettePicksUpCustomRgbToGrayscale()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 5));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 7;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Custom RGB to Grayscale"))
                     .isEmpty(),
                 "an older persisted palette gains Custom RGB to Grayscale");
        const QStringList actions = defaultActionNames(panel);
        QCOMPARE(actions.value(0), QStringLiteral("Vignette (selection)"));
        QCOMPARE(actions.value(1), QStringLiteral("Frame Channel - 50 pixel"));
        QCOMPARE(actions.value(2), QStringLiteral("Wood Frame - 50 pixel"));
        QCOMPARE(actions.value(3), QStringLiteral("Cast Shadow (type)"));
        QCOMPARE(actions.value(4), QStringLiteral("Water Reflection (type)"));
        QCOMPARE(actions.value(5), QStringLiteral("Custom RGB to Grayscale"));
        QCOMPARE(actions.value(6), QStringLiteral("Molten Lead"));
        QCOMPARE(actions.value(7), QStringLiteral("Sepia Toning (layer)"));
        QCOMPARE(actions.value(8), QStringLiteral("Quadrant Colors"));
        QCOMPARE(actions.value(9), QStringLiteral("Save as Photoshop PDF"));
        QCOMPARE(actions.value(10), QStringLiteral("Gradient Map"));
        QCOMPARE(actions.value(11), QStringLiteral("Duplicate Layer"));
        panel->persistNowForTest();
        QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
    }

    auto reopened = pictura::test::makeMainWindow();
    QVERIFY(reopened != nullptr);
    pictura::ActionsPanel* panel = reopened->actionsPanel();
    QVERIFY(panel != nullptr);
    const QString actionId = panel->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Custom RGB to Grayscale"));
    QVERIFY2(!actionId.isEmpty(),
             "the persisted palette keeps Custom RGB to Grayscale");
    QString channelMixerCommand;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId
            && row.name == QStringLiteral("Channel Mixer")) {
            channelMixerCommand = row.commandId;
        }
    }
    QCOMPARE(channelMixerCommand, QStringLiteral("image.adjustments.channel.mixer"));
}

void ActionsCustomRgbToGrayscaleTest::customRgbToGrayscaleReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("CustomRgbToGrayscaleReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff804020u, -1, QStringLiteral("normal"), 100, false));

    const int historyBefore = view->history_count();
    playAction(customRgbToGrayscaleActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QStringList history;
    for (int i = historyBefore; i < view->history_count(); ++i) {
        history << view->history_label(i);
    }
    QVERIFY2(history.contains(QStringLiteral("Channel Mixer")), "Channel Mixer replays");
    QVERIFY2(history.contains(QStringLiteral("Convert Mode")), "Convert Mode replays");
    QCOMPARE(pictura::document_api::documentMode(*view), QStringLiteral("grayscale"));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    // 24% red + 68% green + 8% blue over 0x80/0x40/0x20 rounds to 77; the
    // working Gray Gamma 2.2 conversion of that neutral lands on 78.
    QCOMPARE(r, 78);
    QCOMPARE(g, 78);
    QCOMPARE(b, 78);
}

PICTURA_QT_TEST_MAIN(ActionsCustomRgbToGrayscaleTest)
#include "tst_actions_custom_rgb_to_grayscale.moc"
