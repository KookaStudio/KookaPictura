// The stamp tools' held button (#799): Airbrush on Clone Stamp, Pattern Stamp,
// and History Brush keeps painting a still pointer; Art History Brush always
// does; every held stroke stops with the stroke.

#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "options_bar.h"
#include "selftest_paint_fixture.h"
#include "tool_options_json.h"

#include <QtGui/QPainter>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QToolButton>

#include "qt_test_support.h"

namespace {
using paint_fixture::BrushState;
using paint_fixture::Fixture;

// Long enough for several 50 ms held dabs.
constexpr int kHoldWaitMs = 250;

const QPointF kAt(38, 10);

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

// The canvas, one number per image state.
quint64 signature(const Fixture& f)
{
    quint64 sum = 0;
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 60; ++x) {
            sum = sum * 1099511628211ULL + f.view->sample_argb(x, y);
        }
    }
    return sum;
}

// Soft enough that a repeated dab shows: a large tip at low Flow.
void lowFlow(const Fixture& f)
{
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);
    paint->setSize(12);
    paint->setFlow(10);
}

void setAirbrush(const Fixture& f, bool pictura::StampOptions::*flag, bool on)
{
    auto* group = f.tools->optionsFor<pictura::StampGroup>(pictura::ToolId::CloneStamp);
    pictura::StampOptions o = group->get();
    o.*flag = on;
    group->set(o);
}

void press(const Fixture& f)
{
    f.canvas->mousePressed(kAt, Qt::LeftButton, 0);
}

void release(const Fixture& f)
{
    f.canvas->mouseReleased(kAt);
}

void armClone(pictura::PicturaMainWindow& frame, const Fixture& f, bool airbrush)
{
    lowFlow(f);
    setAirbrush(f, &pictura::StampOptions::cloneAirbrush, airbrush);
    frame.setActiveTool(pictura::ToolId::CloneStamp);
    f.drag({QPointF(8, 10)}, Qt::AltModifier);
}

void armPattern(pictura::PicturaMainWindow& frame, const Fixture& f, bool airbrush)
{
    lowFlow(f);
    setAirbrush(f, &pictura::StampOptions::patternAirbrush, airbrush);
    frame.setActiveTool(pictura::ToolId::PatternStamp);
}

// Black paint over the white opening state, for the History Brush to lift.
void armHistory(pictura::PicturaMainWindow& frame, const Fixture& f, bool airbrush)
{
    const QColor foreground = f.tools->foreground();
    f.tools->setForeground(Qt::black);
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush)->setSize(30);
    frame.setActiveTool(pictura::ToolId::Brush);
    f.drag({kAt, kAt + QPointF(1, 0)});
    f.tools->setForeground(foreground);
    lowFlow(f);
    setAirbrush(f, &pictura::StampOptions::historyAirbrush, airbrush);
    frame.setActiveTool(pictura::ToolId::HistoryBrush);
}
} // namespace

class StampHoldTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void localClone();
    void cloneRestoredDocument();
    void cloneCompositeDonor();
    void cloneDonor();
    void cloneRefusal();
    void patternImpressionist();
    void cloneHoldAirbrushOff();
    void cloneHoldAirbrushOn();
    void patternHoldAirbrushOff();
    void patternHoldAirbrushOn();
    void historyHoldAirbrushOff();
    void historyHoldAirbrushOn();
    void artHistoryPaintsWhileHeld();
    void holdStopsOnRelease();
    void holdStopsOnToolSwitch();
    void holdStopsOnSessionCancel();
    void toolSwitchCommitsStroke();
    void airbrushTogglesPersist();

