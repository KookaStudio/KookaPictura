#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QEvent>
#include <QtCore/QPointF>
#include <QtCore/QSize>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSizeGrip>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>

#include "acr/acr_controls.h"
#include "acr/acr_histogram.h"
#include "acr/acr_library_panels.h"
#include "acr/acr_panels.h"
#include "acr/acr_preview_pane.h"
#include "acr/acr_settings.h"
#include "acr/acr_tool_options.h"
#include "acr/acr_tool_state.h"
#include "acr/acr_toolbar.h"
#include "panels/numeric_field.h"
#include "frame.h"
#include "panels/curve_widget.h"
#include "pictura_raw_dialog.h"
#include "theme.h"
#include "api/view_bridge.h"

#include "qt_test_support.h"

#include <QtWidgets/QListWidget>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QToolButton>
#include <QtGui/QScreen>

using namespace pictura;

namespace {

bool setSlider(QWidget* panel, const QByteArray& key, double value)
{
    auto* row = panel->findChild<AcrSlider*>(QString::fromLatin1(key));
    if (!row) {
        return false;
    }
    auto* spin = row->findChild<QDoubleSpinBox*>();
    if (!spin) {
        return false;
    }
    spin->setValue(value);
    return true;
}

} // namespace

class AcrDialogTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void dialogShowsEveryTab();
    void basicPanelWritesKeys();
    void basicPanelWhiteBalanceWritesEnumCode();
    void toneCurvePanelWritesKeys();
    void toneCurvePointEditWritesKey();
    void parametricThresholds();
    void pointCurveFields();
    void detailPanelWritesKeys();
    void hslPanelWritesKeys();
    void splitToningPanelWritesKeys();
    void splitToningSaturationRampsFollowHue();
    void splitToningHighlightsChangeThePreview();
    void lensPanelWritesKeys();
    void effectsPanelWritesKeysAndStyleRule();
    void calibrationPanelWritesKeys();
    void previewPaneAndHistogram();
    void clippingTintsOutOfRange();
    void applyAcrossTabsRecordsOneState();
    void cancelAppliesNothing();
    void previewNavigation();
    void previewComparisonIcons();
    void previewQueued();
    void previewOwnership();
    void previewProgressive();
    void previewDetailZoom();
    void wheelStepsPreviewZoom();
    void tabStripFitsIcons();
    void controlsClearPreview();
    void panelContentIsInset();
    void hslPanelColorsMatchRanges();
    void effectsTabUsesFxIcon();
    void bottomControlsShareABaseline();
    void sizeGripSitsBelowOk();
    void photoInfoForDocument();
    void pickerSamplesHoveredPixel();
    void pickerRestoresAverage();
    void initialSizeFollowsMainWindowAndFitsScreen();
    void headerNamesFilenameAndLayer();
    void toolbarExposesAllCameraRawTools();
    void remainingToolsStoreEditsAndGeometry();
    void straightenFollowsReferenceLine();
    void secondCropUsesVisibleFrame();
    void transformAndBeforeAfterControls();
    void toolStateRoundTripsPkOp();
    void zoomHandSamplerAndWhiteBalanceToolsActOnPreview();
    void presetsApplyAndSnapshotsRestore();

private:
    QString makeRasterLayer();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void AcrDialogTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void AcrDialogTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

QString AcrDialogTest::makeRasterLayer()
{
    if (!window_->newDocument(QStringLiteral("AcrDialog"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return {};
    }
    PictureView* view = window_->activeView();
    if (!view) {
        return {};
    }
    const QString path = view->add_solid_fill(0xff808080u);
    view->rasterize_fill_content(path);
    return path;
}

void AcrDialogTest::dialogShowsEveryTab()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    QTabBar* tabs = dialog.tabBarForTest();
    QVERIFY(tabs);
    QCOMPARE(tabs->count(), 10);
    QCOMPARE(tabs->currentIndex(), 0);
    QVERIFY2(tabs->tabText(0).isEmpty(), "tabs are icon-only");
    QCOMPARE(tabs->tabToolTip(0), QStringLiteral("Basic"));
    QCOMPARE(tabs->tabToolTip(6), QStringLiteral("Transform"));
    QCOMPARE(tabs->tabToolTip(7), QStringLiteral("Effects"));
    QCOMPARE(tabs->tabToolTip(8), QStringLiteral("Camera Calibration"));
    QCOMPARE(tabs->tabToolTip(9), QStringLiteral("Presets"));
    QVERIFY(!dialog.findChild<AcrSnapshotsPanel*>());
}

void AcrDialogTest::basicPanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrBasicPanel panel(&settings);
    QVERIFY(setSlider(&panel, acr::Temp, 20));
    QVERIFY(setSlider(&panel, acr::Exposure, 1.5));
    QCOMPARE(settings.intValue(acr::Temp), 20);
    QCOMPARE(settings.doubleValue(acr::Exposure), 1.5);
}

void AcrDialogTest::basicPanelWhiteBalanceWritesEnumCode()
{
    // A stored enum code prefills the label.
    AcrSettings pre = AcrSettings::decode(QStringLiteral("WBal=Dayl"));
    AcrBasicPanel prePanel(&pre, nullptr, AcrAsShot{5300, 0});
    auto* preCombo = prePanel.findChild<AcrCombo*>(QString::fromLatin1(acr::WBal));
    QVERIFY(preCombo);
    QCOMPARE(preCombo->value(), QStringLiteral("Daylight"));

    // Picking a label stores the 4-byte enum code, not the label text.
    AcrSettings settings = AcrSettings::decode(QString());
    AcrBasicPanel panel(&settings, nullptr, AcrAsShot{5300, 0});
    auto* combo = panel.findChild<AcrCombo*>(QString::fromLatin1(acr::WBal));
    QVERIFY(combo);
    combo->setValue(QStringLiteral("Daylight"));
    QCOMPARE(settings.raw(acr::WBal), QByteArrayLiteral("Dayl"));
    QVERIFY2(settings.encode().contains(QStringLiteral("WBal=Dayl")),
             qPrintable(settings.encode()));
}

void AcrDialogTest::parametricThresholds()
{
    AcrSettings settings;
    AcrToneCurvePanel panel(&settings);
    panel.show();
    QCoreApplication::processEvents();
    const auto sliders = panel.findChildren<AcrSlider*>();
    QCOMPARE(sliders.size(), 4);
    for (auto* slider : sliders)
        QCOMPARE(slider->rampForTest(), QList<QColor>({Qt::black, Qt::white}));

    auto* graph = panel.findChild<QWidget*>(QStringLiteral("acrCurveGraph"));
    auto* value = panel.findChild<QLabel*>(QStringLiteral("acrSplitValue"));
    QVERIFY(graph && value);
    const auto handle = [graph](int percent) {
        return QPoint(5 + qRound((graph->width() - 10) * percent / 100.0), graph->height() - 8);
    };
    QVERIFY(graph->hasMouseTracking());
    // The offscreen platform may not deliver cursor warps as mouse moves.
    const auto move = [graph](QPoint pos, Qt::MouseButtons buttons) {
        QMouseEvent event(QEvent::MouseMove, QPointF(pos), QPointF(graph->mapToGlobal(pos)),
                          Qt::NoButton, buttons, Qt::NoModifier);
        QApplication::sendEvent(graph, &event);
    };
    for (int split : {25, 50, 75}) {
        QCOMPARE(panel.childAt(graph->mapTo(&panel, handle(split))), graph);
        move(handle(split), Qt::NoButton);
        QTRY_VERIFY(value->isVisible());
        QCOMPARE(value->text(), QString::number(split));
        QVERIFY(value->mapToGlobal(QPoint()).x() > graph->mapToGlobal(handle(split)).x());
    }
    move(graph->rect().center(), Qt::NoButton);
    QVERIFY(!value->isVisible());
    const auto drag = [&](int from, int to) {
        QTest::mousePress(graph, Qt::LeftButton, Qt::NoModifier, handle(from));
        move(handle(to), Qt::LeftButton);
        QTest::mouseRelease(graph, Qt::LeftButton, Qt::NoModifier, handle(to));
    };
    drag(25, 90);
    QCOMPARE(settings.intValue(acr::SplitShadow), 45);
    drag(75, 10);
    QCOMPARE(settings.intValue(acr::SplitHighlight), 55);
    drag(50, 95);
    QCOMPARE(settings.intValue(acr::SplitMid), 50);
    QTest::keyClick(graph, Qt::Key_Left);
    QCOMPARE(settings.intValue(acr::SplitMid), 50);
    panel.restoreDefaults();
    QVERIFY(settings.raw(acr::SplitShadow).isEmpty());
}

