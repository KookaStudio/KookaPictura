#include <QtTest/QtTest>

#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>

#include "api/paint_bridge.h"
#include "commands.h"
#include "options_bar.h"
#include "panels/brush_panel.h"
#include "panels/brush_preset_picker.h"
#include "panels/numeric_field.h"
#include "preset_store.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"
#include "tools.h"

namespace {

using namespace pictura;

const QString kDefine = QStringLiteral("edit.define.brush.preset");

struct Fixture {
    test::ScopedStateHome home;
    std::unique_ptr<PicturaMainWindow> window = test::makeMainWindow();
    BrushPanel* panel = window ? window->findChild<BrushPanel*>() : nullptr;
    OptionsBar* options = window ? window->findChild<OptionsBar*>() : nullptr;
    ToolController* controller = options ? options->controllerForTest() : nullptr;
    PaintOptions* paint = controller ? controller->optionsFor<PaintOptions>(ToolId::Brush) : nullptr;

    bool open(int width = 64, int height = 48)
    {
        if (!home.isValid() || !panel || !paint
            || !window->newDocument(QStringLiteral("Tip"), width, height,
                                    QStringLiteral("rgb"), 8, QStringLiteral("white"))) {
            return false;
        }
        window->show();
        window->setActiveTool(ToolId::Brush);
        window->registry()->action(command_ids::WindowPanelsBrush)->trigger();
        QCoreApplication::processEvents();
        return true;
    }

    QComboBox* family() const
    {
        return panel->findChild<QComboBox*>(QStringLiteral("brushTipFamily"));
    }

    void draw(bool release) const
    {
        auto* canvas = window->imageView();
        emit canvas->mousePressed(QPointF(8, 24), Qt::LeftButton, Qt::NoModifier);
        emit canvas->mouseMoved(QPointF(22, 24));
        emit canvas->mouseMoved(QPointF(42, 24));
        if (release) {
            emit canvas->mouseReleased(QPointF(42, 24));
        }
    }
};

void typeInto(NumericField* field, const QString& text)
{
    QVERIFY(field);
    auto* edit = field->findChild<QLineEdit*>();
    QVERIFY(edit);
    edit->selectAll();
    QTest::keyClicks(edit, text);
    QTest::keyClick(edit, Qt::Key_Return);
}

bool define(PicturaMainWindow& window, const QString& name, bool accept)
{
    bool shown = false;
    QTimer::singleShot(0, [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QInputDialog*>(widget);
            if (!dialog || !dialog->isVisible()
                || dialog->objectName() != QStringLiteral("defineBrushPresetDialog")) {
                continue;
            }
            shown = true;
            if (accept) {
                dialog->setTextValue(name);
                dialog->accept();
            } else {
                dialog->reject();
            }
        }
    });
    window.registry()->dispatch(kDefine);
    // Let an already queued timer return before the references leave scope.
    QCoreApplication::processEvents();
    return shown;
}

} // namespace

class ExtendedBrushTipsTest : public QObject {
    Q_OBJECT
private slots:
    void defineBrushRegistersPreset();
    void invalidOrCancelledDefineDoesNotAddPreset();
    void sampleSizeAndHardnessFollowTheTip();
    void erodiblePreviewFollowsWearAndSharpen();
    void cancelledStrokeRestoresTipWear();
    void sprayControlsDoNotEnableBuildUp();
};

void ExtendedBrushTipsTest::defineBrushRegistersPreset()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    QImage source(12, 9, QImage::Format_ARGB32);
    source.fill(Qt::black);
    source.setPixelColor(2, 2, Qt::white);
    paint_fixture::Fixture subject(*fixture.window, source, QStringLiteral("sampled_brush"));
    QVERIFY(subject.ok());
    QVERIFY(subject.view->select_rect(1, 1, 8, 5, QStringLiteral("new"), 0.0));
    fixture.window->registry()->refresh();
    QVERIFY(fixture.window->registry()->action(kDefine)->isEnabled());
    const auto history = subject.view->history_count();
    const auto before = subject.view->image();
    auto& store = PresetStore::current();
    const auto count = store.rows(PresetType::Brushes).size();
    QVERIFY(define(*fixture.window, QStringLiteral("Asymmetric Brush"), true));
    QCOMPARE(subject.view->history_count(), history);
    QCOMPARE(subject.view->image(), before);
    QCOMPARE(store.rows(PresetType::Brushes).size(), count + 1);
    const auto& row = store.rows(PresetType::Brushes).last();
    QCOMPARE(row.name, QStringLiteral("Asymmetric Brush"));
    QCOMPARE(row.values.value(QStringLiteral("sampleSize")).toInt(), 8);
    PresetStore reloaded;
    QCOMPARE(reloaded.rows(PresetType::Brushes).last().native, row.native);
}

