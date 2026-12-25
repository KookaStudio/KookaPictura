#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QTreeView>

#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "layer_new_dialog.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "panels/color_panel.h"
#include "panels/history_panel.h"
#include "panels/layers_panel_test_access.h"
#include "panels/numeric_field.h"
#include "panels/percent_field.h"
#include "tool_options.h"
#include "tools.h"

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/history_api.h"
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

} // namespace

class ActionsDefaultTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void vignetteDefaultActionExists();
    void frameChannelDefaultActionExists();
    void oldPalettePicksUpVignette();
    void oldPalettePicksUpFrameChannel();
    void oldVignetteFillPicksUpWholeLayer();
    void oldVignetteModalFlagsCleared();
    void toolbarPlayFollowsSelection();
    void iconColumnsRenderAndToggle();
    void vignetteReplays();
    void vignetteRefusesWithoutSelection();
    void frameChannelReplays();
    void oldSessionEnablesToolRecording();
    void uiCommandRecordsAutomatically();
    void newLayerRecordsAndReplays();
    void paintStrokeRecordsAndReplays();
    void cropRecordsAndReplays();
    void solidFillRecordsAndReplays();
    void layerPropertiesRecordAndReplay();
    void adjustmentLayerRecordsAndReplays();
    void historySnapshotRecordsAndReplays();
    void blurToolRecordsAndReplays();
    void gradientRecordsAndReplays();
    void paintBucketRecordsAndReplays();

private:
    void playAction(const QString& actionId);
    QString vignetteActionId() const;
    QString frameChannelActionId() const;
    QString setIdFor(const QString& name) const;
    QString startRecordingAction(const QString& setName, const QString& actionName);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsDefaultTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsDefaultTest::cleanup()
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

QString ActionsDefaultTest::vignetteActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Vignette (selection)"));
}

QString ActionsDefaultTest::frameChannelActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Frame Channel - 50 pixel"));
}

void ActionsDefaultTest::playAction(const QString& actionId)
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

QString ActionsDefaultTest::setIdFor(const QString& name) const
{
    for (const pictura::ActionNodeRow& row : window_->actionsPanel()->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindSet() && row.name == name) {
            return row.id;
        }
    }
    return {};
}

QString ActionsDefaultTest::startRecordingAction(const QString& setName,
                                                  const QString& actionName)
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

