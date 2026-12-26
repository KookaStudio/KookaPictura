// Actions recording/playback for the toolbar's painting, stamp, eraser, and
// fill tools.

#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_api.h"
#include "api/view_bridge.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "panels/actions_tree_params.h"
#include "selftest_paint_fixture.h"
#include "tool_options.h"
#include "tools.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtGui/QColor>
#include <QtGui/QPainter>

#include "qt_test_support.h"

namespace {
using paint_fixture::Fixture;

QStringList stepsForAction(pictura::ActionsPanel* panel, const QString& actionId)
{
    QStringList steps;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            steps << (row.stepKind == QLatin1String("toolStroke") ? row.params.value(QStringLiteral("tool")).toString()
                                                                   : row.commandId);
        }
    }
    return steps;
}

QImage cloneSeed()
{
    QImage seed(60, 20, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(0, 0, 30, 20, QColor(220, 30, 30));
    return seed;
}

QImage whiteSeed()
{
    QImage seed(60, 20, QImage::Format_RGB32);
    seed.fill(Qt::white);
    return seed;
}
} // namespace

class ActionsToolsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void colorReplacementRecordsAndReplays();
    void mixerBrushRecordsAndReplays();
    void cloneStampRecordsAndReplays();
    void externalCloneRefusesReplay();
    void patternStampRecordsAndReplays_data();
    void patternStampRecordsAndReplays();
    void historyBrushRecordsAndReplays();
    void artHistoryBrushRecordsAndReplays();
    void eraserRecordsAndReplays();
    void backgroundEraserRecordsAndReplays();
    void magicEraserRecordsAndReplays();
    void moveRecordsAndReplays();
    void multiLayerMoveReplays();
    void multiLayerDuplicateReplays();
    void singlePathMoveStepReplays();
    void multiLayerMoveNeedsEveryLayer();
    void multiLayerMoveIgnoresTheMaskTarget();
    void maskDragRecordsOnlyItsLayer();
    void multiLayerMoveStepListsItsLayers();
    void marqueeRecordsAndReplays();
    void lassoRecordsAndReplays();
    void magicWandRecordsAndReplays();
    void quickSelectionRecordsAndReplays();
    void perspectiveCropRecordsAndReplays();
    void spotHealingRecordsAndReplays();
    void healingBrushRecordsAndReplays();
    void patchRecordsAndReplays();
    void contentAwareMoveRecordsAndReplays();
    void redEyeRecordsAndReplays();

private:
    QString startRecordingAction(const QString& setName, const QString& actionName);
    void stopRecording();
    void playAction(const QString& actionId);
    QString setIdFor(const QString& name) const;
    pictura::PictureView* newSquaresDocument(int layers);
    QString recordSquaresDrag(const QString& actionName, Qt::KeyboardModifiers modifiers);
    QString recordMoveStep(const QString& actionName, QJsonObject layers);
    // The parameters of an action's step, empty unless it has exactly one.
    QJsonObject onlyStepParams(const QString& actionId) const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsToolsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsToolsTest::cleanup()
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

QString ActionsToolsTest::setIdFor(const QString& name) const
{
    for (const pictura::ActionNodeRow& row : window_->actionsPanel()->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindSet() && row.name == name) {
            return row.id;
        }
    }
    return {};
}

QString ActionsToolsTest::startRecordingAction(const QString& setName, const QString& actionName)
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

void ActionsToolsTest::stopRecording()
{
    QCoreApplication::processEvents();
    window_->actionsPanel()->performPanelMenuAction(QStringLiteral("actions.toggleRecording"));
    QVERIFY(!window_->actionsPanel()->engineForTest()->isRecording());
}

void ActionsToolsTest::playAction(const QString& actionId)
{
    QVERIFY(!actionId.isEmpty());
    QVERIFY2(window_->actionsPanel()->playActionForTest(actionId),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    int guard = 0;
    while (window_->actionsPanel()->isPlaying() && guard++ < 100) {
        window_->actionsPanel()->advancePlaybackForTest();
    }
    QVERIFY2(!window_->actionsPanel()->isPlaying(), "playback should finish");
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
}

void ActionsToolsTest::colorReplacementRecordsAndReplays()
{
    QImage seed(60, 20, QImage::Format_RGB32);
    seed.fill(QColor(220, 220, 40));
    QPainter(&seed).fillRect(0, 0, 30, 20, QColor(40, 40, 200));
    quint32 recorded = 0;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_color_replacement"));
        QVERIFY2(f.ok(), "fixture");
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(10);
        f.tools->setForeground(QColor(40, 200, 40));
        window_->setActiveTool(pictura::ToolId::ColorReplacement);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Color Replacement Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(8, 10), QPointF(14, 10), QPointF(20, 10)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Color Replacement Tool")});
        recorded = f.view->sample_argb(14, 10);
        QVERIFY(qGreen(recorded) > qRed(recorded) + 20);
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_color_replacement_replay"));
        QVERIFY2(f.ok(), "fixture");
        f.tools->setForeground(Qt::magenta);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(14, 10), recorded);
    }
}