void AcrDialogTest::pointCurveFields()
{
    AcrSettings settings;
    AcrToneCurvePanel panel(&settings);
    auto* editor = panel.findChild<CurveWidget*>(QStringLiteral("acrCurveWidget"));
    auto* input = panel.findChild<QDoubleSpinBox*>(QStringLiteral("acrCurveInput"));
    auto* output = panel.findChild<QDoubleSpinBox*>(QStringLiteral("acrCurveOutput"));
    QVERIFY(editor && input && output);
    QVERIFY(editor->selectTone(128));
    QCOMPARE(input->value(), 128.0);
    input->selectAll();
    QTest::keyClicks(input, QStringLiteral("176"));
    output->selectAll();
    QTest::keyClicks(output, QStringLiteral("173"));
    QCOMPARE(editor->pointsText(), QStringLiteral("0,0 176,173 255,255"));
    QCOMPARE(settings.curveValue(acr::CurveRgb), QList<int>({0, 0, 176, 173, 255, 255}));
    editor->moveSelected(151, 129);
    QCOMPARE(input->value(), 151.0);
    QCOMPARE(output->value(), 129.0);
    panel.reloadFromSettings();
    QVERIFY(!input->isEnabled() && !output->isEnabled());
}

void AcrDialogTest::toneCurvePanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrToneCurvePanel panel(&settings);
    QVERIFY(setSlider(&panel, acr::ParamShadows, -40));
    QCOMPARE(settings.intValue(acr::ParamShadows), -40);
    auto* curve = panel.findChild<QComboBox*>(QStringLiteral("acrCurve"));
    QVERIFY(curve);
    curve->setCurrentText(QStringLiteral("Medium Contrast"));
    QCOMPARE(settings.curveValue(acr::CurveRgb),
             QList<int>({0, 0, 64, 48, 128, 140, 192, 205, 255, 255}));
}

void AcrDialogTest::toneCurvePointEditWritesKey()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrToneCurvePanel panel(&settings);
    auto* editor = panel.findChild<CurveWidget*>(QStringLiteral("acrCurveWidget"));
    QVERIFY(editor);
    editor->setPoints(
        {QPointF(0.0, 0.0), QPointF(128.0 / 255.0, 64.0 / 255.0), QPointF(1.0, 1.0)});
    QCOMPARE(settings.curveValue(acr::CurveRgb), QList<int>({0, 0, 128, 64, 255, 255}));
}

void AcrDialogTest::detailPanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrDetailPanel panel(&settings);
    QVERIFY(setSlider(&panel, acr::SharpenAmount, 40));
    QVERIFY(setSlider(&panel, acr::NoiseColor, 15));
    QCOMPARE(settings.intValue(acr::SharpenAmount), 40);
    QCOMPARE(settings.intValue(acr::NoiseColor), 15);
}

void AcrDialogTest::hslPanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrHslPanel panel(&settings);
    const QByteArray redHue("HA_R");
    QVERIFY(setSlider(&panel, redHue, 30));
    QCOMPARE(settings.intValue(redHue), 30);
    auto* gray = panel.findChild<AcrCheck*>(QString::fromLatin1(acr::GrayScale));
    QVERIFY(gray);
    gray->setChecked(true);
    QCOMPARE(settings.boolValue(acr::GrayScale), true);
}

void AcrDialogTest::splitToningPanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrSplitToningPanel panel(&settings);
    QVERIFY(setSlider(&panel, acr::ToningShadowHue, 210));
    QCOMPARE(settings.intValue(acr::ToningShadowHue), 210);
}

void AcrDialogTest::splitToningSaturationRampsFollowHue()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrSplitToningPanel panel(&settings);
    auto* highlightHue = panel.findChild<AcrSlider*>(QString::fromLatin1(acr::ToningHighlightHue));
    auto* highlightSat = panel.findChild<AcrSlider*>(QString::fromLatin1(acr::ToningHighlightSat));
    auto* shadowHue = panel.findChild<AcrSlider*>(QString::fromLatin1(acr::ToningShadowHue));
    auto* shadowSat = panel.findChild<AcrSlider*>(QString::fromLatin1(acr::ToningShadowSat));
    QVERIFY(highlightHue && highlightSat && shadowHue && shadowSat);
    QCOMPARE(highlightSat->rampForTest().first(), Theme::panelColor().darker(135));
    QVERIFY(setSlider(&panel, acr::ToningHighlightHue, 167));
    QCOMPARE(highlightSat->rampForTest().last(), QColor::fromHsv(167, 255, 255));
    QVERIFY(setSlider(&panel, acr::ToningShadowHue, 291));
    QCOMPARE(shadowSat->rampForTest().last(), QColor::fromHsv(291, 255, 255));
    QCOMPARE(highlightHue->rampForTest().size(), 13);
}

void AcrDialogTest::splitToningHighlightsChangeThePreview()
{
    QVERIFY(window_->newDocument(QStringLiteral("AcrSplitToning"), 16, 16,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    PictureView* view = window_->activeView();
    QVERIFY(view);
    const QString path = view->add_solid_fill(0xffa0a0a0u);
    QVERIFY(!path.isEmpty());
    QVERIFY(view->rasterize_fill_content(path));

    PicturaRawDialog dialog(view, path, QString(), nullptr);
    QTRY_VERIFY(!dialog.previewPaneForTest()->image().isNull());
    const QImage initial = dialog.previewPaneForTest()->image();
    QVERIFY(!initial.isNull());
    QVERIFY(setSlider(&dialog, acr::ToningHighlightHue, 230));
    QVERIFY(setSlider(&dialog, acr::ToningHighlightSat, 52));
    QTRY_VERIFY(dialog.previewPaneForTest()->image() != initial);

    const QColor before = initial.pixelColor(initial.width() / 2, initial.height() / 2);
    const QImage tinted = dialog.previewPaneForTest()->image();
    const QColor after = tinted.pixelColor(tinted.width() / 2, tinted.height() / 2);
    QVERIFY2(after.blue() >= before.blue() + 20 && after.red() < before.red(),
             qPrintable(QStringLiteral("%1,%2,%3 -> %4,%5,%6")
                            .arg(before.red())
                            .arg(before.green())
                            .arg(before.blue())
                            .arg(after.red())
                            .arg(after.green())
                            .arg(after.blue())));
}

void AcrDialogTest::lensPanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrLensPanel panel(&settings);
    QVERIFY(setSlider(&panel, acr::Distortion, -15));
    QVERIFY(setSlider(&panel, acr::LensVignetteAmount, -20));
    QCOMPARE(settings.intValue(acr::Distortion), -15);
    QCOMPARE(settings.intValue(acr::LensVignetteAmount), -20);
}

void AcrDialogTest::effectsPanelWritesKeysAndStyleRule()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrEffectsPanel panel(&settings);
    AcrBasicPanel basic(&settings);
    QVERIFY(setSlider(&basic, acr::Dehaze, 7));
    QCOMPARE(settings.intValue(acr::Dehaze), 7);
    auto* style = panel.findChild<QComboBox*>(QStringLiteral("acrPcvStyle"));
    QVERIFY(style);
    QVERIFY2(!style->isEnabled(), "Style is disabled while Amount is 0");
    QVERIFY(setSlider(&panel, acr::PcvAmount, -20));
    QVERIFY2(style->isEnabled(), "Style enables once Amount leaves 0");
}

