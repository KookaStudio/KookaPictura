// Actions panel checks for the compiled-in Sepia Toning (layer) default action.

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
#include "api/layers_api.h"
#include "api/layers_bridge.h"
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

QString pageValue(const QStringList& page, const QString& key)
{
    for (const QString& row : page) {
        const QStringList parts = row.split(QLatin1Char('\t'));
        if (parts.size() >= 5 && parts.at(1) == key
            && (parts.at(0) == QLatin1String("slider")
                || parts.at(0) == QLatin1String("check"))) {
            return parts.at(4);
        }
    }
    return {};
}

} // namespace

class ActionsSepiaToningTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void sepiaToningDefaultActionExists();
    void oldPalettePicksUpSepiaToning();
    void sepiaToningReplays();
    void desaturateReplayApplies();
    void mergeVisibleDuplicateReplays();

private:
    void playAction(const QString& actionId);
    QString sepiaToningActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsSepiaToningTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsSepiaToningTest::cleanup()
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

QString ActionsSepiaToningTest::sepiaToningActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Sepia Toning (layer)"));
}

void ActionsSepiaToningTest::playAction(const QString& actionId)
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

void ActionsSepiaToningTest::sepiaToningDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = sepiaToningActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Sepia Toning (layer)");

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
    QCOMPARE(model->rowCount(actionIndex), 5);
    QStringList stepNames;
    for (int row = 0; row < 5; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{QStringLiteral("Make snapshot"), QStringLiteral("Make layer"),
                          QStringLiteral("Merge Visible"), QStringLiteral("Desaturate"),
                          QStringLiteral("Make")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QVERIFY(paramNamesForStep(model, stepIndex(1)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(2)),
             QStringList{QStringLiteral("With Duplicate")});
    QVERIFY(paramNamesForStep(model, stepIndex(3)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(4)),
             (QStringList{QStringLiteral("New: adjustment layer"),
                          QStringLiteral("With Clipping Mask"),
                          QStringLiteral("Type: hue/saturation"),
                          QStringLiteral("With Colorize"),
                          QStringLiteral("Adjustment: hue/saturation adjustment list"),
                          QStringLiteral("hue/saturation adjustment"),
                          QStringLiteral("Hue: 30"), QStringLiteral("Saturation: 25"),
                          QStringLiteral("Lightness: 0")}));
}

void ActionsSepiaToningTest::oldPalettePicksUpSepiaToning()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 7));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 9;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Sepia Toning (layer)"))
                     .isEmpty(),
                 "an older persisted palette gains Sepia Toning (layer)");
        const QStringList actions = defaultActionNames(panel);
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
                                                QStringLiteral("Sepia Toning (layer)"));
    QVERIFY2(!actionId.isEmpty(), "the persisted palette keeps Sepia Toning (layer)");
    QString mergeCommand;
    QString makeCommand;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            if (row.name == QStringLiteral("Merge Visible")) {
                mergeCommand = row.commandId;
            }
            if (row.name == QStringLiteral("Make")) {
                makeCommand = row.commandId;
            }
        }
    }
    QCOMPARE(mergeCommand, QStringLiteral("layer.merge.visible"));
    QCOMPARE(makeCommand, QStringLiteral("layer.new.adjustment"));
}

void ActionsSepiaToningTest::sepiaToningReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("SepiaToningReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff3366ccu, -1, QStringLiteral("normal"), 100, false));

    const int historyBefore = view->history_count();
    playAction(sepiaToningActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QStringList history;
    for (int i = historyBefore; i < view->history_count(); ++i) {
        history << view->history_label(i);
    }
    QVERIFY2(history.contains(QStringLiteral("Merge Visible")), "Merge Visible replays");
    QVERIFY2(history.contains(QStringLiteral("Desaturate")), "Desaturate replays");
    QVERIFY2(history.contains(QStringLiteral("Adjustment")),
             "the Hue/Saturation adjustment layer replays");

    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 4);
    const pictura::layers_api::LayerRow top = rows.at(0);
    QVERIFY(top.hasAdjustment);
    QCOMPARE(top.adjustmentKind, QStringLiteral("hue-saturation"));
    QVERIFY(top.clipping);
    QCOMPARE(top.name, QStringLiteral("Hue/Saturation"));
    QVERIFY2(!rows.at(1).hasAdjustment, "the merged copy stays below the adjustment layer");

    const QStringList page = pictura::adjustment_page(*view, top.path);
    QCOMPARE(pageValue(page, QStringLiteral("colorize")), QStringLiteral("1"));
    QCOMPARE(pageValue(page, QStringLiteral("colorizeHue")), QStringLiteral("30"));
    QCOMPARE(pageValue(page, QStringLiteral("colorizeSaturation")), QStringLiteral("25"));
    QCOMPARE(pageValue(page, QStringLiteral("colorizeLightness")), QStringLiteral("0"));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    QVERIFY2(r > g && g > b, "the colorized adjustment layer produces a warm sepia tone");
}

void ActionsSepiaToningTest::desaturateReplayApplies()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("DesaturateReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xffff0000u, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("image.adjustments.desaturate"),
                                               params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    QCOMPARE(r, g);
    QCOMPARE(g, b);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Desaturate"));
}

void ActionsSepiaToningTest::mergeVisibleDuplicateReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("MergeVisibleDuplicateReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff3366ccu, -1, QStringLiteral("normal"), 100, false));

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("duplicate"), true);
    QVERIFY2(frame.registry()->executeRecorded(QStringLiteral("layer.merge.visible"), params),
             qPrintable(frame.registry()->lastError()));

    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 2);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Merge Visible"));
}

PICTURA_QT_TEST_MAIN(ActionsSepiaToningTest)
#include "tst_actions_sepia_toning.moc"