void ActionsToolsTest::mixerBrushRecordsAndReplays()
{
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(12);
        auto* mixer = f.tools->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
        pictura::MixerOptions o = mixer->get();
        o.wet = 100;
        o.load = 100;
        o.mix = 0;
        o.flow = 100;
        o.reservoir = QColor(0, 0, 255);
        mixer->set(o);
    };
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_mixer"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::MixerBrush);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Mixer Brush Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(10, 10), QPointF(20, 10), QPointF(30, 10)});
        QVERIFY2(f.view->sample_argb(20, 10) != 0xffffffffu, "mixer changed the pixel");
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Mixer Brush Tool")});
        recorded = f.view->sample_argb(20, 10);
        QVERIFY(recorded != 0xffffffffu);
    }
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_mixer_replay"));
        QVERIFY2(f.ok(), "fixture");
        auto* mixer = f.tools->optionsFor<pictura::MixerGroup>(pictura::ToolId::MixerBrush);
        pictura::MixerOptions o = mixer->get();
        o.reservoir = QColor(Qt::red);
        o.wet = 0;
        mixer->set(o);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::MixerBrush)->setSize(4);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(20, 10), recorded);
    }
}

void ActionsToolsTest::cloneStampRecordsAndReplays()
{
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::CloneStamp)->setSize(12);
        auto* clone = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
        clone->setSample(*f.view, QPoint(10, 10));
    };
    {
        Fixture f(*window_, cloneSeed(), QStringLiteral("actions_clone"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Clone Stamp Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(45, 10), QPointF(45, 12)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Clone Stamp")});
        recorded = f.view->sample_argb(45, 10);
        QVERIFY(recorded != 0xffffffffu);
    }
    {
        Fixture f(*window_, cloneSeed(), QStringLiteral("actions_clone_replay"));
        QVERIFY2(f.ok(), "fixture");
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::CloneStamp)->setSize(4);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(45, 10), recorded);
    }
}

void ActionsToolsTest::externalCloneRefusesReplay()
{
    QString actionId;
    {
        Fixture donor(*window_, cloneSeed(), QStringLiteral("actions_clone_donor"));
        QVERIFY(donor.ok());
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        donor.drag({QPointF(10, 10)}, Qt::AltModifier);
        Fixture target(*window_, whiteSeed(), QStringLiteral("actions_clone_target"));
        QVERIFY(target.ok());
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("External Clone Stamp"));
        QVERIFY(!actionId.isEmpty());
        target.drag({QPointF(45, 10), QPointF(45, 12)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Clone Stamp")});
        QVERIFY(target.view->sample_argb(45, 10) != 0xffffffffu);
    }
    Fixture replay(*window_, cloneSeed(), QStringLiteral("actions_external_replay"));
    QVERIFY(replay.ok());
    const int history = replay.view->history_index();
    auto* panel = window_->actionsPanel();
    panel->playActionForTest(actionId);
    for (int guard = 0; panel->isPlaying() && guard < 100; ++guard) {
        panel->advancePlaybackForTest();
    }
    QVERIFY(!panel->lastErrorForTest().isEmpty());
    QCOMPARE(replay.view->history_index(), history);
    QCOMPARE(replay.view->sample_argb(45, 10), qRgb(255, 255, 255));
}

void ActionsToolsTest::patternStampRecordsAndReplays_data()
{
    QTest::addColumn<bool>("impressionist");
    QTest::newRow("plain") << false;
    QTest::newRow("impressionist") << true;
}

void ActionsToolsTest::patternStampRecordsAndReplays()
{
    QFETCH(bool, impressionist);
    const auto seam = [](const Fixture& f) {
        QList<quint32> pixels;
        for (int y = 6; y <= 14; ++y)
            for (int x = 26; x <= 38; ++x)
                pixels.append(f.view->sample_argb(x, y));
        return pixels;
    };
    QList<quint32> recordedSeam;
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [impressionist](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::PatternStamp)->setSize(16);
        auto* stamp = f.tools->optionsFor<pictura::StampGroup>(pictura::ToolId::PatternStamp);
        pictura::StampOptions o = stamp->get();
        o.pattern = 0;
        o.patternPreset.clear();
        o.patternAligned = true;
        o.impressionist = impressionist;
        stamp->set(o);
    };
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_pattern"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::PatternStamp);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        impressionist ? QStringLiteral("Impressionist Action")
                                                      : QStringLiteral("Pattern Stamp Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(15, 10), QPointF(40, 10)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Pattern Stamp")});
        recordedSeam = seam(f);
        recorded = f.view->sample_argb(20, 10);
        QVERIFY(recorded != 0xffffffffu);
    }
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_pattern_replay"));
        QVERIFY2(f.ok(), "fixture");
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::PatternStamp)->setSize(4);
        window_->setActiveTool(pictura::ToolId::Move);
        f.tools->optionsFor<pictura::StampGroup>(pictura::ToolId::PatternStamp)->set({});
        playAction(actionId);
        QCOMPARE(seam(f), recordedSeam);
        QCOMPARE(f.view->sample_argb(20, 10), recorded);
    }
}

