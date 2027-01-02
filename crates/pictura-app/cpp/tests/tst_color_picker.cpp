// The Color Picker's hex shorthand/prefix parsing and Add to Swatches action
// (#603): the field accepts #/0x prefixes and three-digit shorthand, and the
// dialog appends its current colour to the Swatches grid.

#include <QtTest/QtTest>

#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QCursor>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QColorDialog>
#include <QtWidgets/QDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include "color_models.h"
#include "color_picker_dialog.h"
#include "frame.h"
#include "hud_color_picker.h"
#include "image_view.h"
#include "preferences_dialog.h"
#include "tools.h"
#include "panels/brush_preset_picker.h"
#include "panels/color_panel.h"
#include "panels/swatches_panel.h"
#include "session.h"
#include "preferences.h"

#include "api/engine_bridge.h"
#include "api/layers_bridge.h"

#include "qt_test_support.h"

#include <cmath>

namespace {

// A paste: the text lands in the field and the edit signal fires, without
// depending on the platform keyboard layout for '#' and 'x'.
void enterHex(QLineEdit* hex, const QString& text)
{
    hex->setText(text);
    QMetaObject::invokeMethod(hex, "textEdited", Q_ARG(QString, text));
}

QDialog* findSwatchNamePrompt(const QDialog& picker)
{
    if (auto* prompt = picker.findChild<QDialog*>(QStringLiteral("swatchNameDialog"))) {
        return prompt;
    }
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (widget->objectName() == QStringLiteral("swatchNameDialog")) {
            return qobject_cast<QDialog*>(widget);
        }
    }
    return nullptr;
}

} // namespace

class ColorPickerTest : public QObject {
    Q_OBJECT

private slots:
    void hexAcceptsPrefixes();
    void hexShorthandExpandsOnCommit();
    void invalidHexLeavesColor();
    void addToSwatchesAppendsCurrentColor();
    void addToSwatchesCancelsCleanly();
    void addToSwatchesIsDisabledWithoutPanel();
    void labEditUpdatesRgb();
    void webAlertAppearsAndSnaps();
    void gamutAlertAppliesClosest();
    void cmykFieldsUpdate();
    void cmykFieldsUsePickerService();
    void alertsHiddenInGamut();
    void fieldDragUpdatesEverySample();
    void fieldCursorIsACircle();
    void defaultAdobePicker();
    void pickerPreferenceSurvivesRestart();
    void systemPickerReturnsColor();
    void colorPanelSwatchClickSelectsActive();
    void colorPanelSwatchDoubleClickOpensPicker();
    void colorPanelRgbFieldsEditActiveSwatch();
    void colorPanelHexFieldEditsActiveSwatch();
    void colorPanelFieldsFollowState();
    void hudOpeningGestureDoesNotPick();
    void hudGestureCommitsForeground();
    void hudDismissalRoutesBrushMenu();
    void hudIgnoresOtherInput();
    void hudWheelPreferencePersists();
    void hudModeSwitchKeepsColor();
    void hudSpaceLocksLastAxis();
    void hudAltSamplesCanvas();
    void hudAltSamplesThePixelUnderThePointer();
    void hudCancellationDiscardsCandidate();
    void hudMissingReleaseDoesNotBlockNextPress();
};

void ColorPickerTest::hexAcceptsPrefixes()
{
    pictura::ColorPickerDialog dialog(QColor(0, 0, 0));
    auto* hex = dialog.findChild<QLineEdit*>(QStringLiteral("colorPickerHex"));
    QVERIFY2(hex, "hex field present");

    enterHex(hex, QStringLiteral("#aabbcc"));
    QCOMPARE(dialog.selectedColor(), QColor(0xaa, 0xbb, 0xcc));

    enterHex(hex, QStringLiteral("0xAABBCC"));
    QCOMPARE(dialog.selectedColor(), QColor(0xaa, 0xbb, 0xcc));
}

void ColorPickerTest::hexShorthandExpandsOnCommit()
{
    pictura::ColorPickerDialog dialog(QColor(1, 2, 3));
    auto* hex = dialog.findChild<QLineEdit*>(QStringLiteral("colorPickerHex"));
    QVERIFY2(hex, "hex field present");

    enterHex(hex, QStringLiteral("#123"));
    QCOMPARE(dialog.selectedColor(), QColor(1, 2, 3));

    QMetaObject::invokeMethod(hex, "editingFinished");
    QCOMPARE(dialog.selectedColor(), QColor(0x11, 0x22, 0x33));
    QCOMPARE(hex->text(), QStringLiteral("112233"));
}

void ColorPickerTest::invalidHexLeavesColor()
{
    pictura::ColorPickerDialog dialog(QColor(1, 2, 3));
    auto* hex = dialog.findChild<QLineEdit*>(QStringLiteral("colorPickerHex"));
    QVERIFY2(hex, "hex field present");

    enterHex(hex, QStringLiteral("#12"));
    QMetaObject::invokeMethod(hex, "editingFinished");

    QCOMPARE(dialog.selectedColor(), QColor(1, 2, 3));
    QCOMPARE(hex->text(), QStringLiteral("010203"));
}

