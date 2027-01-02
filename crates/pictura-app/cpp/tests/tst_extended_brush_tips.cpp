#include <QtTest/QtTest>

#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include "api/paint_bridge.h"
#include "commands.h"
#include "new_brush_dialog.h"
#include "options_bar.h"
#include "paint_tip.h"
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

struct DefineResult {
    bool dialogShown = false;
    bool warned = false;
    QString warning;
};

DefineResult runDefine(PicturaMainWindow& window, const QString& name, bool accept)
{
    DefineResult result;
    bool answered = false;
    int ticks = 0;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &window, [&] {
        const bool timedOut = ++ticks > 1000;
        for (auto* widget : QApplication::topLevelWidgets()) {
            if (!widget->isVisible()) {
                continue;
            }
            if (timedOut) {
                if (auto* dialog = qobject_cast<QDialog*>(widget)) {
                    dialog->reject();
                    return;
                }
                continue;
            }
            if (!answered) {
                auto* dialog = qobject_cast<QInputDialog*>(widget);
                if (dialog
                    && dialog->objectName() == QStringLiteral("defineBrushPresetDialog")) {
                    answered = true;
                    result.dialogShown = true;
                    if (accept) {
                        dialog->setTextValue(name);
                        dialog->accept();
                    } else {
                        dialog->reject();
                    }
                    return;
                }
            }
            if (auto* box = qobject_cast<QMessageBox*>(widget)) {
                result.warned = true;
                result.warning = box->text();
                if (auto* ok = box->button(QMessageBox::Ok)) {
                    ok->click();
                } else {
                    box->accept();
                }
                return;
            }
        }
    });
    poll.setTimerType(Qt::PreciseTimer);
    poll.start(5);
    window.registry()->dispatch(kDefine);
    poll.stop();
    QCoreApplication::processEvents();
    return result;
}

bool define(PicturaMainWindow& window, const QString& name, bool accept)
{
    return runDefine(window, name, accept).dialogShown;
}

bool createNewBrush(PicturaMainWindow& window, const QString& name, bool accept,
                    bool captureSize = true, bool includeToolSettings = true,
                    bool includeColor = false, bool* defaultStatesSeen = nullptr)
{
    auto* options = window.findChild<OptionsBar*>();
    auto* picker = options ? options->brushPicker() : nullptr;
    auto* add = picker ? picker->findChild<QToolButton*>(QStringLiteral("brushPickerAdd")) : nullptr;
    if (!add) {
        return false;
    }
    bool shown = false;
    QTimer::singleShot(0, &window, [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<NewBrushDialog*>(widget);
            if (!dialog || !dialog->isVisible()
                || dialog->objectName() != QStringLiteral("newBrushDialog")) {
                continue;
            }
            shown = true;
            auto* nameEdit = dialog->findChild<QLineEdit*>(QStringLiteral("newBrushName"));
            auto* capture = dialog->findChild<QCheckBox*>(QStringLiteral("newBrushCaptureSize"));
            auto* settings = dialog->findChild<QCheckBox*>(QStringLiteral("newBrushIncludeToolSettings"));
            auto* color = dialog->findChild<QCheckBox*>(QStringLiteral("newBrushIncludeColor"));
            if (defaultStatesSeen && nameEdit && capture && settings && color) {
                *defaultStatesSeen = !capture->isChecked() && settings->isChecked()
                    && !color->isChecked();
            }
            if (!accept) {
                dialog->reject();
                continue;
            }
            if (nameEdit) {
                nameEdit->setText(name);
            }
            if (capture) {
                capture->setChecked(captureSize);
            }
            if (settings) {
                settings->setChecked(includeToolSettings);
            }
            if (color) {
                color->setChecked(includeColor);
            }
            dialog->accept();
        }
    });
    add->click();
    QCoreApplication::processEvents();
    return shown;
}

