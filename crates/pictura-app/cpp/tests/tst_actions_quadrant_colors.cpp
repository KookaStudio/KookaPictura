// Actions panel checks for the compiled-in Quadrant Colors default action.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtWidgets/QApplication>

#include "commands.h"
#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "api/engine_bridge.h"
#include "api/paint_bridge.h"
#include "api/selection_api.h"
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

class ActionsQuadrantColorsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void quadrantColorsDefaultActionExists();
    void oldPalettePicksUpQuadrantColors();
    void quadrantColorsReplays();
    void levelsGammaReplayApplies();
    void curvesReplayAppliesPoints();
    void rectangleSelectionReplaySelectsQuadrant();
    void colorBalanceReplayAppliesMidtones();

private:
    void playAction(const QString& actionId);
    QString quadrantColorsActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsQuadrantColorsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsQuadrantColorsTest::cleanup()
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

QString ActionsQuadrantColorsTest::quadrantColorsActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Quadrant Colors"));
}

void ActionsQuadrantColorsTest::playAction(const QString& actionId)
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

void ActionsQuadrantColorsTest::quadrantColorsDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = quadrantColorsActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Quadrant Colors");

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
    QCOMPARE(model->rowCount(actionIndex), 15);
    QStringList stepNames;
    for (int row = 0; row < 15; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{
                 QStringLiteral("Make snapshot"), QStringLiteral("Convert Mode"),
                 QStringLiteral("Duplicate current layer"), QStringLiteral("Desaturate"),
                 QStringLiteral("Levels"), QStringLiteral("Curves"),
                 QStringLiteral("Set Selection"), QStringLiteral("Color Balance"),
                 QStringLiteral("Set Selection"), QStringLiteral("Color Balance"),
                 QStringLiteral("Set Selection"), QStringLiteral("Color Balance"),
                 QStringLiteral("Set Selection"), QStringLiteral("Color Balance"),
                 QStringLiteral("Set Selection")}));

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
             (QStringList{QStringLiteral("Adjustment: levels adjustment list"),
                          QStringLiteral("levels adjustment"),
                          QStringLiteral("Channel: composite channel"),
                          QStringLiteral("Gamma: 1.1")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(5)),
             (QStringList{QStringLiteral("Adjustment: curves adjustment list"),
                          QStringLiteral("curves adjustment"),
                          QStringLiteral("Channel: composite channel"),
                          QStringLiteral("Curve: point list"),
                          QStringLiteral("point: 0, 0"), QStringLiteral("point: 37, 30"),
                          QStringLiteral("point: 223, 230"),
                          QStringLiteral("point: 255, 255")}));
    const auto rectangle = [](const QString& top, const QString& left, const QString& bottom,
                              const QString& right) {
        return QStringList{QStringLiteral("To: rectangle"), QStringLiteral("Top: ") + top,
                           QStringLiteral("Left: ") + left, QStringLiteral("Bottom: ") + bottom,
                           QStringLiteral("Right: ") + right};
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(6)),
             rectangle(QStringLiteral("0%"), QStringLiteral("0%"), QStringLiteral("50.2%"),
                       QStringLiteral("50.1%")));
    const auto balance = [](const QString& midtones) {
        return QStringList{QStringLiteral("Shadow Levels: 0, 0, 0"),
                           QStringLiteral("Midtone Levels: ") + midtones,
                           QStringLiteral("Highlight Levels: 0, 0, 0"),
                           QStringLiteral("With Preserve Luminosity")};
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(7)),
             balance(QStringLiteral("35, -35, -35")));
    QCOMPARE(paramNamesForStep(model, stepIndex(8)),
             rectangle(QStringLiteral("0%"), QStringLiteral("50.1%"),
                       QStringLiteral("50.2%"), QStringLiteral("100%")));
    QCOMPARE(paramNamesForStep(model, stepIndex(9)),
             balance(QStringLiteral("-30, 20, -30")));
    QCOMPARE(paramNamesForStep(model, stepIndex(10)),
             rectangle(QStringLiteral("50.2%"), QStringLiteral("0%"),
                       QStringLiteral("100%"), QStringLiteral("50.1%")));
    QCOMPARE(paramNamesForStep(model, stepIndex(11)),
             balance(QStringLiteral("-35, 0, 20")));
    QCOMPARE(paramNamesForStep(model, stepIndex(12)),
             rectangle(QStringLiteral("50.2%"), QStringLiteral("50.1%"),
                       QStringLiteral("100%"), QStringLiteral("100%")));
    QCOMPARE(paramNamesForStep(model, stepIndex(13)),
             balance(QStringLiteral("3, 0, -65")));
    QCOMPARE(paramNamesForStep(model, stepIndex(14)),
             QStringList{QStringLiteral("To: none")});
}