void ColorPickerTest::addToSwatchesAppendsCurrentColor()
{
    pictura::SwatchGrid grid;
    pictura::ColorPickerDialog dialog(QColor(0x12, 0x34, 0x56), nullptr, QString(), &grid);
    dialog.show();
    auto* button = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerAddToSwatches"));
    QVERIFY2(button && button->isEnabled(), "Add to Swatches enabled with a panel");

    QString suggested;
    QTimer::singleShot(0, &dialog, [&] {
        QDialog* prompt = findSwatchNamePrompt(dialog);
        if (!prompt) {
            return;
        }
        auto* edit = prompt->findChild<QLineEdit*>(QStringLiteral("swatchNameEdit"));
        if (!edit) {
            prompt->reject();
            return;
        }
        suggested = edit->text();
        edit->setText(QStringLiteral("Mine"));
        prompt->accept();
    });
    // Unblock the modal loop if the prompt was not found, so a wiring mistake
    // fails the assertions instead of hanging the suite.
    QTimer::singleShot(2000, &dialog, [&] {
        if (QDialog* prompt = findSwatchNamePrompt(dialog)) {
            prompt->reject();
        }
    });

    const int before = grid.swatches().size();
    button->click();

    QCOMPARE(suggested, QStringLiteral("Swatch 1"));
    QCOMPARE(grid.swatches().size(), before + 1);
    QCOMPARE(grid.swatches().last().color, QColor(0x12, 0x34, 0x56));
    QCOMPARE(grid.swatches().last().name, QStringLiteral("Mine"));
    QVERIFY2(dialog.isVisible(), "the picker stays open");
    dialog.hide();
}

void ColorPickerTest::addToSwatchesCancelsCleanly()
{
    pictura::SwatchGrid grid;
    pictura::ColorPickerDialog dialog(QColor(0x12, 0x34, 0x56), nullptr, QString(), &grid);
    auto* button = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerAddToSwatches"));
    QVERIFY2(button && button->isEnabled(), "Add to Swatches enabled with a panel");

    QTimer::singleShot(0, &dialog, [&] {
        if (QDialog* prompt = findSwatchNamePrompt(dialog)) {
            prompt->reject();
        }
    });
    QTimer::singleShot(2000, &dialog, [&] {
        if (QDialog* prompt = findSwatchNamePrompt(dialog)) {
            prompt->reject();
        }
    });

    const int before = grid.swatches().size();
    button->click();
    QCOMPARE(grid.swatches().size(), before);
}

void ColorPickerTest::addToSwatchesIsDisabledWithoutPanel()
{
    pictura::ColorPickerDialog dialog(QColor(0x12, 0x34, 0x56));
    auto* button = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerAddToSwatches"));
    QVERIFY2(button, "Add to Swatches button present");
    QVERIFY2(!button->isEnabled(), "disabled without a Swatches panel");
}

// Typing Lab values re-derives RGB and hex through the shared D50 conversion.
void ColorPickerTest::labEditUpdatesRgb()
{
    pictura::ColorPickerDialog dialog(QColor(0, 0, 0));
    auto* l = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerL"));
    auto* a = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerLabA"));
    auto* b = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerLabB"));
    auto* hex = dialog.findChild<QLineEdit*>(QStringLiteral("colorPickerHex"));
    QVERIFY(l && a && b && hex);
    {
        const QSignalBlocker blockL(l);
        const QSignalBlocker blockA(a);
        l->setValue(60);
        a->setValue(20);
    }
    b->setValue(-30);
    const QColor expected = pictura::labToRgb(60, 20, -30);
    QCOMPARE(dialog.selectedColor(), expected);
    QCOMPARE(hex->text(), expected.name().mid(1).toUpper());

    double back[3] = {0.0, 0.0, 0.0};
    pictura::rgbToLab(expected, &back[0], &back[1], &back[2]);
    QVERIFY(std::abs(back[0] - 60.0) < 1.0 && std::abs(back[1] - 20.0) < 1.5
            && std::abs(back[2] + 30.0) < 1.5);
}

void ColorPickerTest::webAlertAppearsAndSnaps()
{
    pictura::ColorPickerDialog dialog(QColor(1, 2, 3));
    auto* alert = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerWebAlert"));
    QVERIFY2(alert, "web-safe alert present");
    QVERIFY2(!alert->isHidden(), "a non-web-safe colour shows the alert");
    alert->click();
    QCOMPARE(dialog.selectedColor(), QColor(0, 0, 0));
}

void ColorPickerTest::gamutAlertAppliesClosest()
{
    pictura::ColorPickerDialog dialog(QColor(0, 0, 255));
    auto* alert = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerGamutAlert"));
    QVERIFY2(alert, "gamut alert present");
    QVERIFY2(!alert->isHidden(), "saturated blue is outside the CMYK gamut");
    const uint32_t closest = pictura::picker_closest_rgb(0, 0, 255);
    alert->click();
    QCOMPARE(dialog.selectedColor().rgb() & 0xFFFFFFu, QColor::fromRgb(QRgb(closest)).rgb() & 0xFFFFFFu);
}

void ColorPickerTest::cmykFieldsUpdate()
{
    pictura::ColorPickerDialog dialog(QColor(200, 50, 100));
    auto* cyan = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerC"));
    auto* magenta = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerM"));
    auto* yellow = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerY"));
    auto* black = dialog.findChild<QSpinBox*>(QStringLiteral("colorPickerK"));
    QVERIFY(cyan && magenta && yellow && black);
    const int m = magenta->value();
    const int y = yellow->value();
    const int k = black->value();
    cyan->setValue(50);
    const uint32_t expected = pictura::picker_rgb(50, m, y, k);
    QCOMPARE(dialog.selectedColor().rgb() & 0xFFFFFFu,
             QColor::fromRgb(QRgb(expected)).rgb() & 0xFFFFFFu);
    auto* alert = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerGamutAlert"));
    QVERIFY2(alert && alert->isHidden(), "a profile CMYK value is printable");
}