bool renameBrush(PicturaMainWindow& window, BrushPresetPicker* picker, const QString& name)
{
    bool shown = false;
    QTimer::singleShot(0, [&] {
        for (auto* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<QInputDialog*>(widget);
            if (!dialog || !dialog->isVisible()
                || dialog->objectName() != QStringLiteral("renameBrushDialog")) {
                continue;
            }
            shown = true;
            dialog->setTextValue(name);
            dialog->accept();
        }
    });
    auto* menu = picker->findChild<QMenu*>(QStringLiteral("brushPickerMenu"));
    auto* action = menu ? menu->findChild<QAction*>(QStringLiteral("brushPickerActionRename"))
                        : nullptr;
    if (action) {
        action->trigger();
    }
    QCoreApplication::processEvents();
    return shown;
}

int gridRowForName(BrushPresetPicker* picker, const QString& name)
{
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    if (!grid) {
        return -1;
    }
    for (int row = 0; row < grid->count(); ++row) {
        if (grid->item(row)->toolTip() == name) {
            return row;
        }
    }
    return -1;
}

bool hasInk(const QImage& image)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).alpha() > 0) {
                return true;
            }
        }
    }
    return false;
}

bool defineWithWarning(PicturaMainWindow& window, const QString& name, QString* warning)
{
    const DefineResult result = runDefine(window, name, true);
    if (warning) {
        *warning = result.warning;
    }
    return result.warned;
}

} // namespace

class ExtendedBrushTipsTest : public QObject {
    Q_OBJECT
private slots:
    void defineBrushRegistersPreset();
    void invalidOrCancelledDefineDoesNotAddPreset();
    void offsetSelectionCapturesAndPaints();
    void blankSelectionIsRefused();
    void sampleSizeAndHardnessFollowTheTip();
    void savedSampledPresetPreviewsAndPaints();
    void standardPresetsStillPaint();
    void brushPresetsButtonOpensPicker();
    void browseSharedBrushes();
    void restoreBrushSettings();
    void pickerMenuAndNewBrushDialog();
    void newBrushKeepsDabGeometry();
    void newBrushOptionsRoundTrip();
    void newBristleBrushKeepsItsSettings();
    void bristlePreviewsFitTheirIcon();
    void pickerRenameDeleteAndSearch();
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
    QVERIFY(!row.preview.isNull());
    bool previewHasInk = false;
    for (int y = 0; y < row.preview.height() && !previewHasInk; ++y) {
        for (int x = 0; x < row.preview.width(); ++x) {
            if (row.preview.pixelColor(x, y).alpha() > 0) {
                previewHasInk = true;
                break;
            }
        }
    }
    QVERIFY(previewHasInk);
    PresetStore reloaded;
    QCOMPARE(reloaded.rows(PresetType::Brushes).last().native, row.native);
    QVERIFY(!reloaded.rows(PresetType::Brushes).last().preview.isNull());
    auto* picker = fixture.options ? fixture.options->brushPicker() : nullptr;
    QVERIFY(picker);
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    QVERIFY(grid);
    const int rowIndex = gridRowForName(picker, QStringLiteral("Asymmetric Brush"));
    QVERIFY(rowIndex >= 0);
    QVERIFY(!grid->item(rowIndex)->icon().isNull());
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

void ExtendedBrushTipsTest::offsetSelectionCapturesAndPaints()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    QImage source(32, 24, QImage::Format_ARGB32);
    source.fill(Qt::white);
    for (int y = 8; y < 18; ++y) {
        for (int x = 12; x < 22; ++x) {
            source.setPixelColor(x, y, Qt::black);
        }
    }
    paint_fixture::Fixture subject(*fixture.window, source, QStringLiteral("offset_sample"));
    QVERIFY(subject.ok());
    QVERIFY(subject.view->select_rect(8, 4, 18, 18, QStringLiteral("new"), 0.0));
    fixture.window->registry()->refresh();
    QVERIFY(fixture.window->registry()->action(kDefine)->isEnabled());
    QVERIFY(define(*fixture.window, QStringLiteral("Offset Brush"), true));
    auto& store = PresetStore::current();
    const auto& row = store.rows(PresetType::Brushes).last();
    QCOMPARE(row.name, QStringLiteral("Offset Brush"));
    QCOMPARE(row.values.value(QStringLiteral("sampleSize")).toInt(), 18);
    QVERIFY(hasInk(row.preview));
    auto* picker = fixture.options ? fixture.options->brushPicker() : nullptr;
    QVERIFY(picker);
    picker->choosePresetForTest(store.rows(PresetType::Brushes).size() - 1);
    QCOMPARE(fixture.paint->sampledSize(), 18);
    QVERIFY(hasInk(fixture.paint->sampledPreview()));
    fixture.window->setActiveTool(ToolId::Brush);
    fixture.controller->setForeground(Qt::black);
    const QImage before = subject.view->image();
    auto* canvas = subject.canvas;
    emit canvas->mousePressed(QPointF(5, 5), Qt::LeftButton, Qt::NoModifier);
    emit canvas->mouseMoved(QPointF(8, 5));
    emit canvas->mouseReleased(QPointF(8, 5));
    QCoreApplication::processEvents();
    QVERIFY(subject.view->image() != before);
}