void ActionsDefaultTest::vignetteDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = vignetteActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Vignette (selection)");

    const QList<pictura::ActionNodeRow> rows = panel->engineForTest()->snapshot();
    QString setActionName;
    bool seenSet = false;
    for (const pictura::ActionNodeRow& row : rows) {
        if (row.kind == pictura::actionKindSet()
            && row.name == QStringLiteral("Default Actions")) {
            seenSet = true;
            continue;
        }
        if (seenSet && row.kind == pictura::actionKindAction()) {
            setActionName = row.name;
            break;
        }
    }
    QCOMPARE(setActionName, QStringLiteral("Vignette (selection)"));

    pictura::ActionsTreeModel* model = panel->modelForTest();
    const QModelIndex actionIndex = model->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    QCOMPARE(model->rowCount(actionIndex), 7);
    QStringList stepNames;
    for (int row = 0; row < 7; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{QStringLiteral("Make snapshot"), QStringLiteral("Feather"),
                          QStringLiteral("Layer Via Copy"), QStringLiteral("Show current layer"),
                          QStringLiteral("Make layer"), QStringLiteral("Fill"),
                          QStringLiteral("Move current layer")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             QStringList{QStringLiteral("Radius: 5 pixels")});
    QCOMPARE(paramNamesForStep(model, stepIndex(3)),
             QStringList{QStringLiteral("With Toggle Others")});
    QCOMPARE(paramNamesForStep(model, stepIndex(5)),
             (QStringList{QStringLiteral("Using: white"), QStringLiteral("Opacity: 100%"),
                          QStringLiteral("Mode: normal")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(6)),
             QStringList{QStringLiteral("To: previous layer")});
}

void ActionsDefaultTest::frameChannelDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = frameChannelActionId();
    QVERIFY2(!actionId.isEmpty(),
             "the Default Actions set ships Frame Channel - 50 pixel");

    const QList<pictura::ActionNodeRow> rows = panel->engineForTest()->snapshot();
    QStringList actions;
    bool inDefaultSet = false;
    for (const pictura::ActionNodeRow& row : rows) {
        if (row.kind == pictura::actionKindSet()) {
            inDefaultSet = row.name == QStringLiteral("Default Actions");
            continue;
        }
        if (inDefaultSet && row.kind == pictura::actionKindAction()) {
            actions << row.name;
        }
    }
    QCOMPARE(actions.value(0), QStringLiteral("Vignette (selection)"));
    QCOMPARE(actions.value(1), QStringLiteral("Frame Channel - 50 pixel"));

    pictura::ActionsTreeModel* model = panel->modelForTest();
    const QModelIndex actionIndex = model->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    QCOMPARE(model->rowCount(actionIndex), 27);
    QStringList stepNames;
    for (int row = 0; row < 27; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{
                 QStringLiteral("Make snapshot"), QStringLiteral("Stop"),
                 QStringLiteral("Convert Mode"), QStringLiteral("Reset Swatches"),
                 QStringLiteral("Set Selection"), QStringLiteral("Duplicate Selection"),
                 QStringLiteral("Canvas Size"),
                 QStringLiteral("Select channel “photo edge”"),
                 QStringLiteral("Duplicate current channel"),
                 QStringLiteral("Transform current layer"),
                 QStringLiteral("Select channel “photo edge”"),
                 QStringLiteral("Duplicate current channel"),
                 QStringLiteral("Transform current layer"),
                 QStringLiteral("Select channel “photo edge”"),
                 QStringLiteral("Duplicate current channel"),
                 QStringLiteral("Transform current layer"),
                 QStringLiteral("Select channel “photo edge”"),
                 QStringLiteral("Duplicate current channel"),
                 QStringLiteral("Transform current layer"), QStringLiteral("Make"),
                 QStringLiteral("Set Selection"),
                 QStringLiteral("Add channel “new edge 3”"),
                 QStringLiteral("Add channel “new edge 2”"),
                 QStringLiteral("Add channel “new edge 1”"),
                 QStringLiteral("Subtract channel “photo edge”"), QStringLiteral("Fill"),
                 QStringLiteral("Select RGB channel")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             (QStringList{
                 QStringLiteral("Message: “Image size must be a minimum of 100 pixels wide "
                                "and tall.”"),
                 QStringLiteral("With Continue")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(2)),
             QStringList{QStringLiteral("To: RGB color mode")});
    QVERIFY(paramNamesForStep(model, stepIndex(3)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(4)),
             QStringList{QStringLiteral("To: all")});
    QCOMPARE(paramNamesForStep(model, stepIndex(5)),
             QStringList{QStringLiteral("Name: “photo edge”")});
    QCOMPARE(paramNamesForStep(model, stepIndex(6)),
             (QStringList{QStringLiteral("Width: 200%"), QStringLiteral("Height: 200%"),
                          QStringLiteral("Horizontal: center"),
                          QStringLiteral("Vertical: center")}));
    QVERIFY(paramNamesForStep(model, stepIndex(7)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(8)),
             QStringList{QStringLiteral("Name: “new edge 1”")});
    QCOMPARE(paramNamesForStep(model, stepIndex(9)),
             (QStringList{QStringLiteral("Position: 50 pixels, 50 pixels"),
                          QStringLiteral("With Relative")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(19)),
             (QStringList{QStringLiteral("New: channel"),
                          QStringLiteral("Name: “Frame Edge”"),
                          QStringLiteral("Color Indicates: masked areas"),
                          QStringLiteral("Color: RGB color"), QStringLiteral("Red: 255"),
                          QStringLiteral("Green: 0"), QStringLiteral("Blue: 0"),
                          QStringLiteral("Opacity: 50")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(20)),
             QStringList{QStringLiteral("To: channel “new edge 4”")});
    QCOMPARE(paramNamesForStep(model, stepIndex(21)),
             QStringList{QStringLiteral("To: Selection")});
    QCOMPARE(paramNamesForStep(model, stepIndex(24)),
             QStringList{QStringLiteral("From: Selection")});
    QCOMPARE(paramNamesForStep(model, stepIndex(25)),
             (QStringList{QStringLiteral("Using: white"), QStringLiteral("Opacity: 100%"),
                          QStringLiteral("Mode: normal")}));
    QVERIFY(paramNamesForStep(model, stepIndex(26)).isEmpty());
}

void ActionsDefaultTest::oldPalettePicksUpVignette()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 0));
        QVERIFY(engine.save_palette(palettePath));
    }

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel != nullptr);
    QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                 QStringLiteral("Vignette (selection)"))
                 .isEmpty(),
             "an older persisted palette gains the new default action");
    panel->persistNowForTest();
    QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
}

void ActionsDefaultTest::oldPalettePicksUpFrameChannel()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 2));
        QVERIFY(engine.delete_action(0, 1));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 3;
    QVERIFY(pictura::saveSession(state));

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel != nullptr);
    QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                 QStringLiteral("Frame Channel - 50 pixel"))
                 .isEmpty(),
             "an older persisted palette gains Frame Channel - 50 pixel");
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
    QCOMPARE(actions.value(0), QStringLiteral("Vignette (selection)"));
    QCOMPARE(actions.value(1), QStringLiteral("Frame Channel - 50 pixel"));
    QCOMPARE(actions.value(2), QStringLiteral("Wood Frame - 50 pixel"));
    panel->persistNowForTest();
    QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
}