void ActionsToolsTest::historyBrushRecordsAndReplays()
{
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(30);
        f.tools->setForeground(Qt::black);
        f.frame.setActiveTool(pictura::ToolId::Brush);
        f.drag({QPointF(30, 10), QPointF(31, 10)});
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HistoryBrush)->setSize(12);
    };
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_history"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::HistoryBrush);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("History Brush Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(20, 10), QPointF(40, 10)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("History Brush")});
        recorded = f.view->sample_argb(30, 10);
        QCOMPARE(recorded, 0xffffffffu);
    }
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_history_replay"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HistoryBrush)->setSize(4);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(30, 10), recorded);
    }
}

void ActionsToolsTest::artHistoryBrushRecordsAndReplays()
{
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->setForeground(Qt::white);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(100);
        f.frame.setActiveTool(pictura::ToolId::Brush);
        f.drag({QPointF(30, 10), QPointF(31, 10)});
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::ArtHistoryBrush)->setSize(4);
        auto* art = f.tools->optionsFor<pictura::ArtHistoryGroup>(pictura::ToolId::ArtHistoryBrush);
        pictura::ArtHistoryOptions o = art->get();
        o.style = 0;
        o.area = 50;
        o.tolerance = 0;
        art->set(o);
    };
    QImage seed(60, 20, QImage::Format_RGB32);
    seed.fill(Qt::red);
    {
        Fixture f(*window_, seed, QStringLiteral("actions_art_history"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::ArtHistoryBrush);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Art History Brush Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(20, 10), QPointF(40, 10)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Art History Brush")});
        recorded = f.view->sample_argb(30, 10);
        QVERIFY(recorded != 0xffffffffu);
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_art_history_replay"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::ArtHistoryBrush)->setSize(2);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(30, 10), recorded);
    }
}

void ActionsToolsTest::eraserRecordsAndReplays()
{
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        if (f.view->layer_kind(0) == QStringLiteral("background")) {
            QVERIFY(f.view->layer_from_background(QStringLiteral("0")));
        }
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Eraser)->setSize(12);
    };
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_eraser"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::Eraser);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Eraser Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(10, 10), QPointF(30, 10)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Eraser")});
        recorded = f.view->sample_argb(20, 10);
        QCOMPARE(qAlpha(recorded), 0);
    }
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_eraser_replay"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Eraser)->setSize(4);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(20, 10), recorded);
    }
}