void ExtendedBrushTipsTest::blankSelectionIsRefused()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* view = fixture.window->activeView();
    QVERIFY(view);
    QVERIFY(view->select_rect(4, 3, 24, 18, QStringLiteral("new"), 0.0));
    fixture.window->registry()->refresh();
    QVERIFY(fixture.window->registry()->action(kDefine)->isEnabled());
    auto& store = PresetStore::current();
    const auto count = store.rows(PresetType::Brushes).size();
    QString warning;
    QVERIFY(defineWithWarning(*fixture.window, QStringLiteral("Blank Brush"), &warning));
    QVERIFY2(warning.contains(QStringLiteral("no dark pixels")), qPrintable(warning));
    QCOMPARE(store.rows(PresetType::Brushes).size(), count);
}

void ExtendedBrushTipsTest::sampleSizeAndHardnessFollowTheTip()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    QImage source(12, 9, QImage::Format_ARGB32);
    source.fill(Qt::black);
    paint_fixture::Fixture subject(*fixture.window, source, QStringLiteral("sample_size"));
    QVERIFY(subject.ok());
    QVERIFY(subject.view->select_rect(1, 1, 8, 5, QStringLiteral("new"), 0.0));
    auto& store = PresetStore::current();
    const auto index = store.rows(PresetType::Brushes).size();
    const QString name = QStringLiteral("Size fixture");
    QVERIFY(define(*fixture.window, name, true));
    QCOMPARE(store.rows(PresetType::Brushes).size(), index + 1);
    QCOMPARE(store.rows(PresetType::Brushes).at(index).name, name);
    BrushPresetPicker picker(fixture.controller, fixture.window.get());
    fixture.paint->setSize(31);
    picker.choosePresetForTest(index);
    QCOMPARE(fixture.paint->size(), 8);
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

void ExtendedBrushTipsTest::savedSampledPresetPreviewsAndPaints()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    QImage source(16, 10, QImage::Format_ARGB32);
    source.fill(Qt::white);
    for (int y = 1; y < 9; ++y) {
        for (int x = 2; x < 7; ++x) {
            source.setPixelColor(x, y, Qt::black);
        }
    }
    paint_fixture::Fixture subject(*fixture.window, source, QStringLiteral("sampled_paint"));
    QVERIFY(subject.ok());
    QVERIFY(subject.view->select_rect(0, 0, 16, 10, QStringLiteral("new"), 0.0));
    fixture.window->registry()->refresh();
    QVERIFY(define(*fixture.window, QStringLiteral("Asymmetric Paint"), true));
    auto* picker = fixture.options->brushPicker();
    QVERIFY(picker);
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    QVERIFY(grid);
    const int row = gridRowForName(picker, QStringLiteral("Asymmetric Paint"));
    QVERIFY(row >= 0);
    QVERIFY(!grid->item(row)->icon().isNull());
    picker->choosePresetForTest(PresetStore::current().rows(PresetType::Brushes).size() - 1);
    QCOMPARE(fixture.paint->sampledSize(), 16);
    QVERIFY(!fixture.paint->sampledPreview().isNull());
    QVERIFY(!fixture.paint->sampledPreset().isEmpty());
    fixture.window->setActiveTool(ToolId::Brush);
    fixture.controller->setForeground(Qt::black);
    const QImage before = subject.view->image();
    auto* canvas = subject.canvas;
    emit canvas->mousePressed(QPointF(6, 5), Qt::LeftButton, Qt::NoModifier);
    emit canvas->mouseMoved(QPointF(10, 5));
    emit canvas->mouseReleased(QPointF(10, 5));
    QCoreApplication::processEvents();
    QVERIFY(subject.view->image() != before);
}

