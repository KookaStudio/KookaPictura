// Actions panel checks for the compiled-in Water Reflection (type) default action.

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
#include "api/transform_api.h"
#include "api/type_api.h"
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

class ActionsWaterReflectionTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void waterReflectionDefaultActionExists();
    void oldPalettePicksUpWaterReflection();
    void waterReflectionReplays();
    void hueSaturationReplayDesaturates();

private:
    void playAction(const QString& actionId);
    QString waterReflectionActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsWaterReflectionTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsWaterReflectionTest::cleanup()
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

QString ActionsWaterReflectionTest::waterReflectionActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Water Reflection (type)"));
}

void ActionsWaterReflectionTest::playAction(const QString& actionId)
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

void ActionsWaterReflectionTest::waterReflectionDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = waterReflectionActionId();
    QVERIFY2(!actionId.isEmpty(),
             "the Default Actions set ships Water Reflection (type)");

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
    QCOMPARE(model->rowCount(actionIndex), 8);
    QStringList stepNames;
    for (int row = 0; row < 8; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{
                 QStringLiteral("Make snapshot"), QStringLiteral("Convert Mode"),
                 QStringLiteral("Duplicate current layer"),
                 QStringLiteral("Transform current layer"), QStringLiteral("Ripple"),
                 QStringLiteral("Motion Blur"), QStringLiteral("Hue/Saturation"),
                 QStringLiteral("Set current layer")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             (QStringList{QStringLiteral("To: RGB color mode"),
                          QStringLiteral("Rasterize Type Layer")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(2)),
             QStringList{QStringLiteral("Name: “reflection”")});
    QCOMPARE(paramNamesForStep(model, stepIndex(3)),
             (QStringList{QStringLiteral("Center: side"),
                          QStringLiteral("Translate: 0 Inches, 0 Inches"),
                          QStringLiteral("Height: -59.1%"),
                          QStringLiteral("Distort: 0%, 0.2%")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(4)),
             (QStringList{QStringLiteral("Amount: 351"), QStringLiteral("Size: Small")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(5)),
             (QStringList{QStringLiteral("Angle: 0"), QStringLiteral("Distance: 15")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(6)),
             (QStringList{QStringLiteral("Without Colorize"),
                          QStringLiteral("Adjustment: hue/saturation adjustment list"),
                          QStringLiteral("hue/saturation adjustment"), QStringLiteral("Hue: 0"),
                          QStringLiteral("Saturation: -20"), QStringLiteral("Lightness: 0")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(7)),
             (QStringList{QStringLiteral("To: layer"), QStringLiteral("Opacity: 65%")}));
}

void ActionsWaterReflectionTest::oldPalettePicksUpWaterReflection()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 4));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 6;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Water Reflection (type)"))
                     .isEmpty(),
                 "an older persisted palette gains Water Reflection (type)");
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
                                                QStringLiteral("Water Reflection (type)"));
    QVERIFY2(!actionId.isEmpty(), "the persisted palette keeps Water Reflection (type)");
    QString hueSaturationCommand;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId
            && row.name == QStringLiteral("Hue/Saturation")) {
            hueSaturationCommand = row.commandId;
        }
    }
    QCOMPARE(hueSaturationCommand, QStringLiteral("image.adjustments.huesaturation"));
}