// #1047: the fields, the Info panel's shared conversion, the edits and the
// alerts all read one installed pair.
void ColorPickerTest::cmykFieldsUsePickerService()
{
    const QColor color(200, 50, 100);
    pictura::ColorPickerDialog dialog(color);
    const auto expected = pictura::picker_cmyk(color.red(), color.green(), color.blue());
    const char* const names[] = {"colorPickerC", "colorPickerM", "colorPickerY", "colorPickerK"};
    for (int i = 0; i < 4; ++i) {
        auto* field = dialog.findChild<QSpinBox*>(QLatin1String(names[i]));
        QVERIFY(field);
        QCOMPARE(field->value(), int(expected[std::size_t(i)]));
    }
    const pictura::CmykPercent inks = pictura::rgbToCmyk(color);
    QCOMPARE(inks.c, double(expected[0]));
    QCOMPARE(inks.m, double(expected[1]));
    QCOMPARE(inks.y, double(expected[2]));
    QCOMPARE(inks.k, double(expected[3]));
}

void ColorPickerTest::alertsHiddenInGamut()
{
    pictura::ColorPickerDialog dialog(QColor(255, 255, 255));
    auto* web = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerWebAlert"));
    auto* gamut = dialog.findChild<QPushButton*>(QStringLiteral("colorPickerGamutAlert"));
    QVERIFY(web && gamut);
    QVERIFY(web->isHidden());
    QVERIFY(gamut->isHidden());
}

// #1037: every drag sample re-ran the gamut test, which rebuilt two lcms2
// transforms per call. The readouts must still follow each sample, and the
// sample cost must stay interactive.
void ColorPickerTest::fieldDragUpdatesEverySample()
{
    // Pure red keeps the plane's hue at exactly 0 (the Hue axis): the field
    // then runs saturation along x and brightness down y.
    pictura::ColorPickerDialog dialog(QColor(255, 0, 0));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* plane = dialog.findChild<pictura::ColorPlane*>();
    auto* hex = dialog.findChild<QLineEdit*>(QStringLiteral("colorPickerHex"));
    QVERIFY(plane && hex);
    const int w = plane->width();
    const int h = plane->height();
    QVERIFY(w > 1 && h > 1);

    const auto expectedHex = [w, h](const QPoint& pos) {
        const auto to255 = [](double t) { return int(qBound(0.0, t, 1.0) * 255.0 + 0.5); };
        const QColor c =
            QColor::fromHsv(0, to255(pos.x() / double(w - 1)), to255(1.0 - pos.y() / double(h - 1)));
        return c.name().mid(1).toUpper();
    };
    const auto send = [plane](QEvent::Type type, const QPoint& pos, Qt::MouseButton button) {
        QMouseEvent event(type, QPointF(pos), QPointF(plane->mapToGlobal(pos)), button,
                          Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(plane, &event);
    };

    constexpr int kSamples = 200;
    QElapsedTimer timer;
    timer.start();
    send(QEvent::MouseButtonPress, QPoint(0, 0), Qt::LeftButton);
    for (int i = 1; i <= kSamples; ++i) {
        // A zig-zag diagonal: saturated (out-of-gamut) reds through greys.
        const QPoint pos((i * 7) % w, (i * (h - 1)) / kSamples);
        send(QEvent::MouseMove, pos, Qt::NoButton);
        QCoreApplication::processEvents();
        QCOMPARE(hex->text(), expectedHex(pos));
    }
    const qint64 elapsed = timer.elapsed();
    send(QEvent::MouseButtonRelease, QPoint(0, h - 1), Qt::LeftButton);
    qInfo().noquote() << "color picker drag:" << kSamples << "samples in" << elapsed << "ms";
    // ponytail: a wall-clock budget; generous so a loaded CI runner passes, and
    // far under the per-sample transform rebuilds it guards against.
    QVERIFY2(elapsed < 3000, qPrintable(QStringLiteral("%1 ms").arg(elapsed)));
    dialog.reject();
}

// The field's pointer is the ring the field paints, not the platform crosshair.
void ColorPickerTest::fieldCursorIsACircle()
{
    pictura::ColorPickerDialog dialog(QColor(255, 0, 0));
    auto* plane = dialog.findChild<pictura::ColorPlane*>();
    QVERIFY2(plane, "colour field present");
    const QCursor c = plane->cursor();
    QVERIFY2(!c.pixmap().isNull(), "the field loads the circular cursor asset");
    QCOMPARE(c.shape(), Qt::BitmapCursor);
}

void ColorPickerTest::defaultAdobePicker()
{
    pictura::ColorPickerDialog::setPickerPreference(0);
    QCOMPARE(pictura::ColorPickerDialog::pickerPreference(), 0);
}

void ColorPickerTest::pickerPreferenceSurvivesRestart()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto state = pictura::loadPreferences();
    state.pickerChoice = 1;
    QVERIFY(pictura::savePreferences(pictura::loadPreferences(), state));
    QCOMPARE(pictura::loadPreferences().pickerChoice, 1);
    pictura::ColorPickerDialog::setPickerPreference(0);
}

void ColorPickerTest::systemPickerReturnsColor()
{
    pictura::ColorPickerDialog::setPickerPreference(1);
    QTimer::singleShot(0, []() {
        auto* dialog = qobject_cast<QColorDialog*>(QApplication::activeModalWidget());
        if (!dialog) {
            QTimer::singleShot(20, []() {
                if (auto* late = qobject_cast<QColorDialog*>(QApplication::activeModalWidget())) {
                    late->setCurrentColor(QColor(10, 200, 30));
                    late->accept();
                }
            });
            return;
        }
        dialog->setCurrentColor(QColor(10, 200, 30));
        dialog->accept();
    });
    const QColor chosen = pictura::ColorPickerDialog::getColor(QColor(1, 2, 3));
    pictura::ColorPickerDialog::setPickerPreference(0);
    QCOMPARE(chosen, QColor(10, 200, 30));
}