void ExtendedBrushTipsTest::standardPresetsStillPaint()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* picker = fixture.options->brushPicker();
    QVERIFY(picker);
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    QVERIFY(grid);
    fixture.controller->setForeground(Qt::black);
    const int hardRound9 = gridRowForName(picker, QStringLiteral("Hard Round 9"));
    QVERIFY(hardRound9 >= 0);
    picker->choosePresetForTest(grid->item(hardRound9)->data(Qt::UserRole).toInt());
    auto* view = fixture.window->activeView();
    const QImage beforeHard = view->image();
    fixture.draw(true);
    QCoreApplication::processEvents();
    QVERIFY(view->image() != beforeHard);
    const int softRound21 = gridRowForName(picker, QStringLiteral("Soft Round 21"));
    QVERIFY(softRound21 >= 0);
    picker->choosePresetForTest(grid->item(softRound21)->data(Qt::UserRole).toInt());
    const QImage beforeSoft = view->image();
    fixture.draw(true);
    QCoreApplication::processEvents();
    QVERIFY(view->image() != beforeSoft);
}

void ExtendedBrushTipsTest::browseSharedBrushes()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* action = fixture.window->registry()->action(QStringLiteral("window.panels.brush.presets"));
    QVERIFY(action && action->isEnabled() && action->isCheckable());
    action->trigger();
    auto* list = fixture.window->findChild<QListWidget*>(QStringLiteral("brushPresetsList"));
    auto* preview = fixture.window->findChild<QLabel*>(QStringLiteral("brushPresetsStroke"));
    QVERIFY(list && preview);
    QTRY_VERIFY(list->isVisible());
    QCOMPARE(list->count(), PresetStore::current().rows(PresetType::Brushes).size());
    QVERIFY(list->count() > 1);
    for (int i = 0; i < 6; ++i) {
        auto* mode = fixture.window->findChild<QAction*>(QStringLiteral("brushPresetDisplay%1").arg(i));
        QVERIFY(mode);
        mode->trigger();
        QCOMPARE(list->item(0)->icon().isNull(), i == 0);
    }
    fixture.paint->setSize(4999);
    QCoreApplication::processEvents();
    list->doItemsLayout();
    list->scrollToTop();
    auto* viewport = list->viewport();
    const auto centre = list->visualItemRect(list->item(0)).intersected(viewport->rect()).center();
    QVERIFY(viewport->rect().contains(centre));
    QCOMPARE(list->itemAt(centre), list->item(0));
    // The offscreen platform may not deliver a global cursor warp to the dock.
    // Send the move through the viewport so the view still performs hit testing.
    auto move = [viewport](QPoint point) {
        QMouseEvent event(QEvent::MouseMove, point, viewport->mapToGlobal(point),
                          Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(viewport, &event);
    };
    move(QPoint(-1, -1));
    QSignalSpy entered(list, &QListWidget::itemEntered);
    move(centre);
    QCOMPARE(entered.count(), 1);
    QTRY_VERIFY(!preview->pixmap().isNull());
    QTest::mouseClick(viewport, Qt::LeftButton, Qt::NoModifier, centre);
    QVERIFY(fixture.paint->size() != 4999);
    QVERIFY(list->isVisible());
    fixture.options->brushPicker()->choosePresetForTest(1);
    QCOMPARE(list->currentRow(), 1);
}