private:
    void expectStill(const Fixture& f);
    void expectBuilds(const Fixture& f, const char* label);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void StampHoldTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void StampHoldTest::localClone()
{
    auto image = whiteSeed();
    QPainter painter(&image);
    painter.fillRect(0, 0, 10, 20, Qt::red);
    painter.fillRect(10, 0, 10, 20, Qt::green);
    painter.end();
    Fixture f(*window_, image, QStringLiteral("stamp_local"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    window_->setActiveTool(pictura::ToolId::CloneStamp);
    auto* sources = f.tools->optionsFor<pictura::CloneSourceOptions>(pictura::ToolId::CloneStamp);
    sources->setActive({});
    const int base = f.view->history_index();
    f.drag({QPointF(35, 10)});
    QCOMPARE(f.view->history_index(), base);
    f.drag({QPointF(5, 10)}, Qt::AltModifier);
    f.drag({QPointF(5, 10)});
    QCOMPARE(f.view->history_index(), base);
    QVERIFY(!sources->active().hasOffset);
    f.drag({QPointF(35, 10)});
    QVERIFY(f.committedOnce(base, "Clone Stamp"));
    QCOMPARE(f.view->sample_argb(35, 10), qRgb(255, 0, 0));
    f.drag({QPointF(45, 10)});
    QCOMPARE(f.view->sample_argb(45, 10), qRgb(0, 255, 0));
}

void StampHoldTest::cloneRestoredDocument()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("stamp_restore"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    window_->setActiveTool(pictura::ToolId::CloneStamp);
    QVERIFY(f.view->history_add_snapshot(QStringLiteral("Before stamp")));
    f.drag({QPointF(8, 10)}, Qt::AltModifier);
    f.drag({kAt});
    QCOMPARE(f.view->sample_argb(38, 10), qRgb(220, 30, 30));
    QVERIFY(f.view->history_restore_snapshot(0));
    QCOMPARE(f.view->sample_argb(38, 10), qRgb(255, 255, 255));
    f.drag({kAt});
    QCOMPARE(f.view->sample_argb(38, 10), qRgb(220, 30, 30));
    QVERIFY(pictura::revert(*f.view, f.path));
    QCOMPARE(f.view->sample_argb(38, 10), qRgb(255, 255, 255));
    f.drag({kAt});
    QCOMPARE(f.view->sample_argb(38, 10), qRgb(220, 30, 30));

    QVERIFY(f.view->open_image(f.path));
    const int base = f.view->history_index();
    QSignalSpy refused(f.tools, &pictura::ToolController::pixelEditRefused);
    f.drag({kAt});
    QVERIFY(!refused.isEmpty());
    QCOMPARE(f.view->history_index(), base);
    QCOMPARE(f.view->sample_argb(38, 10), qRgb(255, 255, 255));
}

void StampHoldTest::cloneCompositeDonor()
{
    for (bool multiple : {false, true}) {
        Fixture donor(*window_, cloneSeed(), QStringLiteral("stamp_stack"));
        QVERIFY(donor.ok());
        const BrushState brush(donor.tools);
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        donor.drag({QPointF(8, 10)}, Qt::AltModifier);
        if (multiple) {
            const QString upper = donor.view->add_layer_in(QString());
            QVERIFY(!upper.isEmpty());
            pictura::set_layer_target(*donor.view, {QStringLiteral("0"), upper}, upper);
        } else {
            pictura::set_layer_target(*donor.view, {}, {});
        }
        QCOMPARE(pictura::selected_layer_paths(*donor.view).size(), multiple ? 2 : 0);
        Fixture target(*window_, whiteSeed(), QStringLiteral("stamp_stack_target"));
        QVERIFY(target.ok());
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        auto* group = target.tools->optionsFor<pictura::StampGroup>(pictura::ToolId::CloneStamp);
        auto options = group->get();
        const int base = target.view->history_index();
        QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
        for (int scope : {0, 1}) {
            options.cloneSample = scope;
            group->set(options);
            target.drag({kAt});
            QVERIFY(!refused.isEmpty());
            QVERIFY(refused.takeLast().first().toString().contains(QStringLiteral("source document")));
            QCOMPARE(target.view->history_index(), base);
        }
        options.cloneSample = 2;
        group->set(options);
        target.drag({kAt});
        QVERIFY(target.committedOnce(base, "Clone Stamp"));
        QCOMPARE(target.view->sample_argb(38, 10), qRgb(220, 30, 30));
    }
}

void StampHoldTest::cloneDonor()
{
    Fixture donor(*window_, cloneSeed(), QStringLiteral("stamp_donor"));
    QVERIFY(donor.ok());
    const BrushState brush(donor.tools);
    window_->setActiveTool(pictura::ToolId::CloneStamp);
    const int before = donor.view->history_index();
    donor.drag({QPointF(8, 10)}, Qt::AltModifier);
    Fixture target(*window_, whiteSeed(), QStringLiteral("stamp_target"));
    QVERIFY(target.ok());
    window_->setActiveTool(pictura::ToolId::CloneStamp);
    const int base = target.view->history_index();
    target.drag({QPointF(8, 10)});
    QVERIFY(target.committedOnce(base, "Clone Stamp"));
    QCOMPARE(target.view->sample_argb(8, 10), qRgb(220, 30, 30));
    QCOMPARE(donor.view->history_index(), before);
    QVERIFY(window_->closeDocument(donor.doc, false));
    QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
    target.drag({QPointF(20, 10)});
    QVERIFY(!refused.isEmpty());
    QCOMPARE(target.view->history_index(), base + 1);
    QCOMPARE(target.view->sample_argb(20, 10), qRgb(255, 255, 255));
}

void StampHoldTest::cloneRefusal()
{
    for (const QString& mode : {QStringLiteral("grayscale"), QStringLiteral("cmyk")}) {
        Fixture donor(*window_, whiteSeed(), QStringLiteral("stamp_mismatch"));
        QVERIFY(donor.ok());
        QVERIFY(pictura::create_document(*donor.view, 60, 20, mode, 8,
                                         0xffffffu, false, 72.0, false));
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        donor.drag({QPointF(8, 10)}, Qt::AltModifier);
        Fixture target(*window_, cloneSeed(), QStringLiteral("stamp_refusal"));
        QVERIFY(target.ok());
        window_->setActiveTool(pictura::ToolId::CloneStamp);
        const auto* sources = target.tools->optionsFor<pictura::CloneSourceOptions>(
            pictura::ToolId::CloneStamp);
        QCOMPARE(sources->active().sampledView(), donor.view);
        const int base = target.view->history_index();
        const auto pixels = signature(target);
        const pictura::PaintTip tip{10, 100, 100, 0, 25, 0, 1, 0, 0, 0};
        const pictura::CloneStampParams params{-30, 0, 38.5, 10.5, 1, 1, 0, 0, false};
        QVERIFY(!pictura::begin_clone_stamp_from(*target.view, *donor.view, tip, 100, 100,
                                                  QStringLiteral("normal"), params));
        QVERIFY(!target.view->is_painting());
        QSignalSpy refused(target.tools, &pictura::ToolController::pixelEditRefused);
        target.drag({kAt});
        QVERIFY(!refused.isEmpty());
        QVERIFY(!sources->active().hasOffset);
        QCOMPARE(target.view->history_index(), base);
        QCOMPARE(signature(target), pixels);
    }
}

void StampHoldTest::patternImpressionist()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("stamp_impressionist"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    window_->setActiveTool(pictura::ToolId::PatternStamp);
    auto* group = f.tools->optionsFor<pictura::StampGroup>(pictura::ToolId::PatternStamp);
    auto* toggle = window_->findChild<QCheckBox*>(QStringLiteral("optionsPatternImpressionist"));
    QVERIFY(toggle && toggle->isEnabled() && !toggle->isChecked());
    f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::PatternStamp)->setSize(14);
    const QList<QPointF> line{QPointF(18, 10), QPointF(28, 10), QPointF(40, 10)};
    const int base = f.view->history_index();
    f.drag(line);
    QVERIFY(f.committedOnce(base, "Pattern Stamp"));
    QCOMPARE(qRed(f.view->sample_argb(20, 10)), 215);
    QCOMPARE(qRed(f.view->sample_argb(40, 10)), 90);
    const auto plain = signature(f);
    QVERIFY(f.view->undo());
    toggle->click();
    QVERIFY(group->get().impressionist);
    const auto saved = pictura::toolOptionsToJson(*f.tools);
    toggle->click();
    pictura::applyToolOptionsJson(*f.tools, saved);
    QVERIFY(toggle->isChecked() && group->get().impressionist);
    f.drag(line);
    QVERIFY(f.committedOnce(base, "Pattern Stamp"));
    const auto varied = signature(f);
    QVERIFY(varied != plain);
    QVERIFY(f.view->undo());
    f.drag(line);
    QCOMPARE(signature(f), varied);
    QVERIFY(f.view->undo());
    auto options = group->get();
    options.impressionist = false;
    options.patternAligned = false;
    group->set(options);
    f.drag({QPointF(40, 10)});
    QCOMPARE(qRed(f.view->sample_argb(40, 10)), 215);
}

void StampHoldTest::expectStill(const Fixture& f)
{
    press(f);
    QTest::qWait(0);
    const quint64 before = signature(f);
    QTest::qWait(kHoldWaitMs); // proves an absence, which QTRY_ cannot
    QCOMPARE(signature(f), before);
    release(f);
}

void StampHoldTest::expectBuilds(const Fixture& f, const char* label)
{
    const int base = f.view->history_index();
    press(f);
    const quint64 before = signature(f);
    QTRY_VERIFY(signature(f) != before);
    release(f);
    QVERIFY(f.committedOnce(base, label));
}

void StampHoldTest::cloneHoldAirbrushOff()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("pictura_hold_clone_off"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armClone(*window_, f, false);
    expectStill(f);
}

void StampHoldTest::cloneHoldAirbrushOn()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("pictura_hold_clone_on"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armClone(*window_, f, true);
    expectBuilds(f, "Clone Stamp");
}

void StampHoldTest::patternHoldAirbrushOff()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_hold_pattern_off"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armPattern(*window_, f, false);
    expectStill(f);
}