void ColorPickerTest::colorPanelSwatchClickSelectsActive()
{
    pictura::ColorState state;
    pictura::ColorPanel panel(&state);
    auto* fg = panel.findChild<QPushButton*>(QStringLiteral("colorPanelForeground"));
    auto* bg = panel.findChild<QPushButton*>(QStringLiteral("colorPanelBackground"));
    QVERIFY2(fg && bg, "foreground and background swatches present");
    QVERIFY(state.foregroundActive());

    bg->click();
    QVERIFY2(!state.foregroundActive(), "clicking the background swatch selects it");
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        QVERIFY2(!qobject_cast<pictura::ColorPickerDialog*>(widget),
                 "a single click does not open the picker");
    }

    fg->click();
    QVERIFY2(state.foregroundActive(), "clicking the foreground swatch selects it");
}

void ColorPickerTest::colorPanelSwatchDoubleClickOpensPicker()
{
    pictura::ColorPickerDialog::setPickerPreference(0);
    pictura::ColorState state;
    pictura::ColorPanel panel(&state);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    auto* fg = panel.findChild<QPushButton*>(QStringLiteral("colorPanelForeground"));
    QVERIFY2(fg, "foreground swatch present");

    bool opened = false;
    QTimer timer;
    timer.setInterval(10);
    connect(&timer, &QTimer::timeout, [&]() {
        pictura::ColorPickerDialog* dialog = nullptr;
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* candidate = qobject_cast<pictura::ColorPickerDialog*>(widget)) {
                dialog = candidate;
                break;
            }
        }
        if (!dialog) {
            return;
        }
        auto* picker = dialog->findChild<pictura::ColorPicker*>();
        if (!picker) {
            timer.stop();
            dialog->reject();
            return;
        }
        picker->setColor(QColor(12, 34, 56));
        opened = true;
        timer.stop();
        dialog->accept();
    });
    timer.start();
    QTest::mouseDClick(fg, Qt::LeftButton);
    timer.stop();
    QVERIFY2(opened, "double-clicking the swatch opens the color picker");
    QCOMPARE(state.foreground(), QColor(12, 34, 56));
    panel.hide();
}

void ColorPickerTest::colorPanelRgbFieldsEditActiveSwatch()
{
    pictura::ColorState state;
    pictura::ColorPanel panel(&state);
    auto* red = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelRed"));
    auto* green = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelGreen"));
    auto* blue = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelBlue"));
    auto* hex = panel.findChild<QLineEdit*>(QStringLiteral("colorPanelHex"));
    QVERIFY(red && green && blue && hex);
    QCOMPARE(red->value(), 0);
    QCOMPARE(green->value(), 0);
    QCOMPARE(blue->value(), 0);
    QCOMPARE(hex->text(), QStringLiteral("000000"));

    red->setValue(143);
    green->setValue(19);
    blue->setValue(19);
    QCOMPARE(state.foreground(), QColor(143, 19, 19));
    QCOMPARE(hex->text(), QStringLiteral("8F1313"));

    state.setForegroundActive(false);
    QCOMPARE(red->value(), 255);
    QCOMPARE(green->value(), 255);
    QCOMPARE(blue->value(), 255);
    QCOMPARE(hex->text(), QStringLiteral("FFFFFF"));

    green->setValue(204);
    QCOMPARE(state.background(), QColor(255, 204, 255));
    QCOMPARE(state.foreground(), QColor(143, 19, 19));
    QCOMPARE(red->value(), 255);
    QCOMPARE(blue->value(), 255);
    QCOMPARE(hex->text(), QStringLiteral("FFCCFF"));
}

void ColorPickerTest::colorPanelHexFieldEditsActiveSwatch()
{
    pictura::ColorState state;
    pictura::ColorPanel panel(&state);
    auto* hex = panel.findChild<QLineEdit*>(QStringLiteral("colorPanelHex"));
    auto* red = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelRed"));
    auto* green = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelGreen"));
    auto* blue = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelBlue"));
    QVERIFY(hex && red && green && blue);

    enterHex(hex, QStringLiteral("#aabbcc"));
    QCOMPARE(state.foreground(), QColor(0xaa, 0xbb, 0xcc));
    QCOMPARE(hex->text(), QStringLiteral("AABBCC"));
    QCOMPARE(red->value(), 0xaa);
    QCOMPARE(green->value(), 0xbb);
    QCOMPARE(blue->value(), 0xcc);

    enterHex(hex, QStringLiteral("0xAABBCC"));
    QCOMPARE(state.foreground(), QColor(0xaa, 0xbb, 0xcc));
    QCOMPARE(hex->text(), QStringLiteral("AABBCC"));

    enterHex(hex, QStringLiteral("#123"));
    QCOMPARE(state.foreground(), QColor(0xaa, 0xbb, 0xcc));
    QMetaObject::invokeMethod(hex, "editingFinished");
    QCOMPARE(state.foreground(), QColor(0x11, 0x22, 0x33));
    QCOMPARE(hex->text(), QStringLiteral("112233"));
    QCOMPARE(red->value(), 0x11);
    QCOMPARE(green->value(), 0x22);
    QCOMPARE(blue->value(), 0x33);

    enterHex(hex, QStringLiteral("#12"));
    QMetaObject::invokeMethod(hex, "editingFinished");
    QCOMPARE(state.foreground(), QColor(0x11, 0x22, 0x33));
    QCOMPARE(hex->text(), QStringLiteral("112233"));

    hex->setText(QStringLiteral("aabbcc"));
    hex->setCursorPosition(2);
    QMetaObject::invokeMethod(hex, "textEdited", Q_ARG(QString, hex->text()));
    QCOMPARE(state.foreground(), QColor(0xaa, 0xbb, 0xcc));
    QCOMPARE(hex->text(), QStringLiteral("AABBCC"));
    QCOMPARE(hex->cursorPosition(), 2);

    hex->setText(QStringLiteral("AA1BCC"));
    hex->setCursorPosition(3);
    QMetaObject::invokeMethod(hex, "textEdited", Q_ARG(QString, hex->text()));
    QCOMPARE(state.foreground(), QColor(0xaa, 0x1b, 0xcc));
    QCOMPARE(hex->text(), QStringLiteral("AA1BCC"));
    QCOMPARE(hex->cursorPosition(), 3);
}