void ActionsToolsTest::backgroundEraserRecordsAndReplays()
{
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::BackgroundEraser)->setSize(12);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::BackgroundEraser)->setHardness(100);
        auto* group = f.tools->optionsFor<pictura::BackgroundEraseGroup>(
            pictura::ToolId::BackgroundEraser);
        pictura::BackgroundEraseOptions o = group->get();
        o.sampling = 0;
        o.limits = 1;
        o.tolerance = 50;
        o.protectForeground = false;
        o.sizeControl = 0;
        o.toleranceControl = 0;
        group->set(o);
    };
    {
        Fixture f(*window_, cloneSeed(), QStringLiteral("actions_background_eraser"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::BackgroundEraser);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Background Eraser Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(10, 10), QPointF(20, 10)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("Background Eraser")});
        recorded = f.view->sample_argb(15, 10);
        QVERIFY(recorded != QColor(220, 30, 30).rgba());
    }
    {
        Fixture f(*window_, cloneSeed(), QStringLiteral("actions_background_eraser_replay"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::BackgroundEraser)->setSize(4);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(15, 10), recorded);
    }
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    QVERIFY(window_->newDocument(QStringLiteral("actions_background_eraser_32"), 60, 20,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    QVERIFY(pictura::create_document(*view, 60, 20, QStringLiteral("rgb"), 32, 0xffffffu, false,
                                     72.0, false));
    QCOMPARE(view->document_depth_bits(), 32);
    window_->setActiveTool(pictura::ToolId::Move);
    window_->actionsPanel()->refresh();
    QVERIFY(window_->actionsPanel()->playActionForTest(actionId));
    int guard = 0;
    while (window_->actionsPanel()->isPlaying() && guard++ < 100) {
        window_->actionsPanel()->advancePlaybackForTest();
    }
    QVERIFY(!window_->actionsPanel()->isPlaying());
    QVERIFY2(!window_->actionsPanel()->lastErrorForTest().isEmpty(),
             "a Background Eraser stroke is refused on a 32-bit document");
}

void ActionsToolsTest::magicEraserRecordsAndReplays()
{
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(15, 15, 10, 10, Qt::red);
    quint32 recorded = 0;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_magic_eraser"));
        QVERIFY2(f.ok(), "fixture");
        auto* group = f.tools->optionsFor<pictura::MagicEraseGroup>(pictura::ToolId::MagicEraser);
        pictura::MagicEraseOptions o = group->get();
        o.tolerance = 32;
        o.antialias = true;
        o.contiguous = true;
        o.sampleAllLayers = false;
        o.opacity = 100;
        group->set(o);
        window_->setActiveTool(pictura::ToolId::MagicEraser);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Magic Eraser Action"));
        QVERIFY(!actionId.isEmpty());
        f.canvas->mousePressed(QPointF(1, 1), Qt::LeftButton, 0);
        f.canvas->mouseReleased(QPointF(1, 1));
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.magicEraser")});
        recorded = f.view->sample_argb(1, 1);
        QCOMPARE(qAlpha(recorded), 0);
        QCOMPARE(f.view->sample_argb(20, 20), QColor(Qt::red).rgba());
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_magic_eraser_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(1, 1), recorded);
        QCOMPARE(f.view->sample_argb(20, 20), QColor(Qt::red).rgba());
    }
}

namespace {
QString selectionState(pictura::PictureView* view, int x, int y)
{
    return QStringLiteral("%1:%2")
        .arg(view->has_selection() ? 1 : 0)
        .arg(view->selection_coverage(x, y) > 0.0 ? 1 : 0);
}
} // namespace

void ActionsToolsTest::moveRecordsAndReplays()
{
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(10, 10, 10, 10, Qt::red);
    quint32 recorded = 0;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_move"));
        QVERIFY2(f.ok(), "fixture");
        if (f.view->layer_kind(0) == QStringLiteral("background")) {
            QVERIFY(f.view->layer_from_background(QStringLiteral("0")));
        }
        window_->setActiveTool(pictura::ToolId::Move);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Move Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(15, 15), QPointF(25, 15)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.move")});
        recorded = f.view->sample_argb(25, 15);
        QCOMPARE(recorded, QColor(Qt::red).rgba());
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_move_replay"));
        QVERIFY2(f.ok(), "fixture");
        if (f.view->layer_kind(0) == QStringLiteral("background")) {
            QVERIFY(f.view->layer_from_background(QStringLiteral("0")));
        }
        window_->setActiveTool(pictura::ToolId::Brush);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(25, 15), recorded);
    }
}

namespace {
const QStringList kLowerPair{QStringLiteral("0"), QStringLiteral("1")};

// Each layer's ink box, bottom layer first, as "left,top".
QStringList inkOrigins(pictura::PictureView* view)
{
    QStringList origins;
    for (int i = 0; i < view->layer_count(); ++i) {
        const auto box = pictura::transform_api::contentRect(*view, QString::number(i));
        origins << QStringLiteral("%1,%2").arg(box.left).arg(box.top);
    }
    return origins;
}
} // namespace

