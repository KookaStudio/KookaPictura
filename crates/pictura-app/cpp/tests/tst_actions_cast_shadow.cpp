// Actions panel checks for the compiled-in Cast Shadow (type) default action.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtWidgets/QApplication>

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

} // namespace

class ActionsCastShadowTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void castShadowDefaultActionExists();
    void oldPalettePicksUpCastShadow();
    void castShadowReplays();

private:
    void playAction(const QString& actionId);
    QString castShadowActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsCastShadowTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsCastShadowTest::cleanup()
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

QString ActionsCastShadowTest::castShadowActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Cast Shadow (type)"));
}

void ActionsCastShadowTest::playAction(const QString& actionId)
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

void ActionsCastShadowTest::castShadowDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = castShadowActionId();
    QVERIFY2(!actionId.isEmpty(), "the Default Actions set ships Cast Shadow (type)");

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
    QCOMPARE(model->rowCount(actionIndex), 9);
    QStringList stepNames;
    for (int row = 0; row < 9; ++row) {
        stepNames << model->index(row, 2, actionIndex).data(Qt::DisplayRole).toString();
    }
    QCOMPARE(stepNames,
             (QStringList{
                 QStringLiteral("Make snapshot"), QStringLiteral("Convert Mode"),
                 QStringLiteral("Rasterize Type Layer"),
                 QStringLiteral("Duplicate current layer"),
                 QStringLiteral("Transform current layer"), QStringLiteral("Fill"),
                 QStringLiteral("Gaussian Blur"), QStringLiteral("Set current layer"),
                 QStringLiteral("Set current layer")}));

    const auto stepIndex = [model, actionIndex](int row) {
        return model->index(row, 0, actionIndex);
    };
    QCOMPARE(paramNamesForStep(model, stepIndex(0)),
             (QStringList{QStringLiteral("From: Current History State"),
                          QStringLiteral("Using: full document")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(1)),
             QStringList{QStringLiteral("To: RGB color mode")});
    QVERIFY(paramNamesForStep(model, stepIndex(2)).isEmpty());
    QCOMPARE(paramNamesForStep(model, stepIndex(3)),
             QStringList{QStringLiteral("Name: “Shadow”")});
    QCOMPARE(paramNamesForStep(model, stepIndex(4)),
             (QStringList{QStringLiteral("Center: side"),
                          QStringLiteral("Translate: 0 Inches, 0 Inches"),
                          QStringLiteral("Height: -55.1%"),
                          QStringLiteral("Distort: 0%, 0.3%")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(5)),
             (QStringList{QStringLiteral("Using: gray"), QStringLiteral("Opacity: 100%"),
                          QStringLiteral("Mode: normal"),
                          QStringLiteral("With Preserve Transparency")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(6)),
             QStringList{QStringLiteral("Radius: 2.8")});
    QCOMPARE(paramNamesForStep(model, stepIndex(7)),
             (QStringList{QStringLiteral("To: layer"), QStringLiteral("Mode: multiply")}));
    QCOMPARE(paramNamesForStep(model, stepIndex(8)),
             (QStringList{QStringLiteral("To: layer"), QStringLiteral("Opacity: 75%")}));
}

void ActionsCastShadowTest::oldPalettePicksUpCastShadow()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 3));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 5;
    QVERIFY(pictura::saveSession(state));

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    pictura::ActionsPanel* panel = window->actionsPanel();
    QVERIFY(panel != nullptr);
    QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                 QStringLiteral("Cast Shadow (type)"))
                 .isEmpty(),
             "an older persisted palette gains Cast Shadow (type)");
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

void ActionsCastShadowTest::castShadowReplays()
{
    pictura::PicturaMainWindow& frame = *window_;
    QVERIFY(frame.newDocument(QStringLiteral("CastShadowReplay"), 240, 240,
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
    const QString typePath = pictura::type_api::commitLayer(
        *view, {QStringLiteral("MMMM"), QStringLiteral("Liberation Sans"), setting, character,
                pictura::type_api::defaultParagraphSetting()});
    QVERIFY2(!typePath.isEmpty(), "type fixture");
    frame.selectLayerPath(typePath);
    frame.refresh();
    QVERIFY(pictura::type_api::readLayer(*view, typePath).isType);

    playAction(castShadowActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));

    const QVector<pictura::layers_api::LayerRow> rows = pictura::layers_api::rows(*view);
    QCOMPARE(rows.size(), 3);
    QCOMPARE(rows[0].name, QStringLiteral("Shadow"));
    QCOMPARE(rows[0].blend, QStringLiteral("mul "));
    QCOMPARE(rows[0].opacity, 191);
    QVERIFY2(!pictura::type_api::readLayer(*view, rows[1].path).isType,
             "the original type layer is rasterized");

    const pictura::transform_api::LayerRect original =
        pictura::transform_api::contentRect(*view, rows[1].path);
    const pictura::transform_api::LayerRect shadow =
        pictura::transform_api::contentRect(*view, rows[0].path);
    QVERIFY2(original.valid && shadow.valid, "both layers keep visible pixels");
    QVERIFY2(shadow.top >= original.top, "the shadow is flipped below the text top");
    QVERIFY2(shadow.bottom > original.bottom + 4, "the shadow extends below the text");
    QVERIFY2(shadow.height() < original.height() + 12,
             "the shadow is shrunk to the recorded height percentage");

    int darkestShadow = 255;
    const int y0 = qMax(shadow.top, original.bottom + 2);
    for (int y = y0; y < shadow.bottom; ++y) {
        for (int x = shadow.left; x < shadow.right; ++x) {
            const uint32_t pixel = view->sample_argb(x, y);
            const uint32_t r = (pixel >> 16) & 0xff;
            const uint32_t g = (pixel >> 8) & 0xff;
            const uint32_t b = pixel & 0xff;
            if (r == g && g == b) {
                darkestShadow = qMin(darkestShadow, int(r));
            }
        }
    }
    QVERIFY2(darkestShadow >= 180 && darkestShadow < 245,
             qPrintable(QStringLiteral("the shadow below the text is gray and softly blurred "
                                       "(darkest %1)")
                            .arg(darkestShadow)));
}

PICTURA_QT_TEST_MAIN(ActionsCastShadowTest)
#include "tst_actions_cast_shadow.moc"