void ColorPickerTest::colorPanelFieldsFollowState()
{
    pictura::ColorState state;
    pictura::ColorPanel panel(&state);
    auto* red = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelRed"));
    auto* green = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelGreen"));
    auto* blue = panel.findChild<QSpinBox*>(QStringLiteral("colorPanelBlue"));
    auto* hex = panel.findChild<QLineEdit*>(QStringLiteral("colorPanelHex"));
    QVERIFY(red && green && blue && hex);

    state.setForeground(QColor(12, 34, 56));
    QCOMPARE(red->value(), 12);
    QCOMPARE(green->value(), 34);
    QCOMPARE(blue->value(), 56);
    QCOMPARE(hex->text(), QStringLiteral("0C2238"));

    state.setForegroundActive(false);
    QCOMPARE(red->value(), 255);
    QCOMPARE(green->value(), 255);
    QCOMPARE(blue->value(), 255);
    QCOMPARE(hex->text(), QStringLiteral("FFFFFF"));

    state.setBackground(QColor(143, 19, 19));
    QCOMPARE(red->value(), 143);
    QCOMPARE(green->value(), 19);
    QCOMPARE(blue->value(), 19);
    QCOMPARE(hex->text(), QStringLiteral("8F1313"));
}

namespace {

struct HudFixture {
    pictura::test::ScopedStateHome state;
    std::unique_ptr<pictura::PicturaMainWindow> window;
    pictura::ImageView* canvas = nullptr;
    pictura::PictureView* view = nullptr;
    pictura::ToolController* tools = nullptr;

    bool open()
    {
        if (!state.isValid()) {
            return false;
        }
        window = pictura::test::makeMainWindow();
        if (!window || !window->newDocument(QStringLiteral("HUD"), 96, 96,
                                             QStringLiteral("rgb"), 8,
                                             QStringLiteral("white"))) {
            return false;
        }
        window->resize(900, 720);
        window->show();
        QApplication::processEvents();
        canvas = window->imageView();
        view = window->activeView();
        tools = window->findChild<pictura::ToolController*>();
        if (!canvas || !view || !tools) {
            return false;
        }
        tools->setActiveTool(pictura::ToolId::Brush);
        tools->setForeground(QColor(160, 40, 35));
        return true;
    }

    pictura::HudColorPicker* hud() const
    {
        return canvas->findChild<pictura::HudColorPicker*>();
    }

    QPoint anchor() const { return canvas->rect().center(); }

    void mouse(QEvent::Type type, QPoint point, Qt::MouseButton changed,
               Qt::MouseButtons held, Qt::KeyboardModifiers modifiers = Qt::NoModifier) const
    {
        QMouseEvent event(type, QPointF(point), QPointF(canvas->mapToGlobal(point)),
                          changed, held, modifiers);
        QApplication::sendEvent(canvas, &event);
    }

    void invoke() const
    {
        mouse(QEvent::MouseButtonPress, anchor(), Qt::RightButton, Qt::RightButton,
              Qt::ShiftModifier | Qt::AltModifier);
    }

    void press(QPoint point, Qt::MouseButton button = Qt::LeftButton) const
    {
        mouse(QEvent::MouseButtonPress, point, button, button);
    }

    void drag(QPoint point, Qt::KeyboardModifiers modifiers = Qt::NoModifier) const
    {
        mouse(QEvent::MouseMove, point, Qt::NoButton, Qt::LeftButton, modifiers);
    }

    void release(QPoint point, Qt::MouseButton button = Qt::LeftButton,
                 Qt::KeyboardModifiers mods = Qt::NoModifier) const
    {
        mouse(QEvent::MouseButtonRelease, point, button, Qt::NoButton, mods);
    }

    void invokeAndRelease() const
    {
        invoke();
        release(anchor(), Qt::RightButton);
    }

    void click(QPoint point) const
    {
        press(point);
        release(point);
    }

    void key(QEvent::Type type, int key, Qt::KeyboardModifiers mods = Qt::NoModifier) const
    {
        QKeyEvent event(type, key, mods);
        QApplication::sendEvent(window.get(), &event);
    }

    void context(QPoint point) const
    {
        QContextMenuEvent event(QContextMenuEvent::Mouse, point, canvas->mapToGlobal(point));
        QApplication::sendEvent(canvas, &event);
    }
};

} // namespace