// Layer i holds a 10 px square at (4 + 16i, 4 + 16i) on a 64 x 64 canvas.
pictura::PictureView* ActionsToolsTest::newSquaresDocument(int layers)
{
    if (!window_->newDocument(QStringLiteral("Squares"), 64, 64, QStringLiteral("rgb"), 8,
                              QStringLiteral("transparent"))) {
        return nullptr;
    }
    pictura::PictureView* view = window_->activeView();
    for (int i = 0; i < layers; ++i) {
        if (i > 0) {
            view->add_layer_in(QString::number(i - 1));
        }
        view->set_active_layer(QString::number(i));
        view->select_rect(4 + 16 * i, 4 + 16 * i, 10, 10, QStringLiteral("new"), 0.0);
        pictura::edit_fill(*view, 0xFF202020u, -1, QStringLiteral("normal"), 100, false);
        view->deselect();
    }
    return view;
}

// Record a (10, 5) Move drag of the two lower layers of the active document,
// then undo it.
QString ActionsToolsTest::recordSquaresDrag(const QString& actionName,
                                            Qt::KeyboardModifiers modifiers)
{
    window_->setActiveTool(pictura::ToolId::Move);
    auto* tools = window_->findChild<pictura::ToolController*>();
    auto* move = tools->optionsFor<pictura::MoveGroup>(pictura::ToolId::Move);
    const pictura::MoveOptions before = move->get();
    pictura::MoveOptions options = before;
    options.autoSelectOn = false;
    // The controls box would take a press near a handle.
    options.showTransformControls = false;
    move->set(options);
    pictura::ImageView* canvas = window_->imageView();
    const bool guides = canvas->smartGuidesEnabled();
    canvas->setSmartGuidesEnabled(false);
    pictura::PictureView* view = window_->activeView();
    pictura::set_layer_target(*view, kLowerPair, kLowerPair.first());
    const QString actionId = startRecordingAction(QStringLiteral("Record Set"), actionName);
    canvas->mousePressed(QPointF(8, 8), Qt::LeftButton, int(modifiers));
    canvas->mouseMoved(QPointF(18, 13));
    canvas->mouseReleased(QPointF(18, 13));
    stopRecording();
    canvas->setSmartGuidesEnabled(guides);
    move->set(before);
    return view->undo() ? actionId : QString();
}

QJsonObject ActionsToolsTest::onlyStepParams(const QString& actionId) const
{
    QList<QJsonObject> steps;
    for (const pictura::ActionNodeRow& row : window_->actionsPanel()->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            steps << row.params;
        }
    }
    return steps.size() == 1 ? steps.first() : QJsonObject();
}

void ActionsToolsTest::multiLayerMoveReplays()
{
    pictura::PictureView* view = newSquaresDocument(3);
    QVERIFY(view);
    const QStringList start{QStringLiteral("4,4"), QStringLiteral("20,20"),
                            QStringLiteral("36,36")};
    QCOMPARE(inkOrigins(view), start);
    const QString actionId = recordSquaresDrag(QStringLiteral("Multi Move"), Qt::NoModifier);
    QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
             QStringList{QStringLiteral("tool.move")});
    QCOMPARE(inkOrigins(view), start);
    view->set_active_layer(QStringLiteral("2"));
    const int history = view->history_index();
    playAction(actionId);
    QCOMPARE(inkOrigins(view), QStringList({QStringLiteral("14,9"), QStringLiteral("30,25"),
                                            QStringLiteral("36,36")}));
    QCOMPARE(pictura::selected_layer_paths(*view), kLowerPair);
    QCOMPARE(view->history_index(), history + 1);
}

void ActionsToolsTest::multiLayerDuplicateReplays()
{
    pictura::PictureView* view = newSquaresDocument(3);
    QVERIFY(view);
    const QString actionId = recordSquaresDrag(QStringLiteral("Multi Duplicate"), Qt::AltModifier);
    QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
             QStringList{QStringLiteral("tool.move")});
    QCOMPARE(view->layer_count(), 3);
    view->set_active_layer(QStringLiteral("2"));
    const int history = view->history_index();
    playAction(actionId);
    // Each copy sits above its source.
    QCOMPARE(inkOrigins(view),
             QStringList({QStringLiteral("4,4"), QStringLiteral("14,9"), QStringLiteral("20,20"),
                          QStringLiteral("30,25"), QStringLiteral("36,36")}));
    QCOMPARE(view->history_index(), history + 1);
}