void ActionsDefaultTest::oldVignetteFillPicksUpWholeLayer()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.edit_step(
            0, 0, 5,
            QStringLiteral(R"({"contents":"white","opacity":100,"mode":"normal"})")));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 1;
    QVERIFY(pictura::saveSession(state));

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel != nullptr);
    const QString vignetteId = panel->actionIdFor(QStringLiteral("Default Actions"),
                                                  QStringLiteral("Vignette (selection)"));
    bool wholeLayer = false;
    const QList<pictura::ActionNodeRow> rows = panel->engineForTest()->snapshot();
    for (const pictura::ActionNodeRow& row : rows) {
        if (row.kind == pictura::actionKindStep() && row.parentId == vignetteId
            && row.name == QStringLiteral("Fill")) {
            wholeLayer = row.params.value(QStringLiteral("wholeLayer")).toBool();
        }
    }
    QVERIFY2(wholeLayer, "revision 2 updates an existing Vignette Fill step");
    panel->persistNowForTest();
    QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
}

void ActionsDefaultTest::oldVignetteModalFlagsCleared()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        for (int step = 0; step < 7; ++step) {
            QVERIFY(engine.set_step_with_dialog(0, 0, step, true));
        }
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 2;
    QVERIFY(pictura::saveSession(state));

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel != nullptr);
    const QString actionId = panel->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Vignette (selection)"));
    QVERIFY(!actionId.isEmpty());
    int steps = 0;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind != pictura::actionKindStep() || row.parentId != actionId) {
            continue;
        }
        ++steps;
        QVERIFY2(!row.modal, "legacy Vignette step kept its modal dialog");
        QVERIFY2(row.dialogOptions != 1 && row.dialogOptions != 3,
                 "legacy Vignette step kept a required dialog option");
    }
    QCOMPARE(steps, 7);
    panel->persistNowForTest();
    QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
}

void ActionsDefaultTest::toolbarPlayFollowsSelection()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    QTreeView* tree = panel->treeForTest();
    QToolButton* play = panel->toolbarButtonForTest(QStringLiteral("actionsPlayButton"));
    QVERIFY(play != nullptr);
    tree->selectionModel()->clearSelection();
    QCoreApplication::processEvents();
    QVERIFY2(!play->isEnabled(), "Play is disabled without a selection");

    const QModelIndex actionIndex =
        panel->modelForTest()->indexForId(vignetteActionId());
    QVERIFY(actionIndex.isValid());
    tree->selectionModel()->select(actionIndex,
                                   QItemSelectionModel::ClearAndSelect
                                       | QItemSelectionModel::Rows);
    QVERIFY2(play->isEnabled(), "selecting an action enables Play");

    tree->selectionModel()->clearSelection();
    QVERIFY2(!play->isEnabled(), "clearing the selection disables Play again");
}

void ActionsDefaultTest::iconColumnsRenderAndToggle()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    QTreeView* tree = panel->treeForTest();
    QVERIFY(tree != nullptr);
    QVERIFY(tree->itemDelegate() != nullptr);
    QCOMPARE(tree->itemDelegate()->objectName(), QStringLiteral("actionsTreeDelegate"));

    const QString actionId = vignetteActionId();
    const QModelIndex actionIndex = panel->modelForTest()->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    tree->expand(actionIndex);
    QCoreApplication::processEvents();
    const QString stepId = panel->modelForTest()->stepIdsForAction(actionId).value(0);
    const QModelIndex stepIndex = panel->modelForTest()->indexForId(stepId);
    QVERIFY(stepIndex.isValid());
    tree->scrollTo(stepIndex);
    QCoreApplication::processEvents();

    const auto clickColumn = [&](int column) {
        const QModelIndex fresh = panel->modelForTest()->indexForId(stepId);
        if (!fresh.isValid()) {
            return;
        }
        tree->scrollTo(fresh);
        QCoreApplication::processEvents();
        QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier,
                          tree->visualRect(fresh.siblingAtColumn(column)).center());
        QCoreApplication::processEvents();
    };
    clickColumn(0);
    QVERIFY2(!panel->modelForTest()->rowForId(stepId).enabled,
             "clicking the inclusion icon excludes the step");
    clickColumn(0);
    QVERIFY2(panel->modelForTest()->rowForId(stepId).enabled,
             "clicking it again includes the step");

    clickColumn(1);
    QVERIFY2(panel->modelForTest()->rowForId(stepId).modal,
             "clicking the modal icon turns the dialog on");
    clickColumn(1);
    QVERIFY2(!panel->modelForTest()->rowForId(stepId).modal,
             "clicking it again turns the dialog off");
}

void ActionsDefaultTest::vignetteReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("VignetteReplay"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(view->select_rect(16, 16, 32, 32, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, 0xffff0000u, -1, QStringLiteral("normal"), 100, false));
    const int historyBefore = pictura::history_api::count(*view);
    const int snapshotsBefore = pictura::history_api::snapshotCount(*view);

    playAction(vignetteActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QCOMPARE(pictura::history_api::snapshotCount(*view), snapshotsBefore + 1);
    QCOMPARE(pictura::history_api::count(*view), historyBefore + 5);
    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 3);
    QVERIFY2(rows[0].visible && rows[0].name.contains(QStringLiteral("copy")),
             "the copied selection layer sits on top and stays visible");
    QVERIFY2(rows[1].visible && rows[1].name.startsWith(QStringLiteral("Layer")),
             "the new filled layer sits below the copy and stays visible");
    QVERIFY2(!rows[2].visible, "Toggle Others hid the original source layer");
    QCOMPARE(view->sample_argb(32, 32), 0xffff0000u);
    QCOMPARE(view->sample_argb(1, 1), 0xffffffffu);
}