void ColorPickerTest::hudOpeningGestureDoesNotPick()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    const auto original = fixture.tools->foreground().rgba();
    const auto history = fixture.view->history_count();
    QSignalSpy picks(fixture.tools, &pictura::ToolController::foregroundSelected);
    QSignalSpy presses(fixture.canvas, &pictura::ImageView::mousePressed);
    QSignalSpy moves(fixture.canvas, &pictura::ImageView::mouseMoved);
    QSignalSpy releases(fixture.canvas, &pictura::ImageView::mouseReleased);
    QSignalSpy menus(fixture.canvas, &pictura::ImageView::contextMenuRequested);

    fixture.invoke();
    auto* hud = fixture.hud();
    QVERIFY(hud && hud->isVisible());
    const QPoint shade = hud->pos() + hud->shadeRect().center();
    fixture.context(fixture.anchor());
    fixture.mouse(QEvent::MouseMove, shade, Qt::NoButton, Qt::RightButton);
    fixture.key(QEvent::KeyRelease, Qt::Key_Alt);
    fixture.key(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
    fixture.mouse(QEvent::MouseMove, shade, Qt::NoButton, Qt::RightButton, Qt::AltModifier);
    fixture.release(shade, Qt::RightButton, Qt::AltModifier);
    QEvent ungrab(QEvent::UngrabMouse);
    QApplication::sendEvent(fixture.canvas, &ungrab);
    fixture.context(shade);
    QVERIFY(hud->isVisible());
    QCOMPARE(hud->candidate().rgba(), original);
    QCOMPARE(fixture.tools->foreground().rgba(), original);
    QCOMPARE(fixture.view->history_count(), history);
    QVERIFY(picks.isEmpty() && presses.isEmpty() && moves.isEmpty() && releases.isEmpty());
    QVERIFY(menus.isEmpty());
}

void ColorPickerTest::hudGestureCommitsForeground()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    auto* hud = fixture.hud();
    QVERIFY(hud);
    const auto history = fixture.view->history_count();
    const auto original = fixture.tools->foreground().rgba();
    QSignalSpy picks(fixture.tools, &pictura::ToolController::foregroundSelected);
    QSignalSpy paintPresses(fixture.canvas, &pictura::ImageView::mousePressed);
    QSignalSpy paintMoves(fixture.canvas, &pictura::ImageView::mouseMoved);
    QSignalSpy paintReleases(fixture.canvas, &pictura::ImageView::mouseReleased);

    fixture.invokeAndRelease();
    const QPoint shade = hud->pos() + hud->shadeRect().center();
    fixture.click(shade);
    QVERIFY(hud->isVisible());
    const auto first = fixture.tools->foreground().rgba();
    QVERIFY(first != original);
    QCOMPARE(picks.count(), 1);

    const QPoint hue = hud->pos() + hud->hueRect().center();
    fixture.press(shade);
    fixture.drag(hue);
    const auto candidate = hud->candidate().rgba();
    QVERIFY(candidate != first);
    QCOMPARE(fixture.tools->foreground().rgba(), first);
    fixture.release(hue);
    QVERIFY(hud->isVisible());
    QCOMPARE(fixture.tools->foreground().rgba(), candidate);
    QCOMPARE(picks.count(), 2);
    fixture.click(hue);
    QCOMPARE(picks.count(), 2);
    QCOMPARE(fixture.view->history_count(), history);
    QVERIFY(paintPresses.isEmpty() && paintMoves.isEmpty() && paintReleases.isEmpty());
}

void ColorPickerTest::hudDismissalRoutesBrushMenu()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    QSignalSpy presses(fixture.canvas, &pictura::ImageView::mousePressed);
    QSignalSpy releases(fixture.canvas, &pictura::ImageView::mouseReleased);
    QSignalSpy menus(fixture.tools, &pictura::ToolController::brushPickerRequested);
    for (bool contextOnPress : {true, false}) {
        fixture.invokeAndRelease();
        auto* hud = fixture.hud();
        QVERIFY(hud && hud->isVisible());
        const QPoint outside = fixture.canvas->imageToWidget(QPointF(4, 4)).toPoint();
        QVERIFY(fixture.canvas->rect().contains(outside));
        QVERIFY(!hud->geometry().contains(outside));
        const QPoint inside = hud->pos() + hud->shadeRect().center();
        fixture.click(outside);
        QVERIFY(!hud->isVisible());
        QVERIFY(presses.isEmpty() && releases.isEmpty());

        fixture.invokeAndRelease();
        fixture.press(inside, Qt::RightButton);
        QVERIFY(!hud->isVisible());
        if (contextOnPress) {
            fixture.context(inside);
        }
        fixture.release(inside, Qt::RightButton);
        if (!contextOnPress) {
            fixture.context(inside);
        }
        QVERIFY(menus.isEmpty());
        QVERIFY(presses.isEmpty() && releases.isEmpty());

        fixture.invokeAndRelease();
        fixture.press(outside, Qt::RightButton);
        QVERIFY(!hud->isVisible());
        if (contextOnPress) {
            fixture.context(outside);
        }
        fixture.release(outside, Qt::RightButton);
        if (!contextOnPress) {
            fixture.context(outside);
        }
        QCOMPARE(presses.count(), 1);
        QCOMPARE(releases.count(), 1);
        QCOMPARE(menus.count(), 1);
        QCOMPARE(menus.takeFirst().at(0).toPoint(), fixture.canvas->mapToGlobal(outside));
        auto* brush = fixture.window->findChild<pictura::BrushPresetPicker*>();
        QVERIFY(brush && brush->isVisible());
        brush->hide();
        presses.clear();
        releases.clear();
    }
}

void ColorPickerTest::hudIgnoresOtherInput()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    auto* hud = fixture.hud();
    QVERIFY(hud);
    QSignalSpy normalPresses(fixture.canvas, &pictura::ImageView::mousePressed);
    QSignalSpy menus(fixture.canvas, &pictura::ImageView::contextMenuRequested);
    fixture.tools->setActiveTool(pictura::ToolId::Move);
    fixture.invoke();
    QVERIFY(!hud->isVisible());
    fixture.release(fixture.anchor(), Qt::RightButton);
    fixture.tools->setActiveTool(pictura::ToolId::Brush);
    fixture.mouse(QEvent::MouseButtonPress, fixture.anchor(), Qt::RightButton, Qt::RightButton);
    QVERIFY(!hud->isVisible());
    fixture.release(fixture.anchor(), Qt::RightButton);
    fixture.context(fixture.anchor());
    QCOMPARE(normalPresses.count(), 2);
    QCOMPARE(menus.count(), 1);
}