void StampHoldTest::patternHoldAirbrushOn()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_hold_pattern_on"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armPattern(*window_, f, true);
    expectBuilds(f, "Pattern Stamp");
}

void StampHoldTest::historyHoldAirbrushOff()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_hold_history_off"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armHistory(*window_, f, false);
    expectStill(f);
}

void StampHoldTest::historyHoldAirbrushOn()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_hold_history_on"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armHistory(*window_, f, true);
    expectBuilds(f, "History Brush");
}

void StampHoldTest::artHistoryPaintsWhileHeld()
{
    QImage seed(60, 20, QImage::Format_RGB32);
    seed.fill(Qt::red);
    Fixture f(*window_, seed, QStringLiteral("pictura_hold_art_history"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    const QColor foreground = f.tools->foreground();
    auto* paint = f.tools->optionsFor<pictura::PaintOptions>(pictura::ToolId::Brush);

    // Paint the canvas white so it no longer matches the red source.
    f.tools->setForeground(Qt::white);
    paint->setSize(100);
    window_->setActiveTool(pictura::ToolId::Brush);
    f.drag({QPointF(30, 10), QPointF(31, 10)});
    f.tools->setForeground(foreground);
    paint->setSize(4);

    const auto redCount = [&f] {
        int n = 0;
        for (int y = 0; y < 20; ++y) {
            for (int x = 0; x < 60; ++x) {
                const QRgb px = f.view->sample_argb(x, y);
                n += qRed(px) > 200 && qGreen(px) < 100 ? 1 : 0;
            }
        }
        return n;
    };
    window_->setActiveTool(pictura::ToolId::ArtHistoryBrush);
    const int base = f.view->history_index();
    press(f);
    QTest::qWait(0);
    const int first = redCount();
    QTRY_VERIFY(redCount() > first);
    release(f);
    QVERIFY(f.committedOnce(base, "Art History Brush"));
}

void StampHoldTest::holdStopsOnRelease()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("pictura_hold_release"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armClone(*window_, f, true);
    press(f);
    release(f);
    QTest::qWait(0);
    const quint64 after = signature(f);
    QTest::qWait(kHoldWaitMs); // proves an absence, which QTRY_ cannot
    QCOMPARE(signature(f), after);
}

void StampHoldTest::holdStopsOnToolSwitch()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("pictura_hold_switch"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armClone(*window_, f, true);
    press(f);
    window_->setActiveTool(pictura::ToolId::Move);
    QTest::qWait(0);
    const quint64 after = signature(f);
    QTest::qWait(kHoldWaitMs); // proves an absence, which QTRY_ cannot
    QCOMPARE(signature(f), after);
}

void StampHoldTest::holdStopsOnSessionCancel()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("pictura_hold_cancel"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armClone(*window_, f, true);
    const int base = f.view->history_index();
    const quint64 before = signature(f);
    press(f);
    f.view->cancel_paint();
    f.tools->onSessionCancelled();
    QTest::qWait(kHoldWaitMs); // proves an absence, which QTRY_ cannot
    QCOMPARE(signature(f), before);
    QCOMPARE(f.view->history_index(), base);
}

void StampHoldTest::toolSwitchCommitsStroke()
{
    Fixture f(*window_, cloneSeed(), QStringLiteral("pictura_hold_commit"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    armClone(*window_, f, false);
    const int base = f.view->history_index();
    press(f);
    window_->setActiveTool(pictura::ToolId::Move);
    QVERIFY(f.committedOnce(base, "Clone Stamp"));
    QVERIFY(!f.view->is_painting());
}

void StampHoldTest::airbrushTogglesPersist()
{
    Fixture f(*window_, whiteSeed(), QStringLiteral("pictura_hold_toggles"));
    QVERIFY(f.ok());
    const BrushState brush(f.tools);
    auto* group = f.tools->optionsFor<pictura::StampGroup>(pictura::ToolId::CloneStamp);
    const auto click = [this](pictura::ToolId tool, const char* name) {
        window_->setActiveTool(tool);
        auto* button = window_->findChild<QToolButton*>(QString::fromLatin1(name));
        QVERIFY2(button, name);
        QVERIFY(!button->isChecked());
        button->click();
    };
    click(pictura::ToolId::CloneStamp, "optionsCloneAirbrush");
    QVERIFY(group->get().cloneAirbrush);
    QVERIFY(!group->get().patternAirbrush);
    click(pictura::ToolId::PatternStamp, "optionsPatternAirbrush");
    QVERIFY(group->get().patternAirbrush);
    QVERIFY(!group->get().historyAirbrush);
    click(pictura::ToolId::HistoryBrush, "optionsHistoryAirbrush");
    QVERIFY(group->get().historyAirbrush);

    const QJsonObject saved = pictura::toolOptionsToJson(*f.tools);
    pictura::StampOptions cleared = group->get();
    cleared.cloneAirbrush = cleared.patternAirbrush = cleared.historyAirbrush = false;
    group->set(cleared);
    pictura::applyToolOptionsJson(*f.tools, saved);
    QVERIFY(group->get().cloneAirbrush);
    QVERIFY(group->get().patternAirbrush);
    QVERIFY(group->get().historyAirbrush);

    // Leave the shared window's buttons as the other cases expect them.
    for (const char* name : {"optionsCloneAirbrush", "optionsPatternAirbrush",
                             "optionsHistoryAirbrush"}) {
        window_->findChild<QToolButton*>(QString::fromLatin1(name))->setChecked(false);
    }
}

PICTURA_QT_TEST_MAIN(StampHoldTest)
#include "tst_stamp_hold.moc"