void ActionsQuadrantColorsTest::oldPalettePicksUpQuadrantColors()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 8));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 10;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Quadrant Colors"))
                     .isEmpty(),
                 "an older persisted palette gains Quadrant Colors");
        const QStringList actions = defaultActionNames(panel);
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
                                                QStringLiteral("Quadrant Colors"));
    QVERIFY2(!actionId.isEmpty(), "the persisted palette keeps Quadrant Colors");
    QString levelsCommand;
    QString curvesCommand;
    QString balanceCommand;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind != pictura::actionKindStep() || row.parentId != actionId) {
            continue;
        }
        if (row.name == QStringLiteral("Levels")) {
            levelsCommand = row.commandId;
        }
        if (row.name == QStringLiteral("Curves")) {
            curvesCommand = row.commandId;
        }
        if (row.name == QStringLiteral("Color Balance") && balanceCommand.isEmpty()) {
            balanceCommand = row.commandId;
        }
    }
    QCOMPARE(levelsCommand, QStringLiteral("image.adjustments.levels"));
    QCOMPARE(curvesCommand, QStringLiteral("image.adjustments.curves"));
    QCOMPARE(balanceCommand, QStringLiteral("image.adjustments.color.balance"));
}

void ActionsQuadrantColorsTest::quadrantColorsReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("QuadrantColorsReplay"), 64, 64,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff808080u, -1, QStringLiteral("normal"), 100, false));
    const int layersBefore = view->layer_count();
    const int historyBefore = view->history_count();

    playAction(quadrantColorsActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QStringList history;
    for (int i = historyBefore; i < view->history_count(); ++i) {
        history << view->history_label(i);
    }
    QVERIFY2(history.contains(QStringLiteral("Levels")), "Levels replays");
    QVERIFY2(history.contains(QStringLiteral("Curves")), "Curves replays");
    QVERIFY2(history.count(QStringLiteral("Color Balance")) >= 4,
             "all four Color Balance steps replay");
    QCOMPARE(view->layer_count(), layersBefore + 1);
    QVERIFY2(!view->has_selection(), "the final Set Selection clears the selection");

    const uint32_t topLeft = view->sample_argb(16, 16);
    const int tlR = int((topLeft >> 16) & 0xff);
    const int tlG = int((topLeft >> 8) & 0xff);
    const int tlB = int(topLeft & 0xff);
    QVERIFY2(tlR > tlG && tlR > tlB, "the top-left quadrant turns red");

    const uint32_t topRight = view->sample_argb(48, 16);
    const int trR = int((topRight >> 16) & 0xff);
    const int trG = int((topRight >> 8) & 0xff);
    const int trB = int(topRight & 0xff);
    QVERIFY2(trG > trR && trG > trB, "the top-right quadrant turns green");

    const uint32_t bottomLeft = view->sample_argb(16, 48);
    const int blR = int((bottomLeft >> 16) & 0xff);
    const int blG = int((bottomLeft >> 8) & 0xff);
    const int blB = int(bottomLeft & 0xff);
    QVERIFY2(blB > blG && blG > blR, "the bottom-left quadrant turns blue");

    const uint32_t bottomRight = view->sample_argb(48, 48);
    const int brR = int((bottomRight >> 16) & 0xff);
    const int brG = int((bottomRight >> 8) & 0xff);
    const int brB = int(bottomRight & 0xff);
    QVERIFY2(brB < brR && brB < brG, "the bottom-right quadrant turns yellow");
}