void ActionsDefaultTest::vignetteRefusesWithoutSelection()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("VignetteNoSelection"), 32, 32, QStringLiteral("rgb"),
                              8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(!view->has_selection());
    const int historyBefore = pictura::history_api::count(*view);

    playAction(vignetteActionId());
    QVERIFY2(!window_->actionsPanel()->lastErrorForTest().isEmpty(),
             "playback should stop on the missing selection");
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().contains(QStringLiteral("Feather"),
                                                                  Qt::CaseInsensitive),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    QCOMPARE(pictura::layers_api::rowCount(*view), 1);
    QVERIFY(pictura::layers_api::rowAt(*view, 0).visible);
    QCOMPARE(pictura::history_api::count(*view), historyBefore);
}

void ActionsDefaultTest::frameChannelReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("FrameChannelReplay"), 100, 100,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xffff0000u, -1, QStringLiteral("normal"), 100, false));
    const int snapshotsBefore = pictura::history_api::snapshotCount(*view);

    QString stopMessage;
    bool stopAllowContinue = false;
    frame.actionsPanel()->setStopHandlerForTest(
        [&](const QString& message, bool allowContinue) {
            stopMessage = message;
            stopAllowContinue = allowContinue;
            return true;
        });
    playAction(frameChannelActionId());
    frame.actionsPanel()->setStopHandlerForTest({});
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    QCOMPARE(stopMessage,
             QStringLiteral("Image size must be a minimum of 100 pixels wide and tall."));
    QVERIFY2(stopAllowContinue, "the Stop step allows Continue");
    QCOMPARE(pictura::history_api::snapshotCount(*view), snapshotsBefore + 1);
    QCOMPARE(view->document_width(), 200);
    QCOMPARE(view->document_height(), 200);
    QCOMPARE(pictura::layers_api::rowCount(*view), 1);
    QCOMPARE(pictura::channels_alpha_names(*view),
             (QStringList{QStringLiteral("photo edge"), QStringLiteral("new edge 1"),
                          QStringLiteral("new edge 2"), QStringLiteral("new edge 3"),
                          QStringLiteral("new edge 4"), QStringLiteral("Frame Edge")}));

    const auto channelAt = [view](int index, int x, int y) {
        int width = 0;
        int height = 0;
        const ::rust::Vec<std::uint8_t> plane =
            pictura::channels_alpha_thumbnail(*view, index, 1000, width, height);
        if (x < 0 || y < 0 || x >= width || y >= height
            || int(plane.size()) != width * height) {
            return -1;
        }
        return int(plane[size_t(y) * size_t(width) + size_t(x)]);
    };
    QCOMPARE(channelAt(0, 100, 100), 255);
    QCOMPARE(channelAt(0, 49, 49), 0);
    QCOMPARE(channelAt(1, 150, 150), 255);
    QCOMPARE(channelAt(1, 50, 50), 0);
    QCOMPARE(channelAt(2, 50, 50), 255);
    QCOMPARE(channelAt(2, 150, 150), 0);
    QCOMPARE(channelAt(3, 50, 150), 255);
    QCOMPARE(channelAt(3, 150, 50), 0);
    QCOMPARE(channelAt(4, 150, 50), 255);
    QCOMPARE(channelAt(4, 50, 150), 0);
    for (const QPoint& point : {QPoint(0, 0), QPoint(49, 100), QPoint(150, 100),
                                QPoint(100, 49), QPoint(100, 150), QPoint(199, 199)}) {
        QCOMPARE(channelAt(5, point.x(), point.y()), 255);
    }
    for (const QPoint& point : {QPoint(50, 100), QPoint(149, 100), QPoint(100, 50),
                                QPoint(100, 149), QPoint(100, 100)}) {
        QCOMPARE(channelAt(5, point.x(), point.y()), 0);
    }
    QCOMPARE(view->sample_argb(100, 100), 0xffff0000u);
    QCOMPARE(view->sample_argb(10, 10), 0u);

    // Select RGB channel left the layer as the fill target.
    view->deselect();
    QVERIFY(pictura::edit_fill(*view, 0xff00ff00u, -1, QStringLiteral("normal"), 100, false));
    QCOMPARE(view->sample_argb(100, 100), 0xff00ff00u);
}

void ActionsDefaultTest::oldSessionEnablesToolRecording()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    QVERIFY(QDir().mkpath(QFileInfo(pictura::sessionFilePath()).absolutePath()));
    pictura::SessionState old;
    old.actionsAllowToolRecording = false;
    old.actionsToolRecordingRevision = 0;
    QVERIFY(pictura::saveSession(old));
    const pictura::SessionState loaded = pictura::loadSession();
    QVERIFY2(loaded.actionsAllowToolRecording,
             "the old off-by-default session value migrates to on");
    QCOMPARE(loaded.actionsToolRecordingRevision, 1);
}