void ExtendedBrushTipsTest::restoreBrushSettings()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto& store = PresetStore::current();
    QVERIFY(store.reset(PresetType::Brushes, false));
    auto* paint = fixture.paint;
    BrushMediaOptions media;
    media.kind = 1;
    media.shape = 2;
    media.softness = 71;
    paint->setTipAngle(35);
    paint->setFlip(true, false);
    paint->setAirbrush(true);
    paint->setMedia(media);
    BrushDynamics dynamics;
    dynamics.shapeEnabled = true;
    dynamics.sizeJitter = 37;
    dynamics.colorEnabled = true;
    dynamics.hueJitter = 26;
    paint->setDynamics(dynamics);
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("My Crayon"), true));
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString file = directory.filePath(QStringLiteral("tips.abr"));
    const auto& rows = store.rows(PresetType::Brushes);
    QString error;
    QVERIFY2(savePresetFile(file, PresetType::Brushes, rows, &error), qPrintable(error));
    const auto loaded = readPresetFile(file, PresetType::Brushes);
    QVERIFY2(loaded.ok, qPrintable(loaded.diagnostics));
    QCOMPARE(loaded.rows.size(), rows.size());
    QCOMPARE(loaded.rows.first().name, rows.first().name);
    QCOMPARE(loaded.rows.last().name, QStringLiteral("My Crayon"));
    QVERIFY(store.replace(PresetType::Brushes, loaded.rows));
    paint->setMedia({});
    dynamics.sizeJitter = 0;
    paint->setFlip(false, false);
    paint->setAirbrush(false);
    dynamics.hueJitter = 42;
    dynamics.lockColor = true;
    paint->setDynamics(dynamics);
    fixture.options->brushPicker()->choosePresetForTest(int(loaded.rows.size() - 1));
    QCOMPARE(paint->media().kind, 1);
    QCOMPARE(paint->media().shape, 2);
    QCOMPARE(paint->media().softness, 71);
    QVERIFY(paint->flipX() && !paint->flipY());
    QCOMPARE(paint->tipAngle(), 35);
    QCOMPARE(paint->angle(), -35);
    QVERIFY(paint->airbrush());
    QCOMPARE(paint->dynamics().sizeJitter, 37);
    QCOMPARE(paint->dynamics().hueJitter, 42);
    QVERIFY(paint->sampledPreset().isEmpty());
}

void ExtendedBrushTipsTest::brushPresetsButtonOpensPicker()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* button = fixture.panel->findChild<QPushButton*>(QStringLiteral("brushPresetsButton"));
    QVERIFY(button);
    QVERIFY(button->isEnabled());
    QVERIFY(!button->toolTip().contains(QStringLiteral("not implemented")));
    button->click();
    QCoreApplication::processEvents();
    auto* picker = fixture.window->findChild<BrushPresetPicker*>();
    QVERIFY(picker);
    QVERIFY(picker->isVisible());
    QVERIFY(picker->presetCount() >= 50);
    picker->hide();
}