void ActionsWaterReflectionTest::waterReflectionReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("WaterReflectionReplay"), 240, 240,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    pictura::TypeSetting setting{};
    setting.x = 30.0;
    setting.y = 120.0;
    setting.xx = 1.0;
    setting.yy = 1.0;
    pictura::CharacterSetting character = pictura::type_api::defaultCharacterSetting();
    character.size = 40.0;
    character.color = 0xffff0000u;
    const QString typePath = pictura::type_api::commitLayer(
        *view, {QStringLiteral("MMMM"), QStringLiteral("Liberation Sans"), setting, character,
                pictura::type_api::defaultParagraphSetting()});
    QVERIFY2(!typePath.isEmpty(), "type fixture");
    frame.selectLayerPath(typePath);
    frame.refresh();
    QVERIFY(pictura::type_api::readLayer(*view, typePath).isType);

    const int historyBefore = view->history_count();
    playAction(waterReflectionActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    QStringList history;
    for (int i = historyBefore; i < view->history_count(); ++i) {
        history << view->history_label(i);
    }
    QVERIFY2(history.count(QStringLiteral("Filter")) >= 2,
             "Ripple and Motion Blur replay");
    QVERIFY2(history.contains(QStringLiteral("Hue/Saturation")), "Hue/Saturation replays");

    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 3);
    QCOMPARE(rows[0].name, QStringLiteral("reflection"));
    QCOMPARE(rows[0].opacity, 166);
    QVERIFY2(!pictura::type_api::readLayer(*view, rows[1].path).isType,
             "the original type layer is rasterized");

    const pictura::transform_api::LayerRect original =
        pictura::transform_api::contentRect(*view, rows[1].path);
    const pictura::transform_api::LayerRect reflection =
        pictura::transform_api::contentRect(*view, rows[0].path);
    QVERIFY2(original.valid && reflection.valid, "both layers keep visible pixels");
    QVERIFY2(reflection.top >= original.top, "the reflection is flipped below the text top");
    QVERIFY2(reflection.bottom > original.bottom + 4,
             "the reflection extends below the text");
    QVERIFY2(reflection.height() < original.height() + 16,
             "the reflection is shrunk to the recorded height percentage");

    int reddish = 0;
    const int y0 = qMax(reflection.top, original.bottom + 2);
    for (int y = y0; y < reflection.bottom; ++y) {
        for (int x = reflection.left; x < reflection.right; ++x) {
            const uint32_t pixel = view->sample_argb(x, y);
            const int r = int((pixel >> 16) & 0xff);
            const int g = int((pixel >> 8) & 0xff);
            const int b = int(pixel & 0xff);
            if (r > g + 20 && qAbs(g - b) <= 2) {
                ++reddish;
            }
        }
    }
    QVERIFY2(reddish > 0, "the reflection below the text keeps its desaturated red pixels");
}

void ActionsWaterReflectionTest::hueSaturationReplayDesaturates()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("HueSaturationReplay"), 32, 32,
                              QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = frame.activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::edit_fill(*view, 0xffff0000u, -1, QStringLiteral("normal"), 100, false));
    const auto hslSaturation = [](uint32_t pixel) {
        const double r = double((pixel >> 16) & 0xff) / 255.0;
        const double g = double((pixel >> 8) & 0xff) / 255.0;
        const double b = double(pixel & 0xff) / 255.0;
        const double high = qMax(r, qMax(g, b));
        const double low = qMin(r, qMin(g, b));
        const double lightness = (high + low) / 2.0;
        if (high <= low) {
            return 0.0;
        }
        return lightness > 0.5 ? (high - low) / (2.0 - high - low)
                               : (high - low) / (high + low);
    };
    const uint32_t before = view->sample_argb(16, 16);

    pictura::CommandParams params;
    params.values.insert(QStringLiteral("colorize"), false);
    params.values.insert(QStringLiteral("hue"), 0);
    params.values.insert(QStringLiteral("saturation"), -20);
    params.values.insert(QStringLiteral("lightness"), 0);
    QVERIFY2(frame.registry()->executeRecorded(
                 QStringLiteral("image.adjustments.huesaturation"), params),
             qPrintable(frame.registry()->lastError()));

    const uint32_t after = view->sample_argb(16, 16);
    const double beforeSaturation = hslSaturation(before);
    const double afterSaturation = hslSaturation(after);
    QVERIFY2(afterSaturation < beforeSaturation - 0.1
                 && afterSaturation > beforeSaturation - 0.35,
             qPrintable(QStringLiteral("red desaturates by 20%% (before %1, after %2)")
                            .arg(beforeSaturation)
                            .arg(afterSaturation)));
}

PICTURA_QT_TEST_MAIN(ActionsWaterReflectionTest)
#include "tst_actions_water_reflection.moc"