void ActionsDefaultTest::uiCommandRecordsAutomatically()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Select All Action"));
    QVERIFY(!actionId.isEmpty());
    QVERIFY(frame.newDocument(QStringLiteral("RecordSelect"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    QVERIFY(frame.registry()->dispatch(QString::fromLatin1(pictura::command_ids::SelectAll)));
    QVERIFY(frame.activeView()->has_selection());
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));

    QStringList commands;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("select.all")});
}

void ActionsDefaultTest::newLayerRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("New Layer Action"));
    QVERIFY(!actionId.isEmpty());
    QVERIFY(frame.newDocument(QStringLiteral("RecordNewLayer"), 32, 32, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));

    QTimer timer;
    timer.setInterval(5);
    connect(&timer, &QTimer::timeout, &frame, [&frame] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<pictura::LayerNewDialog*>(widget);
            if (!dialog || !dialog->isVisible()) {
                continue;
            }
            if (auto* edit = dialog->findChild<QLineEdit*>()) {
                edit->setText(QStringLiteral("Recorded Layer"));
            }
            dialog->accept();
            return;
        }
    });
    timer.start();
    QVERIFY(frame.registry()->dispatch(QString::fromLatin1(pictura::command_ids::LayerNewLayer)));
    timer.stop();
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!panel->engineForTest()->isRecording());

    QStringList commands;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("layer.new.layer")});
    QCOMPARE(params.value(QStringLiteral("name")).toString(), QStringLiteral("Recorded Layer"));

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayNewLayer"), 32, 32, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QCOMPARE(pictura::layers_api::rowCount(*view), 2);
    bool found = false;
    for (const pictura::layers_api::LayerRow& row : pictura::layers_api::rows(*view)) {
        found = found || row.name == QStringLiteral("Recorded Layer");
    }
    QVERIFY2(found, "the recorded New Layer name is replayed");
}

void ActionsDefaultTest::paintStrokeRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    QVERIFY2(panel->allowToolRecording(), "tool recording is on by default");
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Paint Action"));
    QVERIFY(!actionId.isEmpty());
    QVERIFY(frame.newDocument(QStringLiteral("RecordPaint"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    auto* tools = frame.findChild<pictura::ToolController*>();
    QVERIFY(tools != nullptr);
    auto* paint = tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    QVERIFY(paint != nullptr);
    paint->setSize(8);
    paint->setOpacity(100);
    paint->setFlow(100);
    tools->setForeground(Qt::black);
    frame.setActiveTool(pictura::ToolId::Brush);
    pictura::ImageView* canvas = frame.imageView();
    QVERIFY(canvas != nullptr);
    canvas->actualPixels();
    canvas->mousePressed(QPointF(20, 20), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(30, 30));
    canvas->mouseMoved(QPointF(40, 40));
    canvas->mouseReleased(QPointF(40, 40));
    QCoreApplication::processEvents();
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!panel->engineForTest()->isRecording());

    QStringList kinds;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            kinds << row.stepKind;
        }
    }
    QCOMPARE(kinds, QStringList{QStringLiteral("toolStroke")});

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayPaint"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY2(view->sample_argb(30, 30) != 0xffffffffu, "the recorded brush stroke is replayed");
    frame.setActiveTool(pictura::ToolId::Move);
}

void ActionsDefaultTest::cropRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Crop Action"));
    QVERIFY(!actionId.isEmpty());
    QVERIFY(frame.newDocument(QStringLiteral("RecordCrop"), 40, 40, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    auto* tools = frame.findChild<pictura::ToolController*>();
    QVERIFY(tools != nullptr);
    tools->optionsFor<pictura::CropOptions>(pictura::ToolId::Crop)->setClassicMode(true);
    frame.setActiveTool(pictura::ToolId::Crop);
    pictura::ImageView* canvas = frame.imageView();
    QVERIFY(canvas != nullptr);
    canvas->actualPixels();
    canvas->mousePressed(QPointF(30, 30), Qt::LeftButton, int(Qt::NoModifier));
    canvas->mouseMoved(QPointF(0, 0));
    canvas->mouseReleased(QPointF(0, 0));
    QVERIFY(frame.commitCrop());
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!panel->engineForTest()->isRecording());

    QStringList commands;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("image.crop")});
    QCOMPARE(params.value(QStringLiteral("width")).toInt(), 30);
    QCOMPARE(params.value(QStringLiteral("height")).toInt(), 30);

    frame.setActiveTool(pictura::ToolId::Move);
    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayCrop"), 40, 40, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QCOMPARE(view->document_width(), 30);
    QCOMPARE(view->document_height(), 30);
}