void ColorPickerTest::hudWheelPreferencePersists()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    QCOMPARE(pictura::loadPreferences().hudColorPicker, 0);
    {
        pictura::PreferencesDialog dialog;
        dialog.openOn(QStringLiteral("General"));
        auto* combo = dialog.findChild<QComboBox*>(QStringLiteral("preferencesHudColorPicker"));
        QVERIFY(combo);
        combo->setCurrentIndex(1);
    }
    QCOMPARE(pictura::loadPreferences().hudColorPicker, 1);
    {
        pictura::PreferencesDialog dialog;
        dialog.openOn(QStringLiteral("General"));
        auto* combo = dialog.findChild<QComboBox*>(QStringLiteral("preferencesHudColorPicker"));
        QVERIFY(combo);
        QCOMPARE(combo->currentIndex(), 1);
    }
    fixture.invokeAndRelease();
    auto* hud = fixture.hud();
    QVERIFY(hud->isVisible());
    const QRect ring = hud->hueRect();
    QCOMPARE(ring.width(), ring.height());
    const QPoint right = hud->pos() + QPoint(ring.right() - 3, ring.center().y());
    const QPoint left = hud->pos() + QPoint(ring.left() + 3, ring.center().y());
    fixture.press(right);
    const int first = hud->candidate().hsvHue();
    fixture.drag(left);
    QVERIFY(qAbs(hud->candidate().hsvHue() - first) > 160);
    fixture.release(left);
}

void ColorPickerTest::hudModeSwitchKeepsColor()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    fixture.canvas->setFocus();
    QWidget* focus = QApplication::focusWidget();
    fixture.invokeAndRelease();
    auto* hud = fixture.hud();
    QVERIFY(hud && hud->isVisible());
    auto* toggle = hud->findChild<QToolButton*>(QStringLiteral("hudPickerMode"));
    QVERIFY(toggle && toggle->isVisible());
    QCOMPARE(toggle->focusPolicy(), Qt::NoFocus);
    QVERIFY(!toggle->accessibleName().isEmpty());
    QVERIFY(toggle->x() > hud->width() / 2 && toggle->y() < hud->height() / 2);
    const auto original = fixture.tools->foreground().rgba();
    QVERIFY(hud->hueRect().width() != hud->hueRect().height());
    QTest::mouseClick(toggle, Qt::LeftButton);
    QVERIFY(hud->isVisible());
    QCOMPARE(fixture.tools->foreground().rgba(), original);
    QCOMPARE(QApplication::focusWidget(), focus);
    const QRect wheel = hud->hueRect();
    QCOMPARE(wheel.width(), wheel.height());
    fixture.click(hud->pos() + QPoint(wheel.left() + 4, wheel.center().y()));
    const auto wheelPick = fixture.tools->foreground().rgba();
    QVERIFY(wheelPick != original);
    QVERIFY(hud->isVisible());
    QCOMPARE(pictura::loadPreferences().hudColorPicker, 1);

    fixture.key(QEvent::KeyPress, Qt::Key_Escape);
    fixture.invokeAndRelease();
    QCOMPARE(hud->hueRect().width(), hud->hueRect().height());
    QTest::mouseClick(toggle, Qt::LeftButton);
    QCOMPARE(fixture.tools->foreground().rgba(), wheelPick);
    QCOMPARE(QApplication::focusWidget(), focus);
    QVERIFY(hud->hueRect().width() != hud->hueRect().height());
    fixture.click(hud->pos() + QPoint(hud->hueRect().center().x(), hud->hueRect().top() + 8));
    QVERIFY(fixture.tools->foreground().rgba() != wheelPick);
    QVERIFY(hud->isVisible());
    QCOMPARE(pictura::loadPreferences().hudColorPicker, 0);
}

void ColorPickerTest::hudSpaceLocksLastAxis()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    fixture.invokeAndRelease();
    auto* hud = fixture.hud();
    QVERIFY(hud->isVisible());
    const QRect shade = hud->shadeRect();
    const QRect hue = hud->hueRect();
    const QPoint field = hud->pos() + shade.center();
    const QPoint moreShade = hud->pos() + QPoint(shade.right() - 8, shade.top() + 8);
    const QPoint firstHue = hud->pos() + QPoint(hue.center().x(), hue.top() + 12);
    const QPoint secondHue = hud->pos() + QPoint(hue.center().x(), hue.bottom() - 12);
    fixture.press(field);
    const int brightness = hud->candidate().value();
    fixture.key(QEvent::KeyPress, Qt::Key_Space);
    fixture.drag(moreShade);
    QCOMPARE(hud->candidate().value(), brightness);
    fixture.drag(firstHue);
    const int heldHue = hud->candidate().hsvHue();
    QCOMPARE(hud->candidate().value(), brightness);
    fixture.key(QEvent::KeyRelease, Qt::Key_Space);

    fixture.key(QEvent::KeyPress, Qt::Key_Space);
    fixture.drag(secondHue);
    QCOMPARE(hud->candidate().hsvHue(), heldHue);
    fixture.drag(moreShade);
    QCOMPARE(hud->candidate().hsvHue(), heldHue);
    QVERIFY(hud->candidate().value() > brightness);
    fixture.key(QEvent::KeyRelease, Qt::Key_Space);
    fixture.drag(secondHue);
    QVERIFY(hud->candidate().hsvHue() != heldHue);
    QVERIFY(!fixture.canvas->spacePanForTest());
    fixture.release(secondHue);
}