void AcrDialogTest::calibrationPanelWritesKeys()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrCalibrationPanel panel(&settings);
    QVERIFY(setSlider(&panel, acr::ShadowTint, -6));
    QVERIFY(setSlider(&panel, acr::RedHue, 5));
    QCOMPARE(settings.intValue(acr::ShadowTint), -6);
    QCOMPARE(settings.intValue(acr::RedHue), 5);
    auto* process = panel.findChild<QComboBox*>(QStringLiteral("acrProcess"));
    QVERIFY(process);
    process->setCurrentIndex(1);
    QCOMPARE(settings.intValue(acr::ProcessVersion), 2010);

    // A stored profile name (with its trailing NUL) prefills the combo.
    AcrSettings pre = AcrSettings::decode(QStringLiteral("CamP=Pictura Standard\\x00"));
    AcrBasicPanel prePanel(&pre);
    auto* profile = prePanel.findChild<AcrCombo*>(QString::fromLatin1(acr::CameraProfile));
    QVERIFY(profile);
    QCOMPARE(profile->value(), QStringLiteral("Pictura Standard"));
}

void AcrDialogTest::previewPaneAndHistogram()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    AcrPreviewPane* pane = dialog.previewPaneForTest();
    AcrHistogram* hist = dialog.histogramForTest();
    QTRY_COMPARE(hist->seriesCountForTest(), 3);

    const QImage initial = pane->image();
    QVERIFY(setSlider(&dialog, acr::Exposure, 1.5));
    QTRY_VERIFY(pane->image() != initial);
    const QImage bright = pane->image();
    QVERIFY(!bright.isNull());
    const QString brightReadout = hist->readoutForTest();
    QVERIFY2(brightReadout.contains(QStringLiteral("R:")), qPrintable(brightReadout));

    QVERIFY(setSlider(&dialog, acr::Exposure, -2.0));
    QTRY_VERIFY(pane->image() != bright);
    const QImage dark = pane->image();
    QVERIFY(!dark.isNull());
    QVERIFY2(bright != dark, "editing a control changes the preview image");
    QVERIFY2(hist->readoutForTest() != brightReadout, "the histogram follows the preview");
}

void AcrDialogTest::clippingTintsOutOfRange()
{
    QImage black(2, 2, QImage::Format_ARGB32);
    black.fill(Qt::black);
    QCOMPARE(AcrPreviewPane::applyClipping(black, true, false).pixelColor(0, 0),
             QColor(0, 0, 255));
    QImage white(2, 2, QImage::Format_ARGB32);
    white.fill(Qt::white);
    QCOMPARE(AcrPreviewPane::applyClipping(white, false, true).pixelColor(0, 0),
             QColor(255, 0, 0));
}

void AcrDialogTest::applyAcrossTabsRecordsOneState()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PictureView* view = window_->activeView();
    // A smart object retains the settings across apply and readback.
    QVERIFY(view->convert_to_smart_object(path));
    PicturaRawDialog dialog(view, path, QString(), nullptr);
    QVERIFY(setSlider(&dialog, acr::Temp, 20));
    QVERIFY(setSlider(&dialog, acr::Dehaze, 7));
    const QString text = dialog.settingsText();
    QVERIFY2(text.contains(QStringLiteral("Temp=20")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("Dhze=7")), qPrintable(text));

    const int base = view->history_count();
    QVERIFY(view->apply_pictura_raw_filter(path, text));
    QCOMPARE(view->history_count(), base + 1);
    QCOMPARE(view->history_label(base), QStringLiteral("Pictura Raw"));
    QVERIFY(view->layer_pictura_raw_settings(path).contains(QStringLiteral("Dhze=7")));
}

void AcrDialogTest::cancelAppliesNothing()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    QString out = QStringLiteral("unchanged");
    QTimer::singleShot(0, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (auto* dialog = qobject_cast<QDialog*>(widget)) {
                dialog->reject();
            }
        }
    });
    QVERIFY(!PicturaRawDialog::get(window_.get(), window_->activeView(), path, QString(), &out));
    QCOMPARE(out, QStringLiteral("unchanged"));
}

void AcrDialogTest::previewNavigation()
{
    AcrPreviewPane pane(nullptr, {});
    pane.resize(420, 320);
    pane.setPreviewImageForTest(QImage(800, 600, QImage::Format_RGB32));
    pane.show();
    QCoreApplication::processEvents();
    auto* zoom = pane.findChild<NumericField*>(QStringLiteral("acrZoomField"));
    QVERIFY(zoom);
    QTest::keyClick(&pane, Qt::Key_1, Qt::ControlModifier);
    QCOMPARE(zoom->value(), 100.0);
    QTest::keyClick(&pane, Qt::Key_Plus, Qt::ControlModifier);
    QCOMPARE(zoom->value(), 200.0);
    QTest::keyClick(&pane, Qt::Key_Minus, Qt::ControlModifier);
    QCOMPARE(zoom->value(), 100.0);
    QTest::keyClick(&pane, Qt::Key_Equal, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(zoom->value(), 200.0);
    QTest::keyClick(pane.zoomEditForTest(), Qt::Key_Up);
    QCOMPARE(zoom->value(), 201.0);
    QTest::keyClick(&pane, Qt::Key_1, Qt::ControlModifier);
    pane.setActiveTool(AcrTool::ColorSampler);
    const QPoint start(200, 150);
    const QPoint delta(35, 18);
    const auto initial = pane.panForTest();
    QTest::mousePress(&pane, Qt::MiddleButton, {}, start);
    QTest::mouseMove(&pane, start + delta);
    QTest::mouseRelease(&pane, Qt::MiddleButton, {}, start + delta);
    QCOMPARE(pane.panForTest(), initial + delta);
    QCOMPARE(pane.colorSampleCountForTest(), 0);
    QTest::keyClick(&pane, Qt::Key_0, Qt::ControlModifier);
    QCOMPARE(pane.panForTest(), QPointF());
    QCOMPARE(pane.zoomEditForTest()->text(), QStringLiteral("Fit"));
}

void AcrDialogTest::previewComparisonIcons()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    auto* pane = dialog.previewPaneForTest();
    for (auto* button : dialog.toolbarForTest()->findChildren<QToolButton*>()) {
        QVERIFY(!button->icon().isNull());
        QVERIFY(!button->accessibleName().isEmpty());
    }
    for (const auto* name : {"acrZoomOut", "acrZoomIn", "acrZoomFit", "acrPreviewToggle",
                             "acrCompareCycle", "acrCompareSwap", "acrCompareCopy"}) {
        auto* button = pane->findChild<QToolButton*>(QString::fromLatin1(name));
        QVERIFY(button && !button->icon().isNull());
        QVERIFY(!button->accessibleName().isEmpty());
    }
    auto* cycle = pane->findChild<QToolButton*>(QStringLiteral("acrCompareCycle"));
    cycle->click();
    QVERIFY(cycle->isChecked());
    auto* panel = dialog.findChild<AcrBasicPanel*>();
    const QString opening = dialog.settingsText();
    QVERIFY(setSlider(panel, acr::Exposure, 1.0));
    const QString edited = dialog.settingsText();
    QVERIFY(edited != opening);
    auto* swap = pane->findChild<QToolButton*>(QStringLiteral("acrCompareSwap"));
    swap->click();
    QCOMPARE(dialog.settingsText(), opening);
    swap->click();
    QCOMPARE(dialog.settingsText(), edited);
    pane->findChild<QToolButton*>(QStringLiteral("acrCompareCopy"))->click();
    swap->click();
    QCOMPARE(dialog.settingsText(), edited);
}