// Record a (10, 5) Move step with these layer parameters, without a drag.
QString ActionsToolsTest::recordMoveStep(const QString& actionName, QJsonObject layers)
{
    const QString actionId = startRecordingAction(QStringLiteral("Record Set"), actionName);
    layers.insert(QStringLiteral("dx"), 10);
    layers.insert(QStringLiteral("dy"), 5);
    layers.insert(QStringLiteral("duplicate"), false);
    window_->registry()->recordCommand(QStringLiteral("tool.move"),
                                       pictura::CommandParams{layers});
    stopRecording();
    return actionId;
}

void ActionsToolsTest::singlePathMoveStepReplays()
{
    pictura::PictureView* view = newSquaresDocument(3);
    QVERIFY(view);
    const QString actionId =
        recordMoveStep(QStringLiteral("Single Path Move"),
                       {{QStringLiteral("layerPath"), QStringLiteral("1")}});
    QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
             QStringList{QStringLiteral("tool.move")});
    pictura::set_layer_target(*view, kLowerPair, kLowerPair.first());
    playAction(actionId);
    QCOMPARE(inkOrigins(view), QStringList({QStringLiteral("4,4"), QStringLiteral("30,25"),
                                            QStringLiteral("36,36")}));
}

void ActionsToolsTest::multiLayerMoveNeedsEveryLayer()
{
    pictura::PictureView* view = newSquaresDocument(2);
    QVERIFY(view);
    const QString actionId = recordMoveStep(
        QStringLiteral("Missing Layer"),
        {{QStringLiteral("layerPath"), QStringLiteral("1")},
         {QStringLiteral("layerPaths"),
          QJsonArray{QStringLiteral("1"), QStringLiteral("2")}}});
    QVERIFY(!actionId.isEmpty());
    view->set_active_layer(QStringLiteral("0"));
    const int history = view->history_index();
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->playActionForTest(actionId);
    for (int guard = 0; panel->isPlaying() && guard < 100; ++guard) {
        panel->advancePlaybackForTest();
    }
    QVERIFY(!panel->lastErrorForTest().isEmpty());
    QCOMPARE(inkOrigins(view), QStringList({QStringLiteral("4,4"), QStringLiteral("20,20")}));
    QCOMPARE(view->history_index(), history);
    QCOMPARE(pictura::selected_layer_paths(*view), QStringList{QStringLiteral("0")});
}

void ActionsToolsTest::multiLayerMoveIgnoresTheMaskTarget()
{
    const QString anchor = kLowerPair.first();
    pictura::PictureView* view = newSquaresDocument(3);
    QVERIFY(view);
    const QString actionId = recordSquaresDrag(QStringLiteral("Mask Target"), Qt::NoModifier);
    QVERIFY(!actionId.isEmpty());
    view->set_active_layer(anchor);
    QVERIFY(pictura::layer_mask_add_path(*view, anchor, QStringLiteral("reveal-all")));
    QVERIFY(pictura::layer_mask_set_linked_path(*view, anchor, false));
    QVERIFY(pictura::mask_edit_target_set(*view, anchor));
    playAction(actionId);
    QCOMPARE(inkOrigins(view), QStringList({QStringLiteral("14,9"), QStringLiteral("30,25"),
                                            QStringLiteral("36,36")}));
}

void ActionsToolsTest::maskDragRecordsOnlyItsLayer()
{
    const QString anchor = kLowerPair.first();
    pictura::PictureView* view = newSquaresDocument(3);
    QVERIFY(view);
    view->set_active_layer(anchor);
    QVERIFY(pictura::layer_mask_add_path(*view, anchor, QStringLiteral("reveal-all")));
    QVERIFY(pictura::layer_mask_set_linked_path(*view, anchor, false));
    QVERIFY(pictura::mask_edit_target_set(*view, anchor));
    const QString actionId = recordSquaresDrag(QStringLiteral("Mask Drag"), Qt::NoModifier);
    const QJsonObject params = onlyStepParams(actionId);
    QCOMPARE(params.value(QStringLiteral("layerPath")).toString(), anchor);
    QVERIFY(!params.contains(QStringLiteral("layerPaths")));
}

void ActionsToolsTest::multiLayerMoveStepListsItsLayers()
{
    QVERIFY(newSquaresDocument(3));
    const QString actionId = recordSquaresDrag(QStringLiteral("Listed Layers"), Qt::NoModifier);
    const QJsonObject params = onlyStepParams(actionId);
    const QString key = QStringLiteral("layerPaths");
    QCOMPARE(pictura::actionParamDisplayName(QStringLiteral("tool.move"), key, params.value(key),
                                             params),
             QStringLiteral("layerPaths: 0, 1"));
}