void ActionsDefaultTest::solidFillRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* colors = frame.findChild<pictura::ColorState*>();
    QVERIFY(colors != nullptr);
    colors->setForeground(QColor(0x22, 0x66, 0xcc));
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Solid Fill Action"));
    QVERIFY(!actionId.isEmpty());
    QVERIFY(frame.newDocument(QStringLiteral("RecordSolidFill"), 32, 32, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    colors->setForeground(QColor(0x22, 0x66, 0xcc));

    QTimer timer;
    timer.setInterval(5);
    connect(&timer, &QTimer::timeout, &frame, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QDialog*>(widget);
            if (dialog && dialog->isVisible()) {
                dialog->accept();
                return;
            }
        }
    });
    timer.start();
    QVERIFY(frame.registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::LayerNewFillSolidColor)));
    timer.stop();
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!panel->engineForTest()->isRecording());

    QStringList commands;
    QJsonObject params;
    QString stepId;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
            stepId = row.id;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("layer.new.fill.solidColor")});
    QCOMPARE(params.value(QStringLiteral("kind")).toString(), QStringLiteral("solid-color"));
    QCOMPARE(params.value(QStringLiteral("payload")).toString(), QStringLiteral("2266cc"));

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplaySolidFill"), 32, 32, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QCOMPARE(pictura::layers_api::rowCount(*view), 2);
    QCOMPARE(view->sample_argb(0, 0), 0xff2266ccu);

    // A step recorded before fill options were captured (empty params) still
    // replays with the current foreground color.
    QVERIFY(panel->engineForTest()->editStep(stepId, QJsonObject{}));
    colors->setForeground(QColor(0x11, 0x22, 0x33));
    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayLegacyFill"), 32, 32, QStringLiteral("rgb"),
                              8, QStringLiteral("white")));
    colors->setForeground(QColor(0x11, 0x22, 0x33));
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    QCOMPARE(pictura::layers_api::rowCount(*view), 2);
    QCOMPARE(view->sample_argb(0, 0), 0xff112233u);
}

void ActionsDefaultTest::layerPropertiesRecordAndReplay()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* layers = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers != nullptr);
    QVERIFY(frame.newDocument(QStringLiteral("RecordLayerProps"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    const QString path = view->add_solid_fill(0xffcc0000u);
    QVERIFY(!path.isEmpty());
    layers->setView(view);
    layers->selectPaths({path}, path);
    layers->refresh();
    frame.show();
    QTest::qWait(0);
    QCoreApplication::processEvents();

    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Layer Props Action"));
    QVERIFY(!actionId.isEmpty());

    auto* blend = layers->findChild<QComboBox*>(QStringLiteral("layersBlendCombo"));
    QVERIFY(blend != nullptr);
    const int hardLight = blend->findData(QStringLiteral("hLit"));
    QVERIFY(hardLight >= 0);
    blend->setCurrentIndex(hardLight);
    QCoreApplication::processEvents();

    const auto commitField = [&](const QString& objectName, const QString& text) {
        auto* field = layers->findChild<pictura::PercentField*>(objectName);
        if (!field) {
            return false;
        }
        auto* edit = field->findChild<QLineEdit*>(QStringLiteral("percentEdit"));
        if (!edit) {
            return false;
        }
        edit->setText(text);
        QTest::keyClick(edit, Qt::Key_Return);
        QCoreApplication::processEvents();
        return true;
    };
    QVERIFY(commitField(QStringLiteral("layersOpacityField"), QStringLiteral("50")));
    QVERIFY(commitField(QStringLiteral("layersFillField"), QStringLiteral("25")));
    auto* lockAll = layers->findChild<QToolButton*>(QStringLiteral("layersLockAll"));
    QVERIFY(lockAll != nullptr && lockAll->isEnabled());
    QTest::mouseClick(lockAll, Qt::LeftButton);
    QCoreApplication::processEvents();
    QVERIFY(layers->performPanelMenuAction(QStringLiteral("hide")));
    QCoreApplication::processEvents();

    QVERIFY(layersTest(*layers).beginRenameForTest(path));
    QLineEdit* editor = layers->findChild<QTreeView*>()->viewport()->findChild<QLineEdit*>();
    QVERIFY(editor != nullptr);
    editor->setText(QStringLiteral("Renamed Fill"));
    QTest::keyClick(editor, Qt::Key_Return);
    QCoreApplication::processEvents();
    layers->refresh();
    QCoreApplication::processEvents();

    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!panel->engineForTest()->isRecording());

    QStringList commands;
    QList<QJsonObject> params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params << row.params;
        }
    }
    const QStringList expected = {
        QStringLiteral("layer.blend.mode"), QStringLiteral("layer.opacity"),
        QStringLiteral("layer.fill"),      QStringLiteral("layer.lock"),
        QStringLiteral("layer.visibility"), QStringLiteral("layer.rename"),
    };
    QCOMPARE(commands, expected);
    QCOMPARE(params.at(0).value(QStringLiteral("blend")).toString(), QStringLiteral("hLit"));
    QCOMPARE(params.at(1).value(QStringLiteral("opacity")).toInt(), 128);
    QCOMPARE(params.at(2).value(QStringLiteral("fill")).toInt(), 64);
    QCOMPARE(params.at(3).value(QStringLiteral("flag")).toString(), QStringLiteral("all"));
    QCOMPARE(params.at(3).value(QStringLiteral("on")).toBool(), true);
    QCOMPARE(params.at(4).value(QStringLiteral("visible")).toBool(), false);
    QCOMPARE(params.at(5).value(QStringLiteral("name")).toString(),
             QStringLiteral("Renamed Fill"));

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayLayerProps"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    const QString replayPath = view->add_solid_fill(0xffcc0000u);
    QVERIFY(!replayPath.isEmpty());
    layers->setView(view);
    layers->selectPaths({replayPath}, replayPath);
    layers->refresh();
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    const pictura::layers_api::LayerRow row = pictura::layers_api::rowForPath(*view, replayPath);
    QCOMPARE(row.name, QStringLiteral("Renamed Fill"));
    QCOMPARE(row.blend, QStringLiteral("hLit"));
    QCOMPARE(row.opacity, 128);
    QCOMPARE(row.fill, 64);
    QVERIFY(row.lockBits != 0);
    QVERIFY(!row.visible);
}