void AcrDialogTest::previewQueued()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, { });
    auto* pane = dialog.previewPaneForTest();
    auto* histogram = dialog.histogramForTest();
    QVERIFY(pane->image().isNull());
    QSignalSpy frames(pane, &AcrPreviewPane::frameReady);
    QSignalSpy hue(pane, &AcrPreviewPane::referenceReady);
    histogram->setPickerColor(7, 8, 9);
    for (double value : { 1., 2., -2. })
        QVERIFY(setSlider(&dialog, acr::Exposure, value));
    pane->sampleOriginalHue(true);
    QCOMPARE(hue.count(), 0);
    QCOMPARE(frames.count(), 0);
    QTRY_COMPARE(frames.count(), 1);
    QTRY_COMPARE(hue.count(), 1);
    QVERIFY(pane->image().pixelColor(0, 0).red() < 128);
    QCOMPARE(histogram->seriesCountForTest(), 3);
    QCOMPARE(histogram->readoutForTest(), QStringLiteral("R: 7  G: 8  B: 9"));
    histogram->setPickerColor(-1, -1, -1);
    QVERIFY(histogram->readoutForTest() != QStringLiteral("R: 7  G: 8  B: 9"));
}

void AcrDialogTest::previewOwnership()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    auto* view = window_->activeView();
    AcrPreviewPane pane(view, path);
    QSignalSpy frames(&pane, &AcrPreviewPane::frameReady);
    AcrSettings dark;
    dark.setDouble(acr::Exposure, -2.);
    pane.setSettingsText(dark.encode());
    pane.resetSource(view, path, false);
    pane.setSettingsText({ });
    pane.setBeforeSettings(dark.encode());
    pane.setPreviewEnabled(false);
    {
        AcrPreviewPane temporary(view, path);
        temporary.setSettingsText({ });
        temporary.sampleOriginalHue(true);
    }
    QTRY_COMPARE(frames.count(), 1);
    QTRY_VERIFY(!pane.displayedImageForTest().isNull()
        && pane.displayedImageForTest().pixelColor(0, 0).red() < 128);
    QCOMPARE(pane.image(), view->pictura_raw_preview(path, { }, 512));
}

void AcrDialogTest::previewProgressive()
{
    QVERIFY(window_->newDocument("Progressive", 1024, 512, "rgb", 8, "white"));
    auto* view = window_->activeView();
    const auto path = view->add_solid_fill(0xff808080u);
    QVERIFY(view->rasterize_fill_content(path));
    AcrPreviewPane pane(view, path);
    pane.resize(600, 400);
    pane.show();
    pane.zoomEditForTest()->setText(QStringLiteral("200%"));
    emit pane.zoomEditForTest()->editingFinished();
    pane.setInteractive(true);
    pane.setSettingsText({ });
    QTRY_VERIFY(!pane.image().isNull());
    QVERIFY(pane.image().width() < 512);
    pane.repaint();
    QTRY_VERIFY(!pane.rawDetailSizeForTest().isEmpty());
    pane.setInteractive(false);
    QTRY_COMPARE(pane.image().width(), 512);
    QTRY_VERIFY(!pane.rawDetailSizeForTest().isEmpty());
    const auto previous = pane.grab().toImage();
    pane.setInteractive(true);
    pane.setSettingsText(QStringLiteral("Ex12=-2"));
    pane.setInteractive(false);
    QCOMPARE(pane.grab().toImage(), previous);
    QVERIFY(!pane.rawDetailSizeForTest().isEmpty());
    QTRY_VERIFY(pane.image().pixelColor(0,0).red() < 128);
    QTRY_VERIFY(pane.grab().toImage().pixelColor(300,200).red() < 128);
    pane.setInteractive(true);
    pane.setSettingsText(QStringLiteral("Cr12=10"));
    pane.resetSource(view, path, false);
    pane.setSettingsText({});
    QTRY_COMPARE(pane.image().width(), 512);
}

void AcrDialogTest::previewDetailZoom()
{
    QVERIFY(window_->newDocument(QStringLiteral("Raw detail"), 1400, 720, QStringLiteral("rgb"),
                                 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    const QString path = view->add_solid_fill(0x80e02020u);
    view->rasterize_fill_content(path);
    AcrPreviewPane pane(view, path);
    pane.resize(400, 300);
    pane.setSettingsText({});
    pane.show();
    QTRY_VERIFY(!pane.image().isNull());
    QVERIFY(pane.image().width() <= 512);
    pane.zoomEditForTest()->setText(QStringLiteral("200%"));
    emit pane.zoomEditForTest()->editingFinished();
    const QColor coarse = pane.grab().toImage().pixelColor(100, 100);
    QTRY_VERIFY(!pane.rawDetailSizeForTest().isEmpty() && pane.rawDetailSizeForTest().width() <= 201);
    QCOMPARE(pane.grab().toImage().pixelColor(100, 100), coarse);
    QCOMPARE(pane.imageRectForTest().size(), QSize(2800, 1440));
    QVERIFY(pane.rawDetailSizeForTest().width() <= 201);
}

void AcrDialogTest::wheelStepsPreviewZoom()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    AcrPreviewPane* pane = dialog.previewPaneForTest();
    QVERIFY(pane);
    QLineEdit* edit = pane->zoomEditForTest();
    QVERIFY(edit);
    QCOMPARE(edit->text(), QStringLiteral("Fit"));

    const auto wheel = [pane](int delta) {
        QWheelEvent event(QPointF(pane->width() / 2.0, pane->height() / 2.0),
                          pane->mapToGlobal(QPoint(pane->width() / 2, pane->height() / 2)),
                          QPoint(), QPoint(0, delta), Qt::NoButton, Qt::NoModifier,
                          Qt::NoScrollPhase, false);
        QApplication::sendEvent(pane, &event);
    };
    wheel(120);
    const QString first = edit->text();
    QVERIFY2(first != QStringLiteral("Fit"), qPrintable(first));
    wheel(120);
    QVERIFY2(edit->text() != first, qPrintable(edit->text()));
    wheel(-120);
    QCOMPARE(edit->text(), first);

    // The wheel uses the same ladder as the + button.
    PicturaRawDialog viaButtons(window_->activeView(), path, QString(), nullptr);
    auto* plus = viaButtons.findChild<QToolButton*>(QStringLiteral("acrZoomIn"));
    QVERIFY(plus);
    QTest::mouseClick(plus, Qt::LeftButton);
    QCOMPARE(viaButtons.previewPaneForTest()->zoomEditForTest()->text(), first);
}

void AcrDialogTest::tabStripFitsIcons()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    QTabBar* tabs = dialog.tabBarForTest();
    QVERIFY(tabs);
    QVERIFY(!tabs->drawBase());
    QCOMPARE(tabs->iconSize(), QSize(16, 16));
    QCOMPARE(tabs->count(), 10);

    dialog.resize(1100, 700);
    dialog.show();
    QCoreApplication::processEvents();
    const int tabWidth = tabs->tabRect(0).width();
    QVERIFY2(tabWidth > 16 && tabWidth <= 32, qPrintable(QString::number(tabWidth)));
    tabs->resize(tabs->width() + 100, tabs->height());
    for (int i = 0; i < tabs->count(); ++i) {
        QCOMPARE(tabs->tabRect(i).width(), tabWidth);
    }
    QVERIFY(tabs->tabRect(tabs->count()-1).right() < tabs->width() - 100);

    const QImage strip = tabs->grab().toImage();
    const QColor group = Theme::shade(Theme::tokenColor(QStringLiteral("surface-recessed")), -1);
    const QRect inactive = tabs->tabRect(3);
    QCOMPARE(strip.pixelColor(inactive.left() + 2, inactive.center().y()).rgba(), group.rgba());
    QCOMPARE(strip.pixelColor(tabs->width() - 3, inactive.center().y()).rgba(), group.rgba());
}