void ExtendedBrushTipsTest::pickerMenuAndNewBrushDialog()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* picker = fixture.options->brushPicker();
    QVERIFY(picker);
    auto* cog = picker->findChild<QToolButton*>(QStringLiteral("brushPickerMenuButton"));
    QVERIFY(cog);
    QMenu* menu = cog->menu();
    QVERIFY(menu);
    QStringList labels;
    for (QAction* action : menu->actions()) {
        if (!action->isSeparator()) {
            labels << action->text();
        }
    }
    QVERIFY(labels.contains(QStringLiteral("New Brush Preset\u2026")));
    QVERIFY(labels.contains(QStringLiteral("Rename Brush\u2026")));
    QVERIFY(labels.contains(QStringLiteral("Delete Brush\u2026")));
    QVERIFY(labels.contains(QStringLiteral("Brush Name")));
    QVERIFY(labels.contains(QStringLiteral("Show Additional Preset Info")));
    QVERIFY(labels.contains(QStringLiteral("Show Search Bar")));
    QVERIFY(labels.contains(QStringLiteral("Append Default Brushes\u2026")));
    QVERIFY(labels.contains(QStringLiteral("Import Brushes\u2026")));
    QVERIFY(labels.contains(QStringLiteral("Export Selected Brushes\u2026")));
    auto* getMore = menu->findChild<QAction*>(QStringLiteral("brushPickerActionGetMore"));
    QVERIFY(getMore && !getMore->isEnabled());
    auto* group = menu->findChild<QAction*>(QStringLiteral("brushPickerActionNewGroup"));
    QVERIFY(group && group->isEnabled());

    auto& store = PresetStore::current();
    const int count = store.rows(PresetType::Brushes).size();
    fixture.controller->setForeground(QColor(0x12, 0x34, 0x56));
    bool defaultsSeen = false;
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("My New Brush"), true, true, true, true,
                           &defaultsSeen));
    QVERIFY(defaultsSeen);
    QCOMPARE(store.rows(PresetType::Brushes).size(), count + 1);
    const auto& row = store.rows(PresetType::Brushes).last();
    QCOMPARE(row.name, QStringLiteral("My New Brush"));
    QCOMPARE(row.values.value(QStringLiteral("sampleSize")).toInt(), fixture.paint->size());
    QCOMPARE(row.values.value(QStringLiteral("fgColor")).toString(), QStringLiteral("#123456"));
    QVERIFY(!row.preview.isNull());
    QVERIFY(hasInk(row.preview));
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    QVERIFY(grid);
    QVERIFY(gridRowForName(picker, QStringLiteral("My New Brush")) >= 0);
    QVERIFY(!fixture.paint->sampledPreset().isEmpty());
    QVERIFY(hasInk(fixture.paint->sampledPreview()));
    const QImage before = fixture.window->activeView()->image();
    fixture.controller->setForeground(Qt::black);
    fixture.draw(true);
    QCoreApplication::processEvents();
    QVERIFY(fixture.window->activeView()->image() != before);

    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("Cancelled Brush"), false));
    QCOMPARE(store.rows(PresetType::Brushes).size(), count + 1);
}

void ExtendedBrushTipsTest::newBrushKeepsDabGeometry()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* view = fixture.window->activeView();
    auto* canvas = fixture.window->imageView();
    fixture.controller->setForeground(Qt::black);
    fixture.paint->setSize(32);
    fixture.paint->setHardness(100);
    fixture.paint->setRoundness(50);
    fixture.paint->setTipAngle(90);

    const QImage original = view->image();
    const auto dabBounds = [&] {
        const QPointF center(32, 24);
        emit canvas->mousePressed(center, Qt::LeftButton, Qt::NoModifier);
        emit canvas->mouseReleased(center);
        QCoreApplication::processEvents();
        const QImage painted = view->image();
        QRect bounds;
        for (int y = 0; y < painted.height(); ++y) {
            for (int x = 0; x < painted.width(); ++x) {
                if (painted.pixel(x, y) != original.pixel(x, y)) {
                    bounds |= QRect(x, y, 1, 1);
                }
            }
        }
        return bounds;
    };
    const QRect before = dabBounds();
    QVERIFY(before.height() > before.width());
    QVERIFY(view->undo());

    auto& store = PresetStore::current();
    const auto count = store.rows(PresetType::Brushes).size();
    const QString name = QStringLiteral("Rotated Ellipse");
    QVERIFY(createNewBrush(*fixture.window, name, true));
    QCOMPARE(store.rows(PresetType::Brushes).size(), count + 1);
    QCOMPARE(store.rows(PresetType::Brushes).last().name, name);
    QVERIFY(!fixture.paint->sampledPreset().isEmpty());
    const QRect restored = dabBounds();
    QVERIFY(restored.height() > restored.width());
    QVERIFY(qAbs(restored.width() - before.width()) <= 2);
    QVERIFY(qAbs(restored.height() - before.height()) <= 2);
}