void ActionsQuadrantColorsTest::levelsGammaReplayApplies()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("QuadrantLevelsReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff808080u, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("adjustmentList"),
                         QStringLiteral("levels adjustment list"));
    params.values.insert(QStringLiteral("adjustmentItem"), QStringLiteral("levels adjustment"));
    params.values.insert(QStringLiteral("channel"), QStringLiteral("composite"));
    params.values.insert(QStringLiteral("gamma"), 1.1);
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("image.adjustments.levels"), params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    QCOMPARE(r, g);
    QCOMPARE(g, b);
    QVERIFY2(r > 128, "gamma 1.1 lightens the mid-gray pixel");
}

void ActionsQuadrantColorsTest::curvesReplayAppliesPoints()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("QuadrantCurvesReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff404040u, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("adjustmentList"),
                         QStringLiteral("curves adjustment list"));
    params.values.insert(QStringLiteral("adjustmentItem"), QStringLiteral("curves adjustment"));
    params.values.insert(QStringLiteral("channel"), QStringLiteral("composite"));
    params.values.insert(QStringLiteral("points"),
                         QStringLiteral("0,0 37,30 223,230 255,255"));
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("image.adjustments.curves"), params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    QCOMPARE(r, g);
    QCOMPARE(g, b);
    QVERIFY2(r < 64 && r > 40,
             qPrintable(QStringLiteral("the recorded curve darkens 64 toward 59 (got %1)").arg(r)));
}

void ActionsQuadrantColorsTest::rectangleSelectionReplaySelectsQuadrant()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("QuadrantSelectionReplay"), 64, 64,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("to"), QStringLiteral("rectangle"));
    params.values.insert(QStringLiteral("top"), 0.0);
    params.values.insert(QStringLiteral("left"), 0.0);
    params.values.insert(QStringLiteral("bottom"), 50.2);
    params.values.insert(QStringLiteral("right"), 50.1);
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("select.set"), params),
             qPrintable(frame.registry()->lastError()));

    const pictura::selection_api::SelectionBounds bounds = pictura::selection_api::bounds(*view);
    QVERIFY(bounds.valid);
    QCOMPARE(bounds.x, 0);
    QCOMPARE(bounds.y, 0);
    QCOMPARE(bounds.width, 32);
    QCOMPARE(bounds.height, 32);

    pictura::CommandParams clear;
    clear.values.insert(QStringLiteral("to"), QStringLiteral("none"));
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("select.set"), clear),
             qPrintable(frame.registry()->lastError()));
    QVERIFY(!view->has_selection());
}

void ActionsQuadrantColorsTest::colorBalanceReplayAppliesMidtones()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("QuadrantColorBalanceReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff808080u, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("shadowLevels"), QJsonArray{0, 0, 0});
    params.values.insert(QStringLiteral("midtoneLevels"), QJsonArray{35, -35, -35});
    params.values.insert(QStringLiteral("highlightLevels"), QJsonArray{0, 0, 0});
    params.values.insert(QStringLiteral("preserveLuminosity"), true);
    QVERIFY2(frame.registry()->executeRecorded(
                 QStringLiteral("image.adjustments.color.balance"), params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    QVERIFY2(r > g && r > b, "the midtone shift adds red and removes green and blue");
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Color Balance"));
}

PICTURA_QT_TEST_MAIN(ActionsQuadrantColorsTest)
#include "tst_actions_quadrant_colors.moc"