void AcrDialogTest::controlsClearPreview()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1000, 640);
    dialog.show();
    QCoreApplication::processEvents();
    AcrPreviewPane* preview = dialog.previewPaneForTest();
    AcrHistogram* histogram = dialog.histogramForTest();
    QVERIFY(preview);
    QVERIFY(histogram);
    const int previewRight = preview->mapTo(&dialog, QPoint(preview->width(), 0)).x();
    const int controlsLeft = histogram->mapTo(&dialog, QPoint(0, 0)).x();
    QVERIFY2(controlsLeft - previewRight >= 12,
             qPrintable(QStringLiteral("%1 - %2").arg(controlsLeft).arg(previewRight)));
    dialog.hide();
}

void AcrDialogTest::panelContentIsInset()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    auto* basic = dialog.findChild<AcrBasicPanel*>();
    QVERIFY(basic);
    QVERIFY(basic->layout());
    QVERIFY2(basic->layout()->contentsMargins().left() >= 12,
             qPrintable(QString::number(basic->layout()->contentsMargins().left())));
    QVERIFY2(basic->layout()->contentsMargins().right() >= 8,
             qPrintable(QString::number(basic->layout()->contentsMargins().right())));
}

void AcrDialogTest::hslPanelColorsMatchRanges()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrHslPanel panel(&settings);
    const auto middle = [&panel](const char* key) {
        auto* slider = panel.findChild<AcrSlider*>(QString::fromLatin1(key));
        if (!slider) {
            return QColor();
        }
        const QList<QColor> ramp = slider->rampForTest();
        return ramp.size() == 3 ? ramp.at(1) : QColor();
    };
    QCOMPARE(middle("HA_R"), QColor(255, 0, 0));
    QCOMPARE(middle("HA_O"), QColor(255, 128, 0));
    QCOMPARE(middle("HA_Y"), QColor(255, 255, 0));
    QCOMPARE(middle("HA_G"), QColor(0, 255, 0));
    QCOMPARE(middle("HA_A"), QColor(0, 255, 255));
    QCOMPARE(middle("HA_B"), QColor(0, 0, 255));
    QCOMPARE(middle("HA_P"), QColor(128, 0, 255));
    QCOMPARE(middle("HA_M"), QColor(255, 0, 255));
    QCOMPARE(middle("SA_R"), QColor(255, 0, 0));
    QCOMPARE(middle("LA_B"), QColor(0, 0, 255));
    auto* gray = panel.findChild<AcrSlider*>(QStringLiteral("GM_R"));
    QVERIFY(gray);
    QCOMPARE(gray->rampForTest(), (QList<QColor>{QColor(0x33, 0x33, 0x33), QColor(0xdd, 0xdd, 0xdd)}));
}

void AcrDialogTest::effectsTabUsesFxIcon()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    QTabBar* tabs = dialog.tabBarForTest();
    QVERIFY(tabs);
    QCOMPARE(tabs->count(), 10);
    QCOMPARE(tabs->tabToolTip(7), QStringLiteral("Effects"));
    QVERIFY(!tabs->tabIcon(7).isNull());
    QVERIFY(!dialog.findChild<QToolButton*>(QStringLiteral("acrSettingsButton")));
}

void AcrDialogTest::bottomControlsShareABaseline()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1000, 640);
    dialog.show();
    QCoreApplication::processEvents();

    auto* compare = dialog.previewPaneForTest()->previewToggleForTest();
    auto* box = dialog.findChild<QDialogButtonBox*>();
    QVERIFY(compare);
    QVERIFY(box);
    auto* ok = box->button(QDialogButtonBox::Ok);
    QVERIFY(ok);
    const int compareBottom = compare->mapTo(&dialog, QPoint(0, compare->height())).y();
    const int okBottom = ok->mapTo(&dialog, QPoint(0, ok->height())).y();
    QCOMPARE(compareBottom, okBottom);
    dialog.hide();
}

void AcrDialogTest::sizeGripSitsBelowOk()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1000, 640);
    dialog.show();
    QCoreApplication::processEvents();

    auto* grip = dialog.findChild<QSizeGrip*>(QStringLiteral("rawSizeGrip"));
    auto* box = dialog.findChild<QDialogButtonBox*>();
    QVERIFY(grip);
    QVERIFY(box);
    auto* ok = box->button(QDialogButtonBox::Ok);
    QVERIFY(ok);
    QVERIFY(grip->isVisible());
    const int okBottom = ok->mapTo(&dialog, QPoint(0, ok->height())).y();
    const int gripTop = grip->mapTo(&dialog, QPoint(0, 0)).y();
    QVERIFY2(gripTop >= okBottom, qPrintable(QStringLiteral("%1 < %2").arg(gripTop).arg(okBottom)));
    dialog.hide();
}

void AcrDialogTest::photoInfoForDocument()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);

    auto* name = dialog.findChild<QLabel*>(QStringLiteral("rawPhotoName"));
    auto* info = dialog.findChild<QLabel*>(QStringLiteral("rawPhotoInfo"));
    QVERIFY(name);
    QVERIFY(info);
    QCOMPARE(name->text(), QStringLiteral("Untitled"));
    const QString text = info->text();
    QVERIFY2(text.contains(QStringLiteral("16 by 16")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("8 bits")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("sRGB")), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("72 ppi")), qPrintable(text));

    auto* top = dialog.findChild<QLabel*>(QStringLiteral("acrExposureTop"));
    auto* bottom = dialog.findChild<QLabel*>(QStringLiteral("acrExposureBottom"));
    QVERIFY(top);
    QVERIFY(bottom);
    QVERIFY2(top->text().isEmpty(), qPrintable(top->text()));
    QVERIFY2(bottom->text().isEmpty(), qPrintable(bottom->text()));
}

