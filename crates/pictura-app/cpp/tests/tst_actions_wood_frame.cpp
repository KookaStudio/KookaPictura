// Actions panel checks for the compiled-in Wood Frame - 50 pixel default action.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtWidgets/QApplication>

#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "panels/color_panel.h"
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

} // namespace

class ActionsWoodFrameTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void woodFrameDefaultActionExists();
    void oldPalettePicksUpWoodFrame();
    void woodFrameReplays();

private:
    void playAction(const QString& actionId);
    QString woodFrameActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsWoodFrameTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsWoodFrameTest::cleanup()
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

QString ActionsWoodFrameTest::woodFrameActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Wood Frame - 50 pixel"));
}

void ActionsWoodFrameTest::playAction(const QString& actionId)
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

void ActionsWoodFrameTest::woodFrameDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = woodFrameActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Wood Frame - 50 pixel");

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
    QCOMPARE(actions.value(2), QStringLiteral("Wood Frame - 50 pixel"));

    pictura::ActionsTreeModel* model = panel->modelForTest();
    const QModelIndex actionIndex = model->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    QCOMPARE(model->rowCount(actionIndex), 22);
    QStringList stepNames;
    for (int row = 0; row < 22; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{
                 QStringLiteral("Play action “Frame Channel - 50 pixel” of set “Default Actions”"),
                 QStringLiteral("Make layer"), QStringLiteral("Set Foreground Color"),
                 QStringLiteral("Fill"), QStringLiteral("Add Noise"), QStringLiteral("Motion Blur"),
                 QStringLiteral("Set Layer Styles of current layer"),
                 QStringLiteral("Set Selection"), QStringLiteral("Select forward layer"),
                 QStringLiteral("Fill"), QStringLiteral("Layer Via Copy"),
                 QStringLiteral("Set Layer Styles of current layer"),
                 QStringLiteral("Set Selection"),
                 QStringLiteral("Add channel “photo edge”"), QStringLiteral("Crop"),
                 QStringLiteral("Delete channel “Frame Edge”"),
                 QStringLiteral("Delete channel “new edge 4”"),
                 QStringLiteral("Delete channel “new edge 3”"),
                 QStringLiteral("Delete channel “new edge 2”"),
                 QStringLiteral("Delete channel “new edge 1”"),
                 QStringLiteral("Delete channel “photo edge”"),
                 QStringLiteral("Set Selection")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QVERIFY(paramNamesForStep(model, stepIndex(0)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             (QStringList{QStringLiteral("Using: layer"),
                          QStringLiteral("Name: “Frame”")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(2)),
             (QStringList{QStringLiteral("To: CMYK color"),
                          QStringLiteral("Cyan: 18.82"),
                          QStringLiteral("Magenta: 27.84"),
                          QStringLiteral("Yellow: 37.65"),
                          QStringLiteral("Black: 31.369")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(3)),
             (QStringList{QStringLiteral("Using: foreground color"),
                          QStringLiteral("Opacity: 100%"),
                          QStringLiteral("Mode: normal")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(4)),
             (QStringList{QStringLiteral("Amount: 30"),
                          QStringLiteral("Distribution: gaussian"),
                          QStringLiteral("With Monochromatic")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(5)),
             (QStringList{QStringLiteral("Angle: 0"),
                          QStringLiteral("Distance: 10")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(6)),
             (QStringList{QStringLiteral("To: layer styles"),
                          QStringLiteral("Global Angle: -55°"),
                          QStringLiteral("Bevel & Emboss: bevel & emboss"),
                          QStringLiteral("Highlight Opacity: 55%"),
                          QStringLiteral("Shadow Opacity: 40%"),
                          QStringLiteral("Style: inner bevel"),
                          QStringLiteral("Depth: 15 pixels"),
                          QStringLiteral("Size: 8 pixels")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(7)),
             QStringList{QStringLiteral("To: channel “photo edge”")});
    QVERIFY(paramNamesForStep(model, stepIndex(8)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(9)),
             (QStringList{QStringLiteral("Using: gray"),
                          QStringLiteral("Opacity: 1%"),
                          QStringLiteral("Mode: normal")}));
    QVERIFY(paramNamesForStep(model, stepIndex(10)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(11)),
             (QStringList{QStringLiteral("To: layer styles"),
                          QStringLiteral("Inner Shadow: inner shadow"),
                          QStringLiteral("Distance: 10 pixels"),
                          QStringLiteral("Size: 40 pixels")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(12)),
             QStringList{QStringLiteral("To: channel “Frame Edge”")});
    QCOMPARE(paramNamesForStep(model, stepIndex(13)),
             QStringList{QStringLiteral("To: Selection")});
    QVERIFY(paramNamesForStep(model, stepIndex(14)).isEmpty());
    QVERIFY(paramNamesForStep(model, stepIndex(15)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(21)),
             QStringList{QStringLiteral("To: none")});
}

void ActionsWoodFrameTest::oldPalettePicksUpWoodFrame()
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
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 4;
    QVERIFY(pictura::saveSession(state));

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel != nullptr);
    QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                 QStringLiteral("Wood Frame - 50 pixel"))
                 .isEmpty(),
             "an older persisted palette gains Wood Frame - 50 pixel");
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

void ActionsWoodFrameTest::woodFrameReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("WoodFrameReplay"), 100, 100,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xffff0000u, -1, QStringLiteral("normal"), 100, false));

    QString stopMessage;
    bool stopAllowContinue = false;
    frame.actionsPanel()->setStopHandlerForTest(
        [&](const QString& message, bool allowContinue) {
            stopMessage = message;
            stopAllowContinue = allowContinue;
            return true;
        });
    playAction(woodFrameActionId());
    frame.actionsPanel()->setStopHandlerForTest({});
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    QCOMPARE(stopMessage,
             QStringLiteral("Image size must be a minimum of 100 pixels wide and tall."));
    QVERIFY2(stopAllowContinue, "the nested Stop step allows Continue");

    QCOMPARE(view->document_width(), 200);
    QCOMPARE(view->document_height(), 200);
    QVERIFY2(!view->has_selection(), "the final Set Selection none clears the selection");
    QVERIFY2(pictura::channels_alpha_names(*view).isEmpty(),
             "every temporary alpha channel is deleted");

    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 3);
    QCOMPARE(rows[0].name, QStringLiteral("Frame"));
    QVERIFY2(rows[1].name.contains(QStringLiteral("copy")),
             "the copied image layer sits below the frame");
    QVERIFY2(rows[2].name != QStringLiteral("Frame"),
             "the original layer stays at the bottom");
    QCOMPARE(pictura::layer_style_value(*view, rows[0].path, QStringLiteral("bevel.on")),
             1.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[0].path, QStringLiteral("bevel.style")),
             1.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[0].path, QStringLiteral("bevel.depth")),
             15.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[0].path, QStringLiteral("bevel.size")),
             8.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[0].path,
                                        QStringLiteral("bevel.highlightOpacity")),
             55.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[0].path,
                                        QStringLiteral("bevel.shadowOpacity")),
             40.0);
    QCOMPARE(pictura::layer_style_global_angle(*view), 305.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[1].path,
                                        QStringLiteral("innerShadow.on")),
             1.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[1].path,
                                        QStringLiteral("innerShadow.distance")),
             10.0);
    QCOMPARE(pictura::layer_style_value(*view, rows[1].path,
                                        QStringLiteral("innerShadow.size")),
             40.0);

    auto* colors = frame.findChild<pictura::ColorState*>();
    QVERIFY(colors != nullptr);
    const uint32_t expected = pictura::picker_rgb(19, 28, 38, 31);
    QCOMPARE(colors->foreground(),
             QColor(int((expected >> 16) & 0xff), int((expected >> 8) & 0xff),
                    int(expected & 0xff)));
}

PICTURA_QT_TEST_MAIN(ActionsWoodFrameTest)
#include "tst_actions_wood_frame.moc"
