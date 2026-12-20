// Actions panel checks for the compiled-in Gradient Map default action.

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
#include "api/filters_bridge.h"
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

::rust::Slice<const std::uint8_t> byteSlice(const QByteArray& bytes)
{
    return {reinterpret_cast<const std::uint8_t*>(bytes.constData()),
            std::size_t(bytes.size())};
}

} // namespace

class ActionsGradientMapTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void gradientMapDefaultActionExists();
    void oldPalettePicksUpGradientMap();
    void gradientMapReplays();

private:
    void playAction(const QString& actionId);
    QString gradientMapActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsGradientMapTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsGradientMapTest::cleanup()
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

QString ActionsGradientMapTest::gradientMapActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Gradient Map"));
}

void ActionsGradientMapTest::playAction(const QString& actionId)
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

void ActionsGradientMapTest::gradientMapDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = gradientMapActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Gradient Map");

    const QStringList actions = defaultActionNames(panel);
    QCOMPARE(actions.value(9), QStringLiteral("Save as Photoshop PDF"));
    QCOMPARE(actions.value(10), QStringLiteral("Gradient Map"));
    QCOMPARE(actions.value(11), QStringLiteral("Duplicate Layer"));

    pictura::ActionsTreeModel* model = panel->modelForTest();
    const QModelIndex actionIndex = model->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    QCOMPARE(model->rowCount(actionIndex), 4);
    QStringList stepNames;
    for (int row = 0; row < 4; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{QStringLiteral("Make snapshot"), QStringLiteral("Convert Mode"),
                          QStringLiteral("Make adjustment layer"),
                          QStringLiteral("Set current layer")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             QStringList{QStringLiteral("To: RGB color mode")});
    QCOMPARE(paramNamesForStep(model, stepIndex(2)),
             (QStringList{
                 QStringLiteral("Using: adjustment layer"),
                 QStringLiteral("Opacity: 70%"),
                 QStringLiteral("Type: gradient map"),
                 QStringLiteral("With: gradient"),
                 QStringLiteral("Name: “Blue, Red, Yellow”"),
                 QStringLiteral("Form: custom stops"),
                 QStringLiteral("Interpolation: 4096"),
                 QStringLiteral("Colors: color stop list"),
                 QStringLiteral("color stop: Location: 0, Midpoint: 50, Color: #0700b2"),
                 QStringLiteral("color stop: Location: 2048, Midpoint: 50, Color: #ff0000"),
                 QStringLiteral("color stop: Location: 4096, Midpoint: 50, Color: #fffc00"),
                 QStringLiteral("Transparency: transparency stop list"),
                 QStringLiteral(
                     "transparency stop: Opacity: 100%, Location: 0, Midpoint: 50"),
                 QStringLiteral(
                     "transparency stop: Opacity: 100%, Location: 4096, Midpoint: 50")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(3)),
             (QStringList{QStringLiteral("To: layer"), QStringLiteral("Mode: overlay")}));

    QStringList commands;
    QList<QJsonObject> params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commands << row.commandId;
            params << row.params;
        }
    }
    QCOMPARE(commands,
             (QStringList{QStringLiteral("panel.history.newSnapshot"),
                          QStringLiteral("image.mode.rgb.color"),
                          QStringLiteral("layer.new.adjustment"),
                          QStringLiteral("layer.blend.mode")}));
    QCOMPARE(params.at(2).value(QStringLiteral("kind")).toString(),
             QStringLiteral("gradient-map"));
    QCOMPARE(params.at(2).value(QStringLiteral("opacity")).toInt(), 179);
    QCOMPARE(params.at(2).value(QStringLiteral("stops")).toString(),
             QStringLiteral("0:0700b2 2048:ff0000 4096:fffc00"));
    QCOMPARE(params.at(3).value(QStringLiteral("blend")).toString(),
             QStringLiteral("over"));
}

void ActionsGradientMapTest::oldPalettePicksUpGradientMap()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 10));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 12;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Gradient Map"))
                     .isEmpty(),
                 "an older persisted palette gains Gradient Map");
        const QStringList actions = defaultActionNames(panel);
        QCOMPARE(actions.value(9), QStringLiteral("Save as Photoshop PDF"));
        QCOMPARE(actions.value(10), QStringLiteral("Gradient Map"));
        QCOMPARE(actions.value(11), QStringLiteral("Duplicate Layer"));
        panel->persistNowForTest();
        QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
    }

    auto reopened = pictura::test::makeMainWindow();
    QVERIFY(reopened != nullptr);
    QVERIFY2(!reopened->actionsPanel()
                 ->actionIdFor(QStringLiteral("Default Actions"),
                               QStringLiteral("Gradient Map"))
                 .isEmpty(),
             "the persisted palette keeps Gradient Map");
}

void ActionsGradientMapTest::gradientMapReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("GradientMapReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xff808080u, -1, QStringLiteral("normal"), 100, false));

    const int historyBefore = view->history_count();
    playAction(gradientMapActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QStringList history;
    for (int i = historyBefore; i < view->history_count(); ++i) {
        history << view->history_label(i);
    }
    QVERIFY2(history.contains(QStringLiteral("Adjustment")),
             "the Gradient Map adjustment layer replays");

    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 2);
    const pictura::layers_api::LayerRow top = rows.at(0);
    QVERIFY(top.hasAdjustment);
    QCOMPARE(top.adjustmentKind, QStringLiteral("gradient-map"));
    QCOMPARE(top.name, QStringLiteral("Gradient Map"));
    QCOMPARE(top.blend, QStringLiteral("over"));
    QCOMPARE(top.opacity, 179);

    const ::rust::Vec<std::uint8_t> block = pictura::adjustment_block(*view, top.path);
    QVERIFY(!block.empty());
    const QByteArray bytes(reinterpret_cast<const char*>(block.data()), qsizetype(block.size()));
    QCOMPARE(QString(pictura::gradient_map_stops(byteSlice(bytes))),
             QStringLiteral("0:0700b2 2048:ff0000 4096:fffc00"));
    QVERIFY(!pictura::gradient_map_reverse(byteSlice(bytes)));

    const uint32_t pixel = view->sample_argb(16, 16);
    const int r = int((pixel >> 16) & 0xff);
    const int g = int((pixel >> 8) & 0xff);
    const int b = int(pixel & 0xff);
    QVERIFY2(r > g && r > b, "the overlay gradient map tints the gray pixel red");
}

PICTURA_QT_TEST_MAIN(ActionsGradientMapTest)
#include "tst_actions_gradient_map.moc"