void AcrDialogTest::pickerSamplesHoveredPixel()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(900, 640);
    dialog.show();
    QCoreApplication::processEvents();

    AcrPreviewPane* pane = dialog.previewPaneForTest();
    QVERIFY(pane);
    QImage image(2, 2, QImage::Format_ARGB32);
    image.setPixelColor(0, 0, QColor(255, 0, 0));
    image.setPixelColor(1, 0, QColor(0, 255, 0));
    image.setPixelColor(0, 1, QColor(0, 0, 255));
    image.setPixelColor(1, 1, QColor(255, 255, 0));
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();

    const QRect area = pane->rect().adjusted(0, 0, 0, -28);
    const QSize scaled = image.size().scaled(area.size(), Qt::KeepAspectRatio);
    const QRect target(area.center().x() - scaled.width() / 2,
                       area.center().y() - scaled.height() / 2, scaled.width(), scaled.height());
    const QPoint topLeft = target.topLeft() + QPoint(target.width() / 4, target.height() / 4);
    const QPoint topRight = target.topLeft() + QPoint(target.width() * 3 / 4, target.height() / 4);

    AcrHistogram* histogram = dialog.histogramForTest();
    QVERIFY(histogram);
    const auto move = [pane](const QPoint& pos) {
        QMouseEvent event(QEvent::MouseMove, QPointF(pos), QPointF(pane->mapToGlobal(pos)),
                          Qt::NoButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(pane, &event);
    };
    QVERIFY(!pane->imageRectForTest().isEmpty());
    move(topLeft);
    QCOMPARE(histogram->readoutForTest(), QStringLiteral("R: 255  G: 0  B: 0"));
    move(topRight);
    QCOMPARE(histogram->readoutForTest(), QStringLiteral("R: 0  G: 255  B: 0"));
    dialog.hide();
}

void AcrDialogTest::pickerRestoresAverage()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(900, 640);
    dialog.show();
    QCoreApplication::processEvents();

    AcrPreviewPane* pane = dialog.previewPaneForTest();
    AcrHistogram* histogram = dialog.histogramForTest();
    QVERIFY(pane);
    QVERIFY(histogram);
    QTRY_COMPARE(histogram->seriesCountForTest(), 3);
    const QString average = histogram->readoutForTest();

    QImage image(2, 2, QImage::Format_ARGB32);
    image.fill(QColor(255, 0, 0));
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    const QRect area = pane->rect().adjusted(0, 0, 0, -28);
    QMouseEvent move(QEvent::MouseMove, QPointF(area.center()),
                     QPointF(pane->mapToGlobal(area.center())), Qt::NoButton, Qt::NoButton,
                     Qt::NoModifier);
    QApplication::sendEvent(pane, &move);
    QCOMPARE(histogram->readoutForTest(), QStringLiteral("R: 255  G: 0  B: 0"));

    QEvent leave(QEvent::Leave);
    QApplication::sendEvent(pane, &leave);
    QCOMPARE(histogram->readoutForTest(), average);
    dialog.hide();
}

void AcrDialogTest::initialSizeFollowsMainWindowAndFitsScreen()
{
    const QSize big = PicturaRawDialog::initialSizeFor(QSize(1920, 1080), QRect(0, 0, 2560, 1440));
    QCOMPARE(big.height(), qRound(1080 * 0.9));
    QVERIFY(big.width() >= 1200 && big.width() <= 1400);
    QVERIFY(big.width() > big.height());

    const QRect smallScreen(0, 0, 800, 600);
    const QSize small = PicturaRawDialog::initialSizeFor(QSize(1600, 1200), smallScreen);
    QVERIFY(small.height() <= smallScreen.height() - 32);
    QVERIFY(small.width() <= smallScreen.width() - 32);

    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    window_->resize(900, 700);
    QCoreApplication::processEvents();
    PicturaRawDialog dialog(window_->activeView(), path, QString(), window_.get());
    if (QScreen* screen = window_->screen()) {
        const QRect available = screen->availableGeometry();
        QVERIFY2(dialog.width() <= available.width(),
                 qPrintable(QStringLiteral("%1 > %2").arg(dialog.width()).arg(available.width())));
        QVERIFY2(dialog.height() <= available.height(),
                 qPrintable(QStringLiteral("%1 > %2").arg(dialog.height()).arg(available.height())));
    }
    QVERIFY(dialog.width() > 0 && dialog.height() > 0);
    QVERIFY(dialog.findChild<QSizeGrip*>(QStringLiteral("rawSizeGrip")));
    QVERIFY(dialog.findChild<QScrollArea*>(QStringLiteral("acrPanelScroll")));
    if (dialog.layout()) {
        QVERIFY(dialog.layout()->sizeConstraint() != QLayout::SetFixedSize);
    }
    const QSize before = dialog.size();
    dialog.resize(before.width() + 10, before.height() + 8);
    QCOMPARE(dialog.size(), before + QSize(10, 8));
}

void AcrDialogTest::headerNamesFilenameAndLayer()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PictureView* view = window_->activeView();
    QVERIFY(view);
    PicturaRawDialog named(view, path, QString(), nullptr, QStringLiteral("portrait.psd"),
                           QStringLiteral("Retouch"));
    QCOMPARE(named.windowTitle(), QStringLiteral("portrait.psd - Retouch"));

    PicturaRawDialog raw(nullptr, AcrAsShot{5500, 10}, QString(), nullptr,
                         QStringLiteral("IMG_6328.DNG"), QStringLiteral("Background"));
    QCOMPARE(raw.windowTitle(), QStringLiteral("IMG_6328.DNG - Background"));

    QVERIFY(window_->newDocument(QStringLiteral("Single Layer"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    PictureView* single = window_->activeView();
    QVERIFY(single);
    QVERIFY(single->layer_count() > 0);
    QVERIFY(single->set_layer_name(0, QStringLiteral("Only Layer")));
    PicturaRawDialog derived(single, QString(), QString(), nullptr, QStringLiteral("single.psd"));
    QVERIFY2(derived.windowTitle().contains(QStringLiteral("single.psd")),
             qPrintable(derived.windowTitle()));
    QVERIFY2(derived.windowTitle().contains(QStringLiteral("Only Layer")),
             qPrintable(derived.windowTitle()));
}

void AcrDialogTest::toolbarExposesAllCameraRawTools()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(nullptr, AcrAsShot{5500, 0}, QString(), nullptr);
    AcrToolbar* bar = dialog.toolbarForTest();
    QVERIFY(bar);
    for (AcrTool tool :
         {AcrTool::Zoom, AcrTool::Hand, AcrTool::WhiteBalance, AcrTool::ColorSampler,
          AcrTool::TargetedAdjustment, AcrTool::Crop, AcrTool::Straighten,
          AcrTool::AdjustmentBrush, AcrTool::GraduatedFilter, AcrTool::RadialFilter,
          AcrTool::SpotRemoval, AcrTool::RedEye}) {
        QToolButton* button = bar->buttonForTest(tool);
        QVERIFY(button);
        QVERIFY2(button->isEnabled(), qPrintable(button->objectName()));
        QVERIFY(!button->toolTip().isEmpty());
        QVERIFY(!button->toolTip().contains(QStringLiteral("not implemented")));
    }
    for (int direction : {-1, 1}) {
        QToolButton* rotate = bar->rotateButtonForTest(direction);
        QVERIFY(rotate);
        QVERIFY(rotate->isEnabled());
        QVERIFY(!rotate->toolTip().isEmpty());
    }
    QTest::mouseClick(bar->buttonForTest(AcrTool::Crop), Qt::LeftButton);
    QCOMPARE(bar->activeTool(), AcrTool::Crop);
    QCOMPARE(dialog.previewPaneForTest()->activeToolForTest(), AcrTool::Crop);
    QToolButton* firstVisible = bar->buttonForTest(AcrTool::Zoom);
    QTest::mouseClick(firstVisible, Qt::LeftButton);
    QCOMPARE(dialog.previewPaneForTest()->activeToolForTest(), AcrTool::Zoom);
}

namespace {

void dragRawPreview(AcrPreviewPane* pane, const QPoint& from, const QPoint& to)
{
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(from), QPointF(pane->mapToGlobal(from)),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pane, &press);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), QPointF(pane->mapToGlobal(to)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pane, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(to),
                        QPointF(pane->mapToGlobal(to)), Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(pane, &release);
}

} // namespace