void ActionsToolsTest::marqueeRecordsAndReplays()
{
    QString recorded;
    QString actionId;
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_marquee"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Marquee);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Marquee Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(5, 5), QPointF(20, 15)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.marquee")});
        recorded = selectionState(f.view, 10, 10);
        QCOMPARE(recorded, QStringLiteral("1:1"));
    }
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_marquee_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(selectionState(f.view, 10, 10), recorded);
        QCOMPARE(selectionState(f.view, 30, 30), QStringLiteral("1:0"));
    }
}

void ActionsToolsTest::lassoRecordsAndReplays()
{
    QString recorded;
    QString actionId;
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_lasso"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Lasso);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Lasso Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(5, 5), QPointF(25, 5), QPointF(25, 15), QPointF(5, 15)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.lasso")});
        recorded = selectionState(f.view, 15, 10);
        QCOMPARE(recorded, QStringLiteral("1:1"));
    }
    {
        Fixture f(*window_, whiteSeed(), QStringLiteral("actions_lasso_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(selectionState(f.view, 15, 10), recorded);
        QCOMPARE(selectionState(f.view, 35, 10), QStringLiteral("1:0"));
    }
}

void ActionsToolsTest::magicWandRecordsAndReplays()
{
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(10, 10, 20, 20, Qt::red);
    QString recorded;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_magic_wand"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::MagicWand);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Magic Wand Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(20, 20)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.magicWand")});
        recorded = selectionState(f.view, 20, 20);
        QCOMPARE(recorded, QStringLiteral("1:1"));
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_magic_wand_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(selectionState(f.view, 20, 20), recorded);
        QCOMPARE(selectionState(f.view, 1, 1), QStringLiteral("1:0"));
    }
}

void ActionsToolsTest::quickSelectionRecordsAndReplays()
{
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(10, 10, 20, 20, Qt::red);
    QString recorded;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_quick_selection"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::QuickSelection);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Quick Selection Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(20, 20)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.quickSelection")});
        recorded = selectionState(f.view, 20, 20);
        QCOMPARE(recorded, QStringLiteral("1:1"));
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_quick_selection_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(selectionState(f.view, 20, 20), recorded);
        QCOMPARE(selectionState(f.view, 1, 1), QStringLiteral("1:0"));
    }
}

void ActionsToolsTest::perspectiveCropRecordsAndReplays()
{
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QString recorded;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_perspective_crop"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::PerspectiveCrop);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Perspective Crop Action"));
        QVERIFY(!actionId.isEmpty());
        for (const QPointF& point : {QPointF(5, 5), QPointF(35, 5), QPointF(35, 35),
                                     QPointF(5, 35)}) {
            f.drag({point});
        }
        QVERIFY(window_->commitCrop());
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.perspectiveCrop")});
        recorded = QStringLiteral("%1x%2")
                       .arg(f.view->document_width())
                       .arg(f.view->document_height());
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_perspective_crop_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(QStringLiteral("%1x%2")
                     .arg(f.view->document_width())
                     .arg(f.view->document_height()),
                 recorded);
    }
}

void ActionsToolsTest::spotHealingRecordsAndReplays()
{
    QImage seed(64, 64, QImage::Format_RGB32);
    seed.fill(QColor(120, 160, 220));
    QPainter(&seed).fillRect(30, 30, 4, 4, QColor(40, 40, 40));
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::SpotHealingBrush)->setSize(12);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::SpotHealingBrush)->setHardness(100);
        auto* healing = f.tools->optionsFor<pictura::HealingGroup>(
            pictura::ToolId::SpotHealingBrush);
        pictura::HealingOptions o = healing->get();
        o.spotType = 0;
        healing->set(o);
    };
    {
        Fixture f(*window_, seed, QStringLiteral("actions_spot_healing"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::SpotHealingBrush);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Spot Healing Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(32, 32)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.spotHealing")});
        recorded = f.view->sample_argb(32, 32);
        QVERIFY(recorded != QColor(40, 40, 40).rgba());
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_spot_healing_replay"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(32, 32), recorded);
    }
}