void ExtendedBrushTipsTest::newBrushOptionsRoundTrip()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* picker = fixture.options->brushPicker();
    QVERIFY(picker);
    auto& store = PresetStore::current();
    const int first = store.rows(PresetType::Brushes).size();

    fixture.paint->setSize(72);
    fixture.paint->setOpacity(54);
    fixture.paint->setFlow(28);
    fixture.paint->setMode(QStringLiteral("multiply"));
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("Tip Only"), true, false, false));

    fixture.paint->setSize(94);
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("With Tool Settings"), true));
    QCOMPARE(store.rows(PresetType::Brushes).size(), first + 2);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString file = directory.filePath(QStringLiteral("brushes.kpset"));
    const auto& rows = store.rows(PresetType::Brushes);
    QVERIFY(savePresetFile(file, PresetType::Brushes, {rows.at(first), rows.at(first + 1)}));
    const auto loaded = readPresetFile(file, PresetType::Brushes);
    QVERIFY(loaded.ok);
    QCOMPARE(loaded.rows.size(), 2);
    QVERIFY(store.replace(PresetType::Brushes, loaded.rows));

    fixture.paint->setSize(20);
    fixture.paint->setOpacity(93);
    fixture.paint->setFlow(81);
    fixture.paint->setMode(QStringLiteral("normal"));
    picker->choosePresetForTest(0);
    QCOMPARE(fixture.paint->size(), 20);
    QCOMPARE(fixture.paint->opacity(), 93);
    QCOMPARE(fixture.paint->flow(), 81);
    QCOMPARE(fixture.paint->mode(), QStringLiteral("normal"));
    QCOMPARE(fixture.paint->sampledSize(), 72);
    auto* sampleSize = picker->findChild<QPushButton*>(QStringLiteral("brushPickerSampleSize"));
    QVERIFY(sampleSize);
    sampleSize->click();
    QCOMPARE(fixture.paint->size(), 72);

    picker->choosePresetForTest(1);
    QCOMPARE(fixture.paint->size(), 94);
    QCOMPARE(fixture.paint->sampledSize(), 72);
    QCOMPARE(fixture.paint->opacity(), 54);
    QCOMPARE(fixture.paint->flow(), 28);
    QCOMPARE(fixture.paint->mode(), QStringLiteral("multiply"));
}

void ExtendedBrushTipsTest::newBristleBrushKeepsItsSettings()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* picker = fixture.options->brushPicker();
    QVERIFY(picker);
    auto* paint = fixture.paint;
    auto& store = PresetStore::current();
    const int first = store.rows(PresetType::Brushes).size();
    paint->setBristleEnabled(true);
    paint->setBristleShape(7);
    paint->setBristleDensity(41);
    paint->setBristleLength(430);
    paint->setBristleThickness(160);
    paint->setBristleStiffness(23);
    paint->setTipAngle(35);
    paint->setSpacing(12);
    paint->setSize(64);
    paint->setOpacity(54);
    paint->setFlow(100);
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("Bristle Sized"), true));
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("Bristle Tip Only"), true, false, false));

    QTemporaryDir directory;
    const QString file = directory.filePath(QStringLiteral("brushes.kpset"));
    const auto rows = store.rows(PresetType::Brushes);
    QCOMPARE(rows.size(), first + 2);
    QVERIFY(savePresetFile(file, PresetType::Brushes, {rows.at(first), rows.at(first + 1)}));
    const auto loaded = readPresetFile(file, PresetType::Brushes);
    QVERIFY2(loaded.ok, qPrintable(loaded.diagnostics));
    QVERIFY(hasInk(loaded.rows.first().preview));
    QVERIFY(store.replace(PresetType::Brushes, loaded.rows));

    // A bristle tip cannot be a Dual Brush tip.
    auto* dual = fixture.window->findChild<QComboBox*>(QStringLiteral("dynDualTip"));
    QVERIFY(dual && dual->count() > 0);
    QCOMPARE(dual->findText(QStringLiteral("Bristle Sized")), -1);

    for (const int index : {0, 1}) {
        paint->setBristleEnabled(false);
        paint->setBristleShape(0);
        paint->setBristleDensity(50);
        paint->setBristleLength(50);
        paint->setBristleThickness(50);
        paint->setBristleStiffness(50);
        paint->setTipAngle(0);
        paint->setSpacing(25);
        paint->setSize(20);
        paint->setOpacity(93);
        picker->choosePresetForTest(index);
        QVERIFY(paint->bristleEnabled());
        QCOMPARE(paint->sampledSize(), 0);
        QCOMPARE(paint->bristleShape(), 7);
        QCOMPARE(paint->bristleDensity(), 41);
        QCOMPARE(paint->bristleLength(), 430);
        QCOMPARE(paint->bristleThickness(), 160);
        QCOMPARE(paint->bristleStiffness(), 23);
        QCOMPARE(paint->tipAngle(), 35);
        QCOMPARE(paint->spacing(), 12);
        QCOMPARE(paint->size(), index == 0 ? 64 : 20);
        QCOMPARE(paint->opacity(), index == 0 ? 54 : 93);
    }
    QVERIFY(store.reset(PresetType::Brushes, false));
}