void ActionsDefaultTest::adjustmentLayerRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* layers = frame.findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers != nullptr);
    QVERIFY(frame.newDocument(QStringLiteral("RecordAdjustment"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    layers->setView(view);
    layers->refresh();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Adjustment Action"));
    QVERIFY(!actionId.isEmpty());
    QVERIFY(layers->createAdjustment(QStringLiteral("invert"), false));
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));

    QStringList commands;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("layer.new.adjustment")});
    QCOMPARE(params.value(QStringLiteral("kind")).toString(), QStringLiteral("invert"));

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayAdjustment"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    layers->setView(view);
    layers->refresh();
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    QCOMPARE(pictura::layers_api::rowCount(*view), 2);
    const pictura::layers_api::LayerRow top = pictura::layers_api::rowAt(*view, 0);
    QVERIFY(top.hasAdjustment);
    QCOMPARE(view->sample_argb(0, 0), 0xff000000u);
}

void ActionsDefaultTest::historySnapshotRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* history = frame.findChild<pictura::HistoryPanel*>(QStringLiteral("historyPanel"));
    QVERIFY(history != nullptr);
    QVERIFY(frame.newDocument(QStringLiteral("RecordSnapshot"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    history->setView(view);
    history->refresh();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Snapshot Action"));
    QVERIFY(!actionId.isEmpty());
    const int before = pictura::history_api::snapshotCount(*view);
    auto* button = history->findChild<QPushButton*>(QStringLiteral("snapshotButton"));
    QVERIFY(button != nullptr);
    QTest::mouseClick(button, Qt::LeftButton);
    QCoreApplication::processEvents();
    QCOMPARE(pictura::history_api::snapshotCount(*view), before + 1);
    const QString recordedLabel = pictura::history_api::snapshotLabel(*view, before);
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));

    QStringList commands;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("panel.history.newSnapshot")});
    QCOMPARE(params.value(QStringLiteral("label")).toString(), recordedLabel);

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplaySnapshot"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    history->setView(view);
    history->refresh();
    const int replayBefore = pictura::history_api::snapshotCount(*view);
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    QCOMPARE(pictura::history_api::snapshotCount(*view), replayBefore + 1);
    QCOMPARE(pictura::history_api::snapshotLabel(*view, replayBefore), recordedLabel);
}

void ActionsDefaultTest::blurToolRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* tools = frame.findChild<pictura::ToolController*>();
    QVERIFY(tools != nullptr);
    auto* blur = tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Blur);
    auto* retouch = tools->optionsFor<pictura::RetouchGroup>(pictura::ToolId::Blur);
    QVERIFY(blur != nullptr && retouch != nullptr);
    blur->setSize(16);
    retouch->set({100, 0, false, true, false});

    QVERIFY(frame.newDocument(QStringLiteral("RecordBlur"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(view->select_rect(20, 20, 24, 24, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    view->deselect();
    frame.setActiveTool(pictura::ToolId::Blur);
    pictura::ImageView* canvas = frame.imageView();
    QVERIFY(canvas != nullptr);
    canvas->actualPixels();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Blur Action"));
    QVERIFY(!actionId.isEmpty());
    canvas->mousePressed(QPointF(8, 32), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(24, 32));
    canvas->mouseMoved(QPointF(40, 32));
    canvas->mouseMoved(QPointF(56, 32));
    canvas->mouseReleased(QPointF(56, 32));
    QCoreApplication::processEvents();
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    const quint32 recordedPixel = view->sample_argb(18, 32);
    QVERIFY2(recordedPixel != 0xffffffffu, "the blur stroke changed the edge pixel");

    QStringList kinds;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            kinds << row.stepKind;
            params = row.params;
        }
    }
    QCOMPARE(kinds, QStringList{QStringLiteral("toolStroke")});
    QCOMPARE(params.value(QStringLiteral("tool")).toString(), QStringLiteral("Blur"));
    const QJsonObject settings = params.value(QStringLiteral("settings")).toObject();
    QCOMPARE(settings.value(QStringLiteral("native_tool")).toString(), QStringLiteral("focus"));
    QCOMPARE(settings.value(QStringLiteral("sharpen")).toBool(), false);

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayBlur"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(view->select_rect(20, 20, 24, 24, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    view->deselect();
    frame.setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    QCOMPARE(view->sample_argb(18, 32), recordedPixel);

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayBlur16"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::create_document(*view, 64, 64, QStringLiteral("rgb"), 16, 0xffffffu, false,
                                     72.0, false));
    QCOMPARE(view->document_depth_bits(), 16);
    frame.setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(!panel->lastErrorForTest().isEmpty(),
             "a Focus stroke recorded on 8-bit is refused on a 16-bit document");
}