void ActionsToolsTest::healingBrushRecordsAndReplays()
{
    QImage seed(64, 40, QImage::Format_RGB32);
    seed.fill(QColor(60, 120, 180));
    QPainter painter(&seed);
    painter.fillRect(0, 0, 24, 40, QColor(200, 80, 40));
    painter.fillRect(8, 14, 3, 12, QColor(20, 240, 40));
    painter.fillRect(20, 14, 3, 12, QColor(20, 40, 240));
    quint32 recorded = 0;
    QString actionId;
    const auto prepare = [](Fixture& f) {
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HealingBrush)->setSize(12);
        f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::HealingBrush)->setHardness(100);
        f.frame.setActiveTool(pictura::ToolId::HealingBrush);
        f.drag({QPointF(12, 20)}, Qt::AltModifier);
    };
    {
        Fixture f(*window_, seed, QStringLiteral("actions_healing"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Healing Brush Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(45, 20)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.healing")});
        recorded = f.view->sample_argb(45, 20);
        QVERIFY2(recorded != 0xffffffffu,
                 qPrintable(QStringLiteral("recorded=%1 source=%2")
                                .arg(recorded, 0, 16)
                                .arg(f.view->sample_argb(12, 20), 0, 16)));
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_healing_replay"));
        QVERIFY2(f.ok(), "fixture");
        prepare(f);
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(45, 20), recorded);
    }
}

void ActionsToolsTest::patchRecordsAndReplays()
{
    QImage seed(64, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(4, 8, 16, 16, QColor(200, 40, 40));
    quint32 recorded = 0;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_patch"));
        QVERIFY2(f.ok(), "fixture");
        QVERIFY(f.view->select_rect(4, 8, 16, 16, QStringLiteral("new"), 0.0));
        window_->setActiveTool(pictura::ToolId::Patch);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Patch Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(12, 16), QPointF(45, 16)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.patch")});
        recorded = f.view->sample_argb(45, 16);
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_patch_replay"));
        QVERIFY2(f.ok(), "fixture");
        QVERIFY(f.view->select_rect(4, 8, 16, 16, QStringLiteral("new"), 0.0));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(45, 16), recorded);
    }
}

void ActionsToolsTest::contentAwareMoveRecordsAndReplays()
{
    QImage seed(64, 40, QImage::Format_RGB32);
    seed.fill(Qt::white);
    QPainter(&seed).fillRect(4, 8, 16, 16, QColor(200, 40, 40));
    quint32 recorded = 0;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_content_aware_move"));
        QVERIFY2(f.ok(), "fixture");
        QVERIFY(f.view->select_rect(4, 8, 16, 16, QStringLiteral("new"), 0.0));
        window_->setActiveTool(pictura::ToolId::ContentAwareMove);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Content-Aware Move Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(12, 16), QPointF(45, 16)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.contentAwareMove")});
        recorded = f.view->sample_argb(45, 16);
        QVERIFY(recorded != 0xffffffffu);
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_content_aware_move_replay"));
        QVERIFY2(f.ok(), "fixture");
        QVERIFY(f.view->select_rect(4, 8, 16, 16, QStringLiteral("new"), 0.0));
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(45, 16), recorded);
    }
}

void ActionsToolsTest::redEyeRecordsAndReplays()
{
    QImage seed(40, 40, QImage::Format_RGB32);
    seed.fill(QColor(215, 175, 150));
    QPainter(&seed).fillRect(18, 18, 5, 5, QColor(220, 30, 30));
    quint32 recorded = 0;
    QString actionId;
    {
        Fixture f(*window_, seed, QStringLiteral("actions_red_eye"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::RedEye);
        actionId = startRecordingAction(QStringLiteral("Record Set"),
                                        QStringLiteral("Red Eye Action"));
        QVERIFY(!actionId.isEmpty());
        f.drag({QPointF(14, 14), QPointF(20, 20), QPointF(26, 26)});
        stopRecording();
        QCOMPARE(stepsForAction(window_->actionsPanel(), actionId),
                 QStringList{QStringLiteral("tool.redEye")});
        recorded = f.view->sample_argb(20, 20);
        QVERIFY(qRed(recorded) < 80);
    }
    {
        Fixture f(*window_, seed, QStringLiteral("actions_red_eye_replay"));
        QVERIFY2(f.ok(), "fixture");
        window_->setActiveTool(pictura::ToolId::Move);
        playAction(actionId);
        QCOMPARE(f.view->sample_argb(20, 20), recorded);
        QCOMPARE(f.view->sample_argb(15, 15), QColor(215, 175, 150).rgba());
    }
}

PICTURA_QT_TEST_MAIN(ActionsToolsTest)
#include "tst_actions_tools.moc"