void AcrDialogTest::straightenFollowsReferenceLine()
{
    AcrPreviewPane pane(nullptr, QString());
    pane.resize(400, 300);
    QImage image(400, 200, QImage::Format_ARGB32);
    image.fill(Qt::gray);
    pane.setPreviewImageForTest(image);
    pane.setActiveTool(AcrTool::Straighten);
    pane.show();
    QCoreApplication::processEvents();

    QSignalSpy angles(&pane, &AcrPreviewPane::straightenPicked);
    const QPoint start = pane.imageRectForTest().center();
    dragRawPreview(&pane, start, start + QPoint(40, 0));
    dragRawPreview(&pane, start, start + QPoint(40, 20));
    QCOMPARE(angles.size(), 2);
    QVERIFY(qAbs(angles.at(0).at(0).toDouble()) < 0.01);
    QVERIFY(qAbs(angles.at(1).at(0).toDouble() + 26.565) < 0.01);
}

void AcrDialogTest::secondCropUsesVisibleFrame()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(nullptr, AcrAsShot{5500, 0}, QString(), nullptr);
    dialog.resize(900, 640);
    dialog.show();
    QCoreApplication::processEvents();

    AcrPreviewPane* pane = dialog.previewPaneForTest();
    QTest::mouseClick(dialog.toolbarForTest()->buttonForTest(AcrTool::Crop), Qt::LeftButton);
    QImage image(400, 300, QImage::Format_ARGB32);
    image.fill(Qt::gray);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    QRect frame = pane->imageRectForTest();
    QVERIFY(!frame.isEmpty());
    dragRawPreview(pane, frame.topLeft(),
                   frame.topLeft() + QPoint(frame.width() / 2, frame.height()));

    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    frame = pane->imageRectForTest();
    dragRawPreview(pane, frame.topLeft() + QPoint(frame.width() / 2, 0),
                   frame.topLeft() + QPoint(frame.width(), frame.height()));
    const auto crop =
        AcrToolState::decode(AcrSettings::decode(dialog.settingsText()).raw(acr::Tools));
    QVERIFY(crop.hasCrop);
    QVERIFY(qAbs(crop.cropX - 0.25) < 0.01);
    QVERIFY(qAbs(crop.cropWidth - 0.25) < 0.01);
}

void AcrDialogTest::remainingToolsStoreEditsAndGeometry()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(nullptr, AcrAsShot{5500, 0}, QString(), nullptr);
    dialog.resize(900, 640);
    dialog.show();
    QCoreApplication::processEvents();
    AcrPreviewPane* pane = dialog.previewPaneForTest();
    AcrToolbar* bar = dialog.toolbarForTest();
    auto* options = dialog.findChild<AcrToolOptions*>();
    QVERIFY(options);
    QImage image(400, 300, QImage::Format_ARGB32);
    image.fill(QColor(120, 120, 120));
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    QVERIFY(!pane->imageRectForTest().isEmpty());
    auto imageRect = [pane]() { return pane->imageRectForTest(); };

    // Rotate CW then CCW returns to the original orientation.
    QTest::mouseClick(bar->rotateButtonForTest(1), Qt::LeftButton);
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("rot:1")),
             qPrintable(dialog.settingsText()));
    QTest::mouseClick(bar->rotateButtonForTest(-1), Qt::LeftButton);
    QVERIFY2(!dialog.settingsText().contains(QStringLiteral("rot:")),
             qPrintable(dialog.settingsText()));

    const auto drag = [pane](const QPoint& from, const QPoint& to) {
        dragRawPreview(pane, from, to);
    };

    // Crop drag and straighten store geometry.
    QTest::mouseClick(bar->buttonForTest(AcrTool::Crop), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    drag(imageRect().topLeft() + QPoint(imageRect().width() / 4, imageRect().height() / 4),
         imageRect().topLeft() + QPoint(imageRect().width() * 3 / 4, imageRect().height() * 3 / 4));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("crop:")),
             qPrintable(dialog.settingsText()));
    QTest::mouseClick(bar->buttonForTest(AcrTool::Straighten), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    drag(imageRect().center() - QPoint(40, 0), imageRect().center() + QPoint(40, 0));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("crop:")),
             qPrintable(dialog.settingsText()));

    // Spot Removal click.
    QTest::mouseClick(bar->buttonForTest(AcrTool::SpotRemoval), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    QTest::mouseClick(pane, Qt::LeftButton, Qt::NoModifier, pane->imageRectForTest().center());
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("spot:")),
             qPrintable(dialog.settingsText()));

    // Red Eye drag.
    QTest::mouseClick(bar->buttonForTest(AcrTool::RedEye), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    drag(imageRect().center() - QPoint(10, 8), imageRect().center() + QPoint(10, 8));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("redeye:")),
             qPrintable(dialog.settingsText()));

    // Brush, graduated, radial store local records with the options effects.
    auto* exposure = options->spinForTest(QStringLiteral("acrLocalExposure"));
    QVERIFY(exposure);
    exposure->setValue(0.5);
    QTest::mouseClick(bar->buttonForTest(AcrTool::AdjustmentBrush), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    drag(pane->imageRectForTest().center() - QPoint(15, 0),
         pane->imageRectForTest().center() + QPoint(15, 0));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("local:0,")),
             qPrintable(dialog.settingsText()));
    QTest::mouseClick(bar->buttonForTest(AcrTool::GraduatedFilter), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    drag(pane->imageRectForTest().topLeft() + QPoint(30, 30),
         pane->imageRectForTest().bottomRight() - QPoint(30, 30));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("local:1,")),
             qPrintable(dialog.settingsText()));
    QTest::mouseClick(bar->buttonForTest(AcrTool::RadialFilter), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    drag(pane->imageRectForTest().center(), pane->imageRectForTest().center() + QPoint(25, 18));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("local:2,")),
             qPrintable(dialog.settingsText()));

    // Targeted Adjustment changes a Tone Curve slider from a preview drag.
    QTest::mouseClick(bar->buttonForTest(AcrTool::Zoom), Qt::LeftButton);
    dialog.tabBarForTest()->setCurrentIndex(1);
    QTest::mouseClick(bar->buttonForTest(AcrTool::TargetedAdjustment), Qt::LeftButton);
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    auto* param = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::ParamDarks));
    QVERIFY(param);
    const double beforeParam = param->value();
    drag(pane->imageRectForTest().center() + QPoint(0, 20),
         pane->imageRectForTest().center() - QPoint(0, 20));
    QVERIFY2(param->value() > beforeParam,
             qPrintable(QStringLiteral("%1 <= %2").arg(param->value()).arg(beforeParam)));
    dialog.hide();
}

void AcrDialogTest::transformAndBeforeAfterControls()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    AcrPreviewPane* pane = dialog.previewPaneForTest();
    QVERIFY(pane);
    pane->setPreviewImageForTest(QImage(8, 8, QImage::Format_ARGB32));
    pane->setBeforeImage(QImage(4, 4, QImage::Format_ARGB32));
    QToolButton* toggle = pane->previewToggleForTest();
    QVERIFY(toggle);
    QVERIFY(toggle->isChecked());
    QTest::mouseClick(toggle, Qt::LeftButton);
    QVERIFY(!pane->previewEnabled());
    QCOMPARE(pane->displayedImageForTest().size(), QSize(4, 4));
    QTest::mouseClick(toggle, Qt::LeftButton);
    QCOMPARE(pane->displayedImageForTest().size(), QSize(8, 8));

    auto* vertical = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::PerspectiveVertical));
    QVERIFY(vertical);
    vertical->setValue(30);
    emit vertical->valueChanged();
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("PerV=30")),
             qPrintable(dialog.settingsText()));
    QCOMPARE(dialog.tabBarForTest()->count(), 10);
    QVERIFY(!dialog.findChild<AcrSnapshotsPanel*>());

    PicturaRawDialog raw(nullptr, AcrAsShot{5500, 0}, QString());
    QCOMPARE(raw.tabBarForTest()->count(), 11);
    QCOMPARE(raw.tabBarForTest()->tabToolTip(10), QStringLiteral("Snapshots"));
    QVERIFY(raw.findChild<AcrSnapshotsPanel*>());
}