void ExtendedBrushTipsTest::bristlePreviewsFitTheirIcon()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* paint = fixture.paint;
    paint->setBristleEnabled(true);
    paint->setBristleLength(500);
    paint->setBristleThickness(200);
    paint->setSize(200);
    for (int shape = 0; shape < pictura::PaintOptions::kBristleShapeCount; ++shape) {
        paint->setBristleShape(shape);
        const QImage icon =
            BrushPresetPicker::tipIcon(pictura::paintTip(*paint), 64).toImage();
        QVERIFY(hasInk(icon));
        for (int i = 0; i < 64; ++i) {
            QCOMPARE(icon.pixelColor(i, 0).alpha(), 0);
            QCOMPARE(icon.pixelColor(i, 63).alpha(), 0);
            QCOMPARE(icon.pixelColor(0, i).alpha(), 0);
            QCOMPARE(icon.pixelColor(63, i).alpha(), 0);
        }
    }
}

void ExtendedBrushTipsTest::pickerRenameDeleteAndSearch()
{
    Fixture fixture;
    QVERIFY(fixture.open());
    auto* picker = fixture.options->brushPicker();
    QVERIFY(picker);
    auto* grid = picker->findChild<QListWidget*>(QStringLiteral("brushPickerGrid"));
    QVERIFY(grid);
    QVERIFY(createNewBrush(*fixture.window, QStringLiteral("Temp Brush"), true));
    auto& store = PresetStore::current();
    const int count = store.rows(PresetType::Brushes).size();
    int row = gridRowForName(picker, QStringLiteral("Temp Brush"));
    QVERIFY(row >= 0);
    grid->setCurrentRow(row);
    QVERIFY(renameBrush(*fixture.window, picker, QStringLiteral("Renamed Brush")));
    QCOMPARE(store.rows(PresetType::Brushes).last().name, QStringLiteral("Renamed Brush"));
    QVERIFY(gridRowForName(picker, QStringLiteral("Renamed Brush")) >= 0);
    QCOMPARE(gridRowForName(picker, QStringLiteral("Temp Brush")), -1);

    auto* menu = picker->findChild<QMenu*>(QStringLiteral("brushPickerMenu"));
    QVERIFY(menu);
    auto* searchAction = menu->findChild<QAction*>(QStringLiteral("brushPickerActionSearch"));
    QVERIFY(searchAction);
    auto* search = picker->findChild<QLineEdit*>(QStringLiteral("brushPickerSearch"));
    QVERIFY(search && !search->isHidden());
    search->setText(QStringLiteral("Renamed"));
    QCOMPARE(grid->count(), 2);
    QCOMPARE(grid->item(1)->toolTip(), QStringLiteral("Renamed Brush"));
    search->clear();
    searchAction->trigger();
    QVERIFY(search->isHidden());

    row = gridRowForName(picker, QStringLiteral("Renamed Brush"));
    QVERIFY(row >= 0);
    grid->setCurrentRow(row);
    auto* removeAction = menu->findChild<QAction*>(QStringLiteral("brushPickerActionDelete"));
    QVERIFY(removeAction);
    removeAction->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(store.rows(PresetType::Brushes).size(), count - 1);
    QCOMPARE(gridRowForName(picker, QStringLiteral("Renamed Brush")), -1);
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