void ColorPickerTest::hudAltSamplesCanvas()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    auto* hud = fixture.hud();
    QVERIFY(hud);
    const auto original = fixture.tools->foreground().rgba();
    fixture.invokeAndRelease();
    QVERIFY(hud->isVisible());
    fixture.press(hud->pos() + hud->shadeRect().center());
    fixture.key(QEvent::KeyRelease, Qt::Key_Alt);
    fixture.key(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
    const auto sample = fixture.canvas->imageToWidget(QPointF(30, 30)).toPoint();
    fixture.drag(sample, Qt::AltModifier);
    QCOMPARE(hud->candidate().rgba(), QColor(Qt::white).rgba());
    QCOMPARE(fixture.tools->foreground().rgba(), original);
    fixture.release(sample, Qt::LeftButton, Qt::AltModifier);
    QCOMPARE(fixture.tools->foreground().rgba(), QColor(Qt::white).rgba());
    QVERIFY(hud->isVisible());
}

// [pps_hud]
void ColorPickerTest::hudAltSamplesThePixelUnderThePointer()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    pictura::ShapeSpec square{};
    square.kind = 0;
    square.boxed = true;
    square.x0 = 0;
    square.y0 = 0;
    square.x1 = 31;
    square.y1 = 96;
    QVERIFY(!pictura::shape_add_layer(*fixture.view, square, 0xffff0000u).isEmpty());
    auto* options = fixture.tools->optionsFor<pictura::EyedropperGroup>(pictura::ToolId::Eyedropper);
    auto value = options->get();
    value.sampleSize = 1;
    value.scope = 2;
    options->set(value);
    auto* canvas = fixture.canvas;
    canvas->setZoom(8.0, canvas->imageToWidget(QPointF(48, 48)));
    fixture.invokeAndRelease();
    auto* hud = fixture.hud();
    QVERIFY(hud->isVisible());
    fixture.press(hud->pos() + hud->shadeRect().center());
    fixture.key(QEvent::KeyRelease, Qt::Key_Alt);
    fixture.key(QEvent::KeyPress, Qt::Key_Alt, Qt::AltModifier);
    // At 8x a whole widget coordinate stays within an eighth of a pixel.
    const QPoint last = canvas->imageToWidget(QPointF(30.75, 30.75)).toPoint();
    fixture.drag(last, Qt::AltModifier);
    QCOMPARE(hud->candidate().rgba(), QColor(Qt::red).rgba());
    const QPoint next = canvas->imageToWidget(QPointF(31.25, 30.75)).toPoint();
    fixture.drag(next, Qt::AltModifier);
    QCOMPARE(hud->candidate().rgba(), QColor(Qt::white).rgba());
    fixture.release(next, Qt::LeftButton, Qt::AltModifier);
}

void ColorPickerTest::hudCancellationDiscardsCandidate()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    fixture.invokeAndRelease();
    auto* hud = fixture.hud();
    const QPoint shade = hud->pos() + hud->shadeRect().center();
    fixture.click(shade);
    const auto committed = fixture.tools->foreground().rgba();
    fixture.key(QEvent::KeyPress, Qt::Key_Escape);
    const auto history = fixture.view->history_count();
    QSignalSpy releases(fixture.canvas, &pictura::ImageView::mouseReleased);
    for (int action = 0; action < 3; ++action) {
        fixture.tools->setActiveTool(pictura::ToolId::Brush);
        fixture.invokeAndRelease();
        QVERIFY(hud->isVisible());
        const QPoint point = hud->pos() + hud->shadeRect().topRight() + QPoint(-3, 3);
        fixture.press(point);
        QVERIFY(hud->candidate().rgba() != committed);
        if (action == 0) {
            fixture.key(QEvent::KeyPress, Qt::Key_Escape);
        } else if (action == 1) {
            QEvent event(QEvent::UngrabMouse);
            QApplication::sendEvent(fixture.canvas, &event);
        } else {
            fixture.tools->setActiveTool(pictura::ToolId::Move);
        }
        QVERIFY(!hud->isVisible());
        fixture.release(point);
        QCOMPARE(fixture.tools->foreground().rgba(), committed);
        QCOMPARE(fixture.view->history_count(), history);
    }
    QVERIFY(releases.isEmpty());
}

void ColorPickerTest::hudMissingReleaseDoesNotBlockNextPress()
{
    HudFixture fixture;
    QVERIFY(fixture.open());
    fixture.invoke();
    auto* hud = fixture.hud();
    QVERIFY(hud->isVisible());
    QFocusEvent leave(QEvent::FocusOut, Qt::OtherFocusReason);
    QApplication::sendEvent(fixture.canvas, &leave);
    QVERIFY(!hud->isVisible());

    QSignalSpy presses(fixture.canvas, &pictura::ImageView::mousePressed);
    QSignalSpy releases(fixture.canvas, &pictura::ImageView::mouseReleased);
    fixture.mouse(QEvent::MouseButtonPress, fixture.anchor(), Qt::RightButton, Qt::RightButton);
    fixture.release(fixture.anchor(), Qt::RightButton);
    QCOMPARE(presses.count(), 1);
    QCOMPARE(releases.count(), 1);

    fixture.invoke();
    QVERIFY(hud->isVisible());
    fixture.tools->bindCanvas(nullptr);
    fixture.tools->bindCanvas(fixture.canvas);
    hud = fixture.hud();
    QVERIFY(hud && !hud->isVisible());
    fixture.mouse(QEvent::MouseButtonPress, fixture.anchor(), Qt::RightButton, Qt::RightButton);
    fixture.release(fixture.anchor(), Qt::RightButton);
    QCOMPARE(presses.count(), 2);
    QCOMPARE(releases.count(), 2);
}

PICTURA_QT_TEST_MAIN(ColorPickerTest)
#include "tst_color_picker.moc"