void AcrDialogTest::zoomHandSamplerAndWhiteBalanceToolsActOnPreview()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(900, 640);
    dialog.show();
    QCoreApplication::processEvents();

    AcrPreviewPane* pane = dialog.previewPaneForTest();
    QVERIFY(pane);
    QImage image(1000, 800, QImage::Format_ARGB32);
    image.fill(QColor(200, 120, 80));
    pane->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
    QVERIFY(!pane->imageRectForTest().isEmpty());

    QTest::mouseClick(pane, Qt::LeftButton, Qt::NoModifier, pane->imageRectForTest().center());
    QCoreApplication::processEvents();
    QVERIFY(pane->zoomEditForTest()->text() != QStringLiteral("Fit"));

    AcrToolbar* bar = dialog.toolbarForTest();
    QTest::mouseClick(bar->buttonForTest(AcrTool::Hand), Qt::LeftButton);
    const QPoint start = pane->imageRectForTest().center();
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(start),
                      QPointF(pane->mapToGlobal(start)), Qt::LeftButton, Qt::LeftButton,
                      Qt::NoModifier);
    QApplication::sendEvent(pane, &press);
    const QPoint end = start + QPoint(24, 16);
    QMouseEvent move(QEvent::MouseMove, QPointF(end), QPointF(pane->mapToGlobal(end)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(pane, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(end),
                        QPointF(pane->mapToGlobal(end)), Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(pane, &release);
    QCoreApplication::processEvents();
    QVERIFY(pane->panForTest().x() != 0.0 || pane->panForTest().y() != 0.0);

    QTest::mouseClick(bar->buttonForTest(AcrTool::ColorSampler), Qt::LeftButton);
    const QPoint spot = pane->imageRectForTest().center();
    QTest::mouseClick(pane, Qt::LeftButton, Qt::NoModifier, spot);
    QCOMPARE(pane->colorSampleCountForTest(), 1);
    QCOMPARE(pane->colorSampleForTest(0), QColor(200, 120, 80));
    auto* hint = dialog.findChild<QLabel*>(QStringLiteral("rawToolHint"));
    QVERIFY(hint);
    QVERIFY2(hint->text().contains(QStringLiteral("R: 200")), qPrintable(hint->text()));

    PicturaRawDialog raw(nullptr, AcrAsShot{5500, 10}, QString(), nullptr,
                         QStringLiteral("IMG_6328.DNG"), QStringLiteral("Background"));
    raw.resize(900, 640);
    raw.show();
    QCoreApplication::processEvents();
    AcrPreviewPane* rawPane = raw.previewPaneForTest();
    QImage warm(240, 180, QImage::Format_ARGB32);
    warm.fill(QColor(220, 140, 80));
    rawPane->setPreviewImageForTest(warm);
    QCoreApplication::processEvents();
    auto* temperature = raw.findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
    QVERIFY(temperature);
    const double before = temperature->value();
    QTest::mouseClick(raw.toolbarForTest()->buttonForTest(AcrTool::WhiteBalance), Qt::LeftButton);
    QVERIFY(!rawPane->imageRectForTest().isEmpty());
    QTest::mouseClick(rawPane, Qt::LeftButton, Qt::NoModifier,
                      rawPane->imageRectForTest().center());
    QVERIFY2(temperature->value() < before,
             qPrintable(QStringLiteral("%1 >= %2").arg(temperature->value()).arg(before)));
    QVERIFY2(raw.settingsText().contains(QStringLiteral("Temp=")), qPrintable(raw.settingsText()));
    raw.hide();
    dialog.hide();
}

void AcrDialogTest::presetsApplyAndSnapshotsRestore()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(nullptr, AcrAsShot{5000, 0}, QString());
    auto* presets = dialog.findChild<AcrPresetsPanel*>();
    auto* snapshots = dialog.findChild<AcrSnapshotsPanel*>();
    QVERIFY(presets);
    QVERIFY(snapshots);
    QVERIFY(presets->presetNames().contains(QStringLiteral("Punch")));
    QCOMPARE(presets->listForTest()->count(), presets->presetNames().size());

    QVERIFY(presets->applyPreset(QStringLiteral("Punch")));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("Cr12=25")),
             qPrintable(dialog.settingsText()));
    auto* contrast = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Contrast));
    QVERIFY(contrast);
    QCOMPARE(contrast->value(), 25.0);

    QCOMPARE(snapshots->saveSnapshot(QStringLiteral("Look A")), QStringLiteral("Look A"));
    QCOMPARE(snapshots->snapshotCount(), 1);
    QCOMPARE(snapshots->listForTest()->count(), 1);

    QVERIFY(presets->applyPreset(QStringLiteral("Default")));
    QVERIFY2(dialog.settingsText().isEmpty(), qPrintable(dialog.settingsText()));
    QCOMPARE(contrast->value(), 0.0);

    QVERIFY(snapshots->restoreSnapshot(0));
    QVERIFY2(dialog.settingsText().contains(QStringLiteral("Cr12=25")),
             qPrintable(dialog.settingsText()));
    QCOMPARE(contrast->value(), 25.0);
}


void AcrDialogTest::toolStateRoundTripsPkOp()
{
    AcrToolState state;
    state.rotation = 3;
    state.setCrop(0.1, 0.2, 0.7, 0.6);
    state.cropAngle = -2.5;
    state.spots.append(AcrRawSpot{0.25, 0.75, 0.04, 1});
    state.redEyes.append(AcrRawRedEye{0.4, 0.3, 0.05, 0.04, 50.0, 60.0});
    AcrRawLocal local;
    local.kind = 1;
    local.points = {QPointF(0.1, 0.2), QPointF(0.8, 0.7)};
    local.radius = 0.02;
    local.feather = 0.4;
    local.effects.exposure = 0.5;
    local.effects.contrast = 12.0;
    state.locals.append(local);
    const QString encoded = state.encode();
    const AcrToolState again = AcrToolState::decode(encoded.toUtf8());
    QCOMPARE(again.rotation, 3);
    QVERIFY(again.hasCrop);
    QCOMPARE(again.cropX, 0.1);
    QCOMPARE(again.cropAngle, -2.5);
    QCOMPARE(again.spots.size(), 1);
    QCOMPARE(again.spots.at(0).mode, 1);
    QCOMPARE(again.redEyes.size(), 1);
    QCOMPARE(again.redEyes.at(0).darken, 60.0);
    QCOMPARE(again.locals.size(), 1);
    QCOMPARE(again.locals.at(0).kind, 1);
    QCOMPARE(again.locals.at(0).points.size(), 2);
    QCOMPARE(again.locals.at(0).effects.exposure, 0.5);
    QCOMPARE(AcrToolState::decode(QByteArray()).isEmpty(), true);
}

PICTURA_QT_TEST_MAIN(AcrDialogTest)
#include "tst_acr_dialog.moc"