void ActionsDefaultTest::gradientRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* tools = frame.findChild<pictura::ToolController*>();
    QVERIFY(tools != nullptr);
    tools->setForeground(Qt::black);
    tools->setBackground(Qt::white);
    QVERIFY(frame.newDocument(QStringLiteral("RecordGradient"), 40, 40, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    frame.setActiveTool(pictura::ToolId::Gradient);
    pictura::ImageView* canvas = frame.imageView();
    QVERIFY(canvas != nullptr);
    canvas->actualPixels();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Gradient Action"));
    QVERIFY(!actionId.isEmpty());
    canvas->mousePressed(QPointF(0, 20), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(39, 20));
    canvas->mouseReleased(QPointF(39, 20));
    QCoreApplication::processEvents();
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    const quint32 recordedPixel = view->sample_argb(20, 20);
    QVERIFY2(recordedPixel != 0xffffffffu, "the gradient changed the canvas");

    QStringList commands;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("tool.gradient")});
    QCOMPARE(params.value(QStringLiteral("x0")).toDouble(), 0.0);
    QCOMPARE(params.value(QStringLiteral("x1")).toDouble(), 39.0);

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayGradient"), 40, 40, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    frame.setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    QCOMPARE(view->sample_argb(20, 20), recordedPixel);
    QCOMPARE(view->sample_argb(0, 20), 0xff000000u);
    QCOMPARE(view->sample_argb(39, 20), 0xffffffffu);
}

void ActionsDefaultTest::paintBucketRecordsAndReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    pictura::ActionsPanel* panel = frame.actionsPanel();
    auto* tools = frame.findChild<pictura::ToolController*>();
    QVERIFY(tools != nullptr);
    const QColor blue(0, 0, 255);
    tools->setForeground(blue);
    auto* bucket = tools->optionsFor<pictura::BucketGroup>(pictura::ToolId::PaintBucket);
    QVERIFY(bucket != nullptr);
    pictura::BucketOptions bucketOptions;
    bucketOptions.fill = 0;
    bucketOptions.pattern = -1;
    bucketOptions.mode = QStringLiteral("normal");
    bucketOptions.opacity = 100;
    bucketOptions.tolerance = 32;
    bucketOptions.antialias = true;
    bucketOptions.contiguous = true;
    bucketOptions.allLayers = false;
    bucket->set(bucketOptions);
    QVERIFY(frame.newDocument(QStringLiteral("RecordBucket"), 40, 40, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(view->select_rect(5, 5, 10, 10, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    view->deselect();
    frame.setActiveTool(pictura::ToolId::PaintBucket);
    pictura::ImageView* canvas = frame.imageView();
    QVERIFY(canvas != nullptr);
    canvas->actualPixels();
    const QString actionId =
        startRecordingAction(QStringLiteral("Record Set"), QStringLiteral("Bucket Action"));
    QVERIFY(!actionId.isEmpty());
    canvas->mousePressed(QPointF(1, 1), Qt::LeftButton, 0);
    canvas->mouseReleased(QPointF(1, 1));
    QCoreApplication::processEvents();
    panel->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QCOMPARE(view->sample_argb(1, 1), blue.rgba());
    QCOMPARE(view->sample_argb(9, 9), 0xff000000u);

    QStringList commands;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params = row.params;
        }
    }
    QCOMPARE(commands, QStringList{QStringLiteral("tool.paintBucket")});
    QCOMPARE(params.value(QStringLiteral("x")).toInt(), 1);
    QCOMPARE(params.value(QStringLiteral("y")).toInt(), 1);
    QCOMPARE(params.value(QStringLiteral("foreground")).toDouble(),
             static_cast<double>(blue.rgba()));

    while (frame.activeDocumentIndex() >= 0) {
        frame.closeDocument(frame.activeDocumentIndex(), false);
    }
    QVERIFY(frame.newDocument(QStringLiteral("ReplayBucket"), 40, 40, QStringLiteral("rgb"), 8,
                              QStringLiteral("white")));
    view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(view->select_rect(5, 5, 10, 10, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, 0xff000000u, -1, QStringLiteral("normal"), 100, false));
    view->deselect();
    tools->setForeground(Qt::red);
    frame.setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    panel->refresh();
    playAction(actionId);
    QVERIFY2(panel->lastErrorForTest().isEmpty(), qPrintable(panel->lastErrorForTest()));
    QCOMPARE(view->sample_argb(1, 1), blue.rgba());
    QCOMPARE(view->sample_argb(9, 9), 0xff000000u);
}

PICTURA_QT_TEST_MAIN(ActionsDefaultTest)
#include "tst_actions_default.moc"