void ExtendedBrushTipsTest::invalidOrCancelledDefineDoesNotAddPreset()
{
    Fixture fixture;
    QVERIFY(fixture.open(2502, 10));
    auto* view = fixture.window->activeView();
    auto& store = PresetStore::current();
    const auto count = store.rows(PresetType::Brushes).size();
    fixture.window->registry()->refresh();
    QVERIFY(!fixture.window->registry()->action(kDefine)->isEnabled());
    QVERIFY(view->select_rect(0, 0, 2501, 4, QStringLiteral("new"), 0.0));
    fixture.window->registry()->refresh();
    QVERIFY(!fixture.window->registry()->action(kDefine)->isEnabled());
    QVERIFY(!define(*fixture.window, QStringLiteral("Too large"), false));
    QVERIFY(view->select_rect(0, 0, 20, 4, QStringLiteral("new"), 0.0));
    QVERIFY(define(*fixture.window, QStringLiteral("Cancelled"), false));
    QCOMPARE(store.rows(PresetType::Brushes).size(), count);
}

void ExtendedBrushTipsTest::sampleSizeAndHardnessFollowTheTip()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* view = fixture.window->activeView();
    QVERIFY(view->select_rect(0, 0, 8, 5, QStringLiteral("new"), 0.0));
    QVERIFY(define(*fixture.window, QStringLiteral("Size fixture"), true));
    BrushPresetPicker picker(fixture.controller, fixture.window.get());
    picker.choosePresetForTest(PresetStore::current().rows(PresetType::Brushes).size() - 1);
    QCOMPARE(fixture.paint->sampledSize(), 8);
    QVERIFY(!picker.findChild<QSpinBox*>(QStringLiteral("brushPickerHardness"))->isEnabled());
    QVERIFY(!fixture.panel->findChild<NumericField*>(QStringLiteral("brushPanelHardness"))->isEnabled());
    fixture.paint->setSize(31);
    picker.findChild<QPushButton*>(QStringLiteral("brushPickerSampleSize"))->click();
    QCOMPARE(fixture.paint->size(), 8);
    fixture.paint->setSize(36);
    fixture.panel->findChild<QPushButton*>(QStringLiteral("brushPanelSampleSize"))->click();
    QCOMPARE(fixture.paint->size(), 8);
}

void ExtendedBrushTipsTest::erodiblePreviewFollowsWearAndSharpen()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    QVERIFY(fixture.family());
    fixture.family()->setCurrentIndex(1);
    fixture.paint->setSize(24);
    typeInto(fixture.panel->findChild<NumericField*>(QStringLiteral("brushErodibleSoftness")),
             QStringLiteral("100"));
    const QImage fresh = fixture.panel->previewForTest();
    QVERIFY(!fresh.isNull());
    auto* view = fixture.window->activeView();
    const int history = view->history_count();
    fixture.draw(true);
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(fixture.paint->media().wear > 0);
    QVERIFY(fixture.panel->previewForTest() != fresh);
    fixture.panel->findChild<QPushButton*>(QStringLiteral("brushSharpenTip"))->click();
    QCOMPARE(fixture.paint->media().wear, 0.0);
    QCOMPARE(fixture.panel->previewForTest(), fresh);
}

void ExtendedBrushTipsTest::cancelledStrokeRestoresTipWear()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    fixture.family()->setCurrentIndex(1);
    fixture.paint->setSize(24);
    typeInto(fixture.panel->findChild<NumericField*>(QStringLiteral("brushErodibleSoftness")),
             QStringLiteral("100"));
    const QImage fresh = fixture.panel->previewForTest();
    auto* view = fixture.window->activeView();
    const int history = view->history_count();
    fixture.draw(false);
    QVERIFY(fixture.paint->media().wear > 0);
    QVERIFY(view->cancel_active_session());
    QCoreApplication::processEvents();
    QCOMPARE(view->history_count(), history);
    QCOMPARE(fixture.paint->media().wear, 0.0);
    QCOMPARE(fixture.panel->previewForTest(), fresh);
}

void ExtendedBrushTipsTest::sprayControlsDoNotEnableBuildUp()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    fixture.paint->setAirbrush(false);
    fixture.family()->setCurrentIndex(2);
    QVERIFY(!fixture.paint->airbrush());
    const QImage before = fixture.panel->previewForTest();
    auto* amount = fixture.panel->findChild<NumericField*>(QStringLiteral("brushSpraySpatterAmount"));
    QVERIFY(amount);
    typeInto(amount, QStringLiteral("0"));
    QVERIFY(fixture.panel->previewForTest() != before);
    QVERIFY(!fixture.paint->airbrush());
    fixture.paint->setAirbrush(true);
    QCOMPARE(fixture.paint->media().kind, 2);
    QVERIFY(fixture.paint->airbrush());
}

PICTURA_QT_TEST_MAIN(ExtendedBrushTipsTest)
#include "tst_extended_brush_tips.moc"
