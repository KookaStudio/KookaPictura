// Actions panel checks for the compiled-in Molten Lead default action.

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

class ActionsMoltenLeadTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void moltenLeadDefaultActionExists();
    void oldPalettePicksUpMoltenLead();
    void moltenLeadReplays();
    void levelsReplayAppliesInputs();
    void curvesReplayAppliesPoints();

private:
    void playAction(const QString& actionId);
    QString moltenLeadActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsMoltenLeadTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsMoltenLeadTest::cleanup()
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

QString ActionsMoltenLeadTest::moltenLeadActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Molten Lead"));
}

void ActionsMoltenLeadTest::playAction(const QString& actionId)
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

void ActionsMoltenLeadTest::moltenLeadDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = moltenLeadActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Molten Lead");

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
    QCOMPARE(model->rowCount(actionIndex), 12);
    QStringList stepNames;
    for (int row = 0; row < 12; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{QStringLiteral("Make snapshot"), QStringLiteral("Convert Mode"),
                          QStringLiteral("Reset Swatches"), QStringLiteral("Make layer"),
                          QStringLiteral("Fill"), QStringLiteral("Clouds"),
                          QStringLiteral("Find Edges"), QStringLiteral("Levels"),
                          QStringLiteral("Curves"), QStringLiteral("Invert"),
                          QStringLiteral("Plaster"), QStringLiteral("Unsharp Mask")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             QStringList{QStringLiteral("To: RGB color mode")});
    QVERIFY(paramNamesForStep(model, stepIndex(2)).isEmpty());
    QVERIFY(paramNamesForStep(model, stepIndex(3)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(4)),
             (QStringList{QStringLiteral("Using: gray"), QStringLiteral("Opacity: 100%"),
                          QStringLiteral("Mode: normal")}));
    QVERIFY(paramNamesForStep(model, stepIndex(5)).isEmpty());
    QVERIFY(paramNamesForStep(model, stepIndex(6)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(7)),
             (QStringList{QStringLiteral("Adjustment: levels adjustment list"),
                          QStringLiteral("levels adjustment"),
                          QStringLiteral("Channel: composite channel"),
                          QStringLiteral("Input: 223, 255")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(8)),
             (QStringList{QStringLiteral("Adjustment: curves adjustment list"),
                          QStringLiteral("curves adjustment"),
                          QStringLiteral("Channel: composite channel"),
                          QStringLiteral("Curve: point list"),
                          QStringLiteral("point: 0, 0"),
                          QStringLiteral("point: 173, 233"),
                          QStringLiteral("point: 255, 255")}));
    QVERIFY(paramNamesForStep(model, stepIndex(9)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(10)),
             (QStringList{QStringLiteral("Image Balance: 8"),
                          QStringLiteral("Smoothness: 8"),
                          QStringLiteral("Light Direction: Left")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(11)),
             (QStringList{QStringLiteral("Radius: 1"), QStringLiteral("Amount: 450"),
                          QStringLiteral("Threshold: 21")}));
}

void ActionsMoltenLeadTest::oldPalettePicksUpMoltenLead()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 6));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 8;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Molten Lead"))
                     .isEmpty(),
                 "an older persisted palette gains Molten Lead");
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
                                                QStringLiteral("Molten Lead"));
    QVERIFY2(!actionId.isEmpty(), "the persisted palette keeps Molten Lead");
    QString levelsCommand;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId
            && row.name == QStringLiteral("Levels")) {
            levelsCommand = row.commandId;
        }
    }
    QCOMPARE(levelsCommand, QStringLiteral("image.adjustments.levels"));
}

void ActionsMoltenLeadTest::moltenLeadReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("MoltenLeadReplay"), 64, 64,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    const int layersBefore = view->layer_count();
    const int historyBefore = view->history_count();

    playAction(moltenLeadActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QStringList history;
    for (int i = historyBefore; i < view->history_count(); ++i) {
        history << view->history_label(i);
    }
    QVERIFY2(history.contains(QStringLiteral("Levels")), "Levels replays");
    QVERIFY2(history.contains(QStringLiteral("Curves")), "Curves replays");
    QVERIFY2(history.contains(QStringLiteral("Invert")), "Invert replays");
    QVERIFY2(history.count(QStringLiteral("Filter")) >= 4,
             "Clouds, Find Edges, Plaster, and Unsharp Mask replay");
    QCOMPARE(view->layer_count(), layersBefore + 1);
}

void ActionsMoltenLeadTest::levelsReplayAppliesInputs()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("LevelsReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff808080u, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("adjustmentList"),
                         QStringLiteral("levels adjustment list"));
    params.values.insert(QStringLiteral("adjustmentItem"), QStringLiteral("levels adjustment"));
    params.values.insert(QStringLiteral("channel"), QStringLiteral("composite"));
    params.values.insert(QStringLiteral("inputBlack"), 223);
    params.values.insert(QStringLiteral("inputWhite"), 255);
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("image.adjustments.levels"), params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t after = view->sample_argb(16, 16);
    QCOMPARE(int((after >> 16) & 0xff), 0);
    QCOMPARE(int((after >> 8) & 0xff), 0);
    QCOMPARE(int(after & 0xff), 0);
}

void ActionsMoltenLeadTest::curvesReplayAppliesPoints()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("CurvesReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff808080u, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("adjustmentList"),
                         QStringLiteral("curves adjustment list"));
    params.values.insert(QStringLiteral("adjustmentItem"), QStringLiteral("curves adjustment"));
    params.values.insert(QStringLiteral("channel"), QStringLiteral("composite"));
    params.values.insert(QStringLiteral("points"), QStringLiteral("0,0 173,233 255,255"));
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("image.adjustments.curves"), params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t after = view->sample_argb(16, 16);
    const int r = int((after >> 16) & 0xff);
    const int g = int((after >> 8) & 0xff);
    const int b = int(after & 0xff);
    QCOMPARE(r, g);
    QCOMPARE(g, b);
    QVERIFY2(r > 150 && r < 200,
             qPrintable(QStringLiteral("the composite curve brightens 128 to about 172 (got %1)")
                            .arg(r)));
}

PICTURA_QT_TEST_MAIN(ActionsMoltenLeadTest)
#include "tst_actions_molten_lead.moc"
