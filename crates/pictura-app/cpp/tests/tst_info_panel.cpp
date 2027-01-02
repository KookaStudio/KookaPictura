#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QDataStream>
#include <QtCore/QPointF>
#include <QtCore/QScopeGuard>
#include <QtCore/QRegularExpression>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <QtGui/QScreen>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include <cmath>

#include "color_models.h"
#include "color_picker_dialog.h"
#include "frame.h"
#include "image_view.h"
#include "tools.h"
#include "api/layers_bridge.h"
#include "api/engine_bridge.h"
#include "panels/info_panel.h"
#include "panels/layers_panel_test_access.h"
#include "api/document_bridge.h"
#include "api/paint_bridge.h"

#include "qt_test_support.h"

static bool writeSamplerHdrFixture(const QString& path, float mergedRed = 4.0f)
{
    const auto writeSamples = [mergedRed](QDataStream& stream) {
        for (const float sample : {mergedRed, 0.5f, 0.25f, 0.5f}) {
            stream << sample;
        }
    };
    QByteArray layers;
    QDataStream layer(&layers, QIODevice::WriteOnly);
    layer.setFloatingPointPrecision(QDataStream::SinglePrecision);
    layer << qint16(-1) << qint32(0) << qint32(0) << qint32(1) << qint32(1) << quint16(4);
    for (const auto id : {0, 1, 2, -1}) {
        layer << qint16(id) << quint32(6);
    }
    layer.writeRawData("8BIMnorm", 8);
    layer << quint8(255) << quint8(0) << quint8(0) << quint8(0);
    layer << quint32(12) << quint32(0) << quint32(0);
    layer.writeRawData("\001H\000\000", 4);
    for (const float sample : {4.0f, 0.5f, 0.25f, 0.5f}) {
        layer << quint16(0) << sample;
    }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    QDataStream out(&file);
    out.setFloatingPointPrecision(QDataStream::SinglePrecision);
    out.writeRawData("8BPS", 4);
    out << quint16(1) << quint32(0) << quint16(0) << quint16(4);
    out << quint32(1) << quint32(1) << quint16(32) << quint16(3);
    out << quint32(0) << quint32(0);
    out << quint32(layers.size() + 8) << quint32(layers.size());
    out.writeRawData(layers.constData(), layers.size());
    out << quint32(0) << quint16(0);
    writeSamples(out);
    return out.status() == QDataStream::Ok && file.flush();
}

static QString single(QRgb c)
{
    return QStringLiteral("R : %1  G : %2  B : %3").arg(qRed(c)).arg(qGreen(c)).arg(qBlue(c));
}

// The CMYK readout of `color`, marked when the Color Picker shows its alert.
static QString cmykText(const QColor& color)
{
    const pictura::CmykPercent inks = pictura::rgbToCmyk(color);
    const QLatin1String mark(
        pictura::picker_in_gamut(color.red(), color.green(), color.blue()) ? "" : "!");
    return QStringLiteral("C : %1%5  M : %2%5  Y : %3%5  K : %4%5")
        .arg(std::lround(inks.c))
        .arg(std::lround(inks.m))
        .arg(std::lround(inks.y))
        .arg(std::lround(inks.k))
        .arg(mark);
}

class InfoPanelTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void samplerCellsLayout();
    void samplerCellsStable();
    void samplerCellsUpdate();
    void samplerCellOutside();
    void samplerCellsModes();
    void samplerCellsDepth();
    void samplerCellsSettings();
    void samplerSettingsSurviveSave();
    void defaultColorModeIsActualColor();
    void colorBlockReadsRgbAndSwitchesModes();
    void colorMenuModes();
    void colorMenuHasCs6Entries();
    void bitDepthScalesRgb();
    void measurementUnitReformatsPosition();
    void physicalUnitsUseDocumentPpi();
    void opacityReadoutUsesLayerOpacity();
    void unitInheritanceAndNoSizeMenu();
    void selectionDrivesSizeAndBlanksWithoutOne();
    void rulerModeSwapsTopRightBlock();
    void rulerModeKeepsTheColorMode();
    void offCanvasBlanksColorReadouts();
    void docLineIsPresent();
    void documentDetailsShowDimensionsModeAndState();
    void documentDetailsZoomFollowsCanvas();
    void documentDetailsPhysicalUnitsUsePpi();
    void documentDetailsTrackFileState();
    void documentDetailsListExtraChannels();
    void layerDetailsShowTypeChannelsAndPixel();
    void layerDetailsShowShapeType();
    void layerDetailsFollowLayersPanelSelection();
    void detailNumbersUseNumericLocale();
    void detailsBlankWithoutDocument();
    void cursorMoveDoesNotRestatTheDocument();
    void cursorMovesReuseTheSelectionBounds();
    void toolRowDescribesActiveTool();
    void toolHintsOnePerLineCapitalisedReducedFont();
    void menuOpensBesideItsButton();
    void labMatchesColorPicker();
    void cmykMatchesColorPicker();
    void cmykReadoutFollowsProfile();
    void pointerAveragesOverTheSampleSize();
    void samplersFollowTheSampleSize();
    void averagesWeightColorByAlpha();
    void cmykMarksOutOfGamutColors();
    void colourAndDocumentSizeUseNumericLocale();
    void rulerAngleAndLengthUseNumericLocale();
    void rtlRulerMeasurement();
    void positionAndSizeUseNumericLocale();
    void customScaleUsesNumericLocale();

private:
    void openDocument(const QString& name);
    void openSamplerBands();
    pictura::EyedropperGroup* eyedropper() const;
    void setSampleSize(int size);
    // Fill the open document with `rgb` and hover it.
    void hoverColor(QRgb rgb);

    pictura::test::ScopedDefaultLocale baseline_{QLocale::c()};
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::InfoPanel* panel_ = nullptr;
};

void InfoPanelTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void InfoPanelTest::cleanup()
{
    setSampleSize(1);
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
    view_ = nullptr;
    panel_ = nullptr;
}

pictura::EyedropperGroup* InfoPanelTest::eyedropper() const
{
    return window_->findChild<pictura::ToolController*>()
        ->optionsFor<pictura::EyedropperGroup>(pictura::ToolId::Eyedropper);
}

void InfoPanelTest::setSampleSize(int size)
{
    pictura::EyedropperOptions options = eyedropper()->get();
    options.sampleSize = size;
    eyedropper()->set(options);
}

void InfoPanelTest::openDocument(const QString& name)
{
    const bool created = window_->newDocument(name, 16, 16, QStringLiteral("rgb"), 8,
                                              QStringLiteral("white"));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY2(created && view_ && panel_, "info fixture");
    panel_->setView(view_);
    // The panel outlives a document, so reset its readout state for isolation.
    panel_->setColorModeForTest(0, QStringLiteral("Actual Color"));
    panel_->setColorModeForTest(1, QStringLiteral("CMYK"));
    panel_->setMeasurementUnitForTest(0, QStringLiteral("Pixels"));
    panel_->setMeasurementUnitForTest(1, QStringLiteral("Pixels"));
    panel_->setBitDepthForTest(0, 8);
    panel_->setBitDepthForTest(1, 8);
    panel_->setZoom(1.0);
}

void InfoPanelTest::defaultColorModeIsActualColor()
{
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY2(panel_ != nullptr, "panel exists before any document");
    QCOMPARE(panel_->colorModeForTest(0), QStringLiteral("Actual Color"));
    QCOMPARE(panel_->colorModeForTest(1), QStringLiteral("CMYK"));
}

void InfoPanelTest::colorBlockReadsRgbAndSwitchesModes()
{
    openDocument(QStringLiteral("Color"));
    panel_->setCursorPosition(QPointF(2, 2));

    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("R : 255")), "rgb readout");
    QVERIFY2(panel_->colorBlockTextForTest(1).contains(QStringLiteral("C : 0")),
             "top-right defaults to CMYK");

    panel_->setColorModeForTest(0, QStringLiteral("CMYK"));
    const QString cmyk = panel_->colorBlockTextForTest(0);
    QVERIFY2(cmyk.contains(QStringLiteral("C : 0")) && cmyk.contains(QStringLiteral("M : 0"))
                 && cmyk.contains(QStringLiteral("Y : 0")) && cmyk.contains(QStringLiteral("K : 0")),
             "top-left switches to CMYK rows");

    panel_->setColorModeForTest(0, QStringLiteral("Grayscale"));
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("K : 255")),
             "grayscale uses qGray");
}

void InfoPanelTest::colorMenuModes()
{
    openDocument(QStringLiteral("ColorMenu"));
    const int layer = view_->add_layer(0);
    QVERIFY(layer >= 0);
    view_->set_active_layer(QString::number(layer));
    panel_->setCursorPosition(QPointF(2, 2));

    panel_->setColorModeForTest(0, QStringLiteral("Proof Color"));
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("R : 255")),
             "proof color reads rgb");

    panel_->setColorModeForTest(0, QStringLiteral("Total Ink"));
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("Ink : 0")),
             "total ink sums cmyk");

    panel_->setColorModeForTest(0, QStringLiteral("Opacity"));
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("Op : 100")),
             "opacity is a percentage");

    panel_->setColorModeForTest(0, QStringLiteral("Lab"));
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("L : 100")), "lab rows");
}

void InfoPanelTest::colorMenuHasCs6Entries()
{
    openDocument(QStringLiteral("MenuTexts"));
    const QStringList expected = {QStringLiteral("Actual Color"), QStringLiteral("Proof Color"),
                                  QStringLiteral("---"),          QStringLiteral("Grayscale"),
                                  QStringLiteral("RGB"),          QStringLiteral("HSB"),
                                  QStringLiteral("CMYK"),         QStringLiteral("Lab"),
                                  QStringLiteral("---"),          QStringLiteral("Total Ink"),
                                  QStringLiteral("Opacity"),      QStringLiteral("---"),
                                  QStringLiteral("8-bit"),        QStringLiteral("16-bit"),
                                  QStringLiteral("32-bit")};
    QCOMPARE(panel_->colorMenuTextsForTest(0), expected);
    QCOMPARE(panel_->colorMenuTextsForTest(1), expected);
}

void InfoPanelTest::bitDepthScalesRgb()
{
    openDocument(QStringLiteral("Depth"));
    panel_->setCursorPosition(QPointF(2, 2));
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("R : 255")), "8-bit raw");
    QCOMPARE(panel_->colorFooterForTest(0), QStringLiteral("8-bit"));

    panel_->setBitDepthForTest(0, 16);
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("R : 65535")),
             "16-bit scales 255");
    QCOMPARE(panel_->colorFooterForTest(0), QStringLiteral("16-bit"));

    panel_->setBitDepthForTest(0, 32);
    QVERIFY2(panel_->colorBlockTextForTest(0).contains(QStringLiteral("R : 1.000")),
             "32-bit is a unit value");
    QCOMPARE(panel_->colorFooterForTest(0), QStringLiteral("32-bit"));
}

void InfoPanelTest::measurementUnitReformatsPosition()
{
    openDocument(QStringLiteral("Units"));
    panel_->setCursorPosition(QPointF(2, 2));
    QCOMPARE(panel_->positionTextForTest(), QStringLiteral("2, 2"));

    // 72 PPI: 2 px = 0.71 mm.
    panel_->setMeasurementUnitForTest(0, QStringLiteral("Millimeters"));
    QCOMPARE(panel_->positionTextForTest(), QStringLiteral("0.71, 0.71"));

    panel_->setMeasurementUnitForTest(0, QStringLiteral("Pixels"));
    QCOMPARE(panel_->positionTextForTest(), QStringLiteral("2, 2"));
}

void InfoPanelTest::physicalUnitsUseDocumentPpi()
{
    QVERIFY(window_->newDocument(QStringLiteral("Ppi"), 600, 600, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    QVERIFY(pictura::image_size_apply(*view_, QString(), 600, 600, 300.0, false));
    panel_->setView(view_);
    panel_->setCursorPosition(QPointF(300, 300));
    panel_->setMeasurementUnitForTest(0, QStringLiteral("Inches"));
    QCOMPARE(panel_->positionTextForTest(), QStringLiteral("1.00, 1.00"));
}

void InfoPanelTest::opacityReadoutUsesLayerOpacity()
{
    openDocument(QStringLiteral("Opacity"));
    QVERIFY2(view_->background_from_layer(QStringLiteral("0")),
             "the fixture starts with a real Background");
    const int layer = view_->add_layer(0);
    QVERIFY(layer >= 0);
    view_->set_active_layer(QString::number(layer));
    QVERIFY(view_->set_layer_opacity(layer, 128));
    panel_->setCursorPosition(QPointF(2, 2));
    panel_->setColorModeForTest(0, QStringLiteral("Opacity"));
    QCOMPARE(panel_->colorBlockTextForTest(0), QStringLiteral("Op : 50"));

    view_->set_active_layer(QStringLiteral("0"));
    panel_->refresh();
    QCOMPARE(panel_->colorBlockTextForTest(0), QStringLiteral("Op : "));
}

void InfoPanelTest::unitInheritanceAndNoSizeMenu()
{
    openDocument(QStringLiteral("SharedUnit"));
    QVERIFY2(!panel_->sizeBlockHasMenuForTest(), "W/H inherits its unit, no menu");

    QVERIFY2(view_->select_rect(2, 2, 4, 4, QStringLiteral("new"), 0.0), "select rect");
    panel_->refresh();
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("4 × 4"));

    // 72 PPI: 4 px = 1.41 mm; the X/Y unit drives the W/H block too.
    panel_->setCursorPosition(QPointF(2, 2));
    panel_->setMeasurementUnitForTest(0, QStringLiteral("Millimeters"));
    QCOMPARE(panel_->positionTextForTest(), QStringLiteral("0.71, 0.71"));
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("1.41 × 1.41"));
}

void InfoPanelTest::selectionDrivesSizeAndBlanksWithoutOne()
{
    openDocument(QStringLiteral("Selection"));
    QVERIFY2(panel_->sizeTextForTest().isEmpty(), "no selection blanks W/H");

    QVERIFY2(view_->select_rect(2, 2, 4, 4, QStringLiteral("new"), 0.0), "select rect");
    panel_->refresh();
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("4 × 4"));

    panel_->setMeasurementUnitForTest(1, QStringLiteral("Millimeters"));
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("1.41 × 1.41"));
}

void InfoPanelTest::rulerModeSwapsTopRightBlock()
{
    openDocument(QStringLiteral("Ruler"));
    panel_->setRulerMode(true);
    QVERIFY2(panel_->rulerMode(), "ruler mode on");
    QVERIFY2(panel_->rulerTextForTest().isEmpty(), "no line -> blank A/L");
    QVERIFY2(panel_->sizeTextForTest().isEmpty(), "no line -> blank W/H");

    pictura::set_ruler(*view_, 2.0, 3.0, 2.0, 13.0, false);
    panel_->refresh();
    QVERIFY2(panel_->rulerTextForTest().contains(QStringLiteral("-90.0")), "angle readout");
    QVERIFY2(panel_->rulerTextForTest().contains(QStringLiteral("10.0")), "length readout");
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("0 × 10"));

    QVERIFY(view_->select_rect(2, 2, 4, 4, QStringLiteral("new"), 0.0));
    panel_->setRulerMode(false);
    QVERIFY2(panel_->colorBlockTextForTest(1).contains(QStringLiteral("C :")),
             "CMYK block restored");
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("4 × 4"));
}

// [info_ruler_keeps_mode]
void InfoPanelTest::rulerModeKeepsTheColorMode()
{
    openDocument(QStringLiteral("RulerKeepsMode"));
    panel_->setColorModeForTest(1, QStringLiteral("Lab"));
    panel_->setBitDepthForTest(1, 16);
    panel_->setRulerMode(true);
    panel_->setRulerMode(false);
    QCOMPARE(panel_->colorModeForTest(1), QStringLiteral("Lab"));
    QCOMPARE(panel_->colorFooterForTest(1), QStringLiteral("16-bit"));
    QVERIFY2(panel_->colorBlockTextForTest(1).startsWith(QStringLiteral("L :")),
             qPrintable(panel_->colorBlockTextForTest(1)));
}

void InfoPanelTest::offCanvasBlanksColorReadouts()
{
    openDocument(QStringLiteral("OffCanvas"));
    panel_->setCursorPosition(QPointF(100, 100));
    QVERIFY2(!panel_->colorBlockTextForTest(0).contains(QStringLiteral("255")),
             "off-canvas RGB blank");
    QVERIFY2(!panel_->colorBlockTextForTest(1).contains(QStringLiteral("0")),
             "off-canvas CMYK blank");
}

void InfoPanelTest::docLineIsPresent()
{
    openDocument(QStringLiteral("Doc"));
    panel_->setCursorPosition(QPointF(2, 2));
    QVERIFY2(panel_->docTextForTest().startsWith(QStringLiteral("Doc: ")), "doc line present");
    // A 16x16 RGB document holds an 8-plane footprint = 2048 bytes = 2.0K.
    QVERIFY2(panel_->docTextForTest().contains(QStringLiteral("2.0K")), "memory footprint");
}

void InfoPanelTest::documentDetailsShowDimensionsModeAndState()
{
    openDocument(QStringLiteral("Details"));
    const QStringList expected = {
        QStringLiteral("Size: 16 × 16 px · 0.22 × 0.22 in · 0.56 × 0.56 cm"),
        QStringLiteral("Color: RGB · 8-bit/channel · Channels (3): R, G, B"),
        QStringLiteral("Layers: 1 · File: — · Modified: No"),
        QStringLiteral("Zoom: 100%"),
        QStringLiteral("Path: Untitled"),
    };
    QCOMPARE(panel_->documentDetailsForTest(), expected.join(QLatin1Char('\n')));
}

void InfoPanelTest::documentDetailsZoomFollowsCanvas()
{
    openDocument(QStringLiteral("ZoomDetails"));
    panel_->setView(view_);
    QVERIFY2(panel_->documentDetailsForTest().contains(QStringLiteral("Zoom: 100%")),
             qPrintable(panel_->documentDetailsForTest()));
    auto* canvas = window_->imageView();
    QVERIFY(canvas != nullptr);
    canvas->setZoom(2.0, QPointF(8, 8));
    QCoreApplication::processEvents();
    QVERIFY2(panel_->documentDetailsForTest().contains(QStringLiteral("Zoom: 200%")),
             qPrintable(panel_->documentDetailsForTest()));
    canvas->setZoom(0.5, QPointF(8, 8));
    QCoreApplication::processEvents();
    QVERIFY2(panel_->documentDetailsForTest().contains(QStringLiteral("Zoom: 50%")),
             qPrintable(panel_->documentDetailsForTest()));
}

void InfoPanelTest::documentDetailsPhysicalUnitsUsePpi()
{
    QVERIFY(window_->newDocument(QStringLiteral("PpiDetails"), 600, 600, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    QVERIFY(pictura::image_size_apply(*view_, QString(), 600, 600, 300.0, false));
    panel_->setView(view_);
    panel_->refresh();
    QVERIFY2(panel_->documentDetailsForTest().contains(
                 QStringLiteral("Size: 600 × 600 px · 2.00 × 2.00 in · 5.08 × 5.08 cm")),
             qPrintable(panel_->documentDetailsForTest()));
}

void InfoPanelTest::documentDetailsTrackFileState()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("state.png"));
    QImage image(16, 16, QImage::Format_RGB32);
    image.fill(Qt::white);
    QVERIFY(image.save(path));
    const auto sizeText = [](const QString& file) {
        const qint64 bytes = QFileInfo(file).size();
        constexpr double kMiB = 1024.0 * 1024.0;
        return bytes >= qint64(kMiB)
                   ? QString::number(bytes / kMiB, 'f', 1) + QLatin1Char('M')
                   : QString::number(bytes / 1024.0, 'f', 1) + QLatin1Char('K');
    };
    QVERIFY(window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    panel_->setView(view_);
    panel_->refresh();
    QString details = panel_->documentDetailsForTest();
    QVERIFY2(details.contains(QStringLiteral("Path: ") + path), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("File: ") + sizeText(path)), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("Modified: No")), qPrintable(details));

    view_->set_active_layer(QStringLiteral("0"));
    QVERIFY(view_->begin_paint(0xFFFF0000u, 0xFFFFFFFFu, 8, 100, 100, 0, 100, 100, 25,
                               QStringLiteral("normal"), false, false));
    QVERIFY(view_->paint_dab(8.0, 8.0, 1.0));
    QVERIFY(view_->end_paint());
    QCoreApplication::processEvents();
    panel_->refresh();
    details = panel_->documentDetailsForTest();
    QVERIFY2(details.contains(QStringLiteral("Modified: Yes")), qPrintable(details));

    const QString psdPath = dir.filePath(QStringLiteral("state.psd"));
    QVERIFY(window_->saveActiveAs(psdPath));
    QTRY_VERIFY_WITH_TIMEOUT(panel_->documentDetailsForTest().contains(QStringLiteral("Modified: No")),
                             1000);
    details = panel_->documentDetailsForTest();
    QVERIFY2(details.contains(QStringLiteral("Path: ") + psdPath), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("File: ") + sizeText(psdPath)), qPrintable(details));
}

void InfoPanelTest::documentDetailsListExtraChannels()
{
    openDocument(QStringLiteral("ExtraChannels"));
    QVERIFY(pictura::channels_new_alpha_with_options(*view_, QStringLiteral("Alpha 1"), false,
                                                     255, 0, 0, 50) >= 0);
    panel_->refresh();
    QVERIFY2(panel_->documentDetailsForTest().contains(
                 QStringLiteral("Channels (4): R, G, B, Alpha 1")),
             qPrintable(panel_->documentDetailsForTest()));
}

void InfoPanelTest::layerDetailsShowTypeChannelsAndPixel()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("pixels.png"));
    QImage image(16, 16, QImage::Format_ARGB32);
    image.fill(qRgba(10, 20, 30, 128));
    QVERIFY(image.save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    panel_->setView(view_);
    panel_->setCursorPosition(QPointF(2, 2));
    panel_->refresh();
    const QString details = panel_->layerDetailsForTest();
    QVERIFY2(details.contains(QStringLiteral("Layer: pixels (Pixel)")), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("16 × 16 px")), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("Layer channels: R, G, B, A")), qPrintable(details));
    QCOMPARE(panel_->layerPixelForTest(),
             QStringLiteral("Layer pixel: R : 10  G : 20  B : 30  A : 128"));
    panel_->setCursorPosition(QPointF(100, 100));
    QCOMPARE(panel_->layerPixelForTest(), QStringLiteral("Layer pixel: —"));
}

void InfoPanelTest::layerDetailsShowShapeType()
{
    openDocument(QStringLiteral("ShapeInfo"));
    pictura::ShapeSpec square{};
    square.kind = 0;
    square.boxed = true;
    square.x0 = 2;
    square.y0 = 2;
    square.x1 = 8;
    square.y1 = 8;
    const QString shape = pictura::shape_add_layer(*view_, square, 0xffff0000u);
    QVERIFY2(!shape.isEmpty(), "shape layer created");
    view_->set_active_layer(shape);
    panel_->refresh();
    const QString details = panel_->layerDetailsForTest();
    QVERIFY2(details.contains(QStringLiteral("(Shape)")), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("Layer channels: Vector Mask")), qPrintable(details));
}

void InfoPanelTest::layerDetailsFollowLayersPanelSelection()
{
    openDocument(QStringLiteral("LayerSelection"));
    const QString fill = view_->add_solid_fill(0xff00ff00u);
    QVERIFY2(!fill.isEmpty(), "fill layer created");
    QCoreApplication::processEvents();
    auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(layers != nullptr);
    QVERIFY(layersTest(*layers).selectRowForTest(fill));
    QCoreApplication::processEvents();
    QVERIFY2(panel_->layerDetailsForTest().contains(QStringLiteral("(Adjustment)")),
             qPrintable(panel_->layerDetailsForTest()));
    QVERIFY2(panel_->layerDetailsForTest().contains(QStringLiteral("Color Fill 1")),
             qPrintable(panel_->layerDetailsForTest()));
    QVERIFY(layersTest(*layers).selectRowForTest(QStringLiteral("0")));
    QCoreApplication::processEvents();
    QVERIFY2(panel_->layerDetailsForTest().contains(QStringLiteral("Layer 0 (Pixel)")),
             qPrintable(panel_->layerDetailsForTest()));
}

void InfoPanelTest::detailNumbersUseNumericLocale()
{
    const pictura::test::ScopedDefaultLocale numbers{QLocale(QLocale::German)};
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("locale.png"));
    QImage image(16, 16, QImage::Format_RGB32);
    image.fill(Qt::white);
    QVERIFY(image.save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    panel_->setView(view_);
    panel_->refresh();
    const QString details = panel_->documentDetailsForTest();
    QVERIFY2(details.contains(QStringLiteral("0,22 × 0,22 in")), qPrintable(details));
    QVERIFY2(details.contains(QStringLiteral("0,56 × 0,56 cm")), qPrintable(details));
    QVERIFY2(details.contains(QRegularExpression(QStringLiteral(R"(File: \d,\d[KM])"))),
             qPrintable(details));
}

void InfoPanelTest::detailsBlankWithoutDocument()
{
    openDocument(QStringLiteral("BlankDetails"));
    QVERIFY(!panel_->documentDetailsForTest().isEmpty());
    window_->closeDocument(window_->activeDocumentIndex(), false);
    panel_->setView(window_->activeView());
    QVERIFY(panel_->documentDetailsForTest().isEmpty());
    QVERIFY(panel_->layerDetailsForTest().isEmpty());
    QVERIFY(panel_->layerPixelForTest().isEmpty());
}

// #754: a pointer move must not restat the document file. Removing the file
// after opening makes a per-move stat observable: the disk size would fall to
// zero and the line would change.
void InfoPanelTest::cursorMoveDoesNotRestatTheDocument()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("restat.png"));
    QImage image(16, 16, QImage::Format_RGB32);
    image.fill(Qt::white);
    QVERIFY(image.save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY2(view_ && panel_, "open fixture");
    panel_->setView(view_);
    panel_->setCursorPosition(QPointF(2, 2));
    const QString before = panel_->docTextForTest();
    const QString detailsBefore = panel_->documentDetailsForTest();
    const QString layerBefore = panel_->layerDetailsForTest();
    QVERIFY2(before.startsWith(QStringLiteral("Doc: ")), "doc line present");

    QVERIFY(QFile::remove(path));
    panel_->setCursorPosition(QPointF(4, 4));
    QCOMPARE(panel_->docTextForTest(), before);
    QCOMPARE(panel_->documentDetailsForTest(), detailsBefore);
    QCOMPARE(panel_->layerDetailsForTest(), layerBefore);
}

void InfoPanelTest::cursorMovesReuseTheSelectionBounds()
{
    openDocument(QStringLiteral("BoundsCache"));
    QVERIFY(view_->select_rect(2, 2, 4, 4, QStringLiteral("new"), 0.0));
    panel_->refresh();
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("4 × 4"));

    const quint64 computes = view_->selection_bounds_compute_count();
    for (int i = 0; i < 5; ++i) {
        panel_->setCursorPosition(QPointF(1 + 2 * i, 3));
    }
    QCOMPARE(view_->selection_bounds_compute_count(), computes);
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("4 × 4"));

    QVERIFY(view_->select_rect(1, 5, 6, 3, QStringLiteral("new"), 0.0));
    panel_->refresh();
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("6 × 3"));
    QCOMPARE(view_->selection_bounds_compute_count(), computes + 1);
}

void InfoPanelTest::toolRowDescribesActiveTool()
{
    openDocument(QStringLiteral("ToolRow"));
    window_->setActiveTool(pictura::ToolId::Move);
    QCoreApplication::processEvents();
    QVERIFY2(!panel_->toolTextForTest().isEmpty(), "tool row populated");
    QVERIFY2(panel_->toolTextForTest().contains(QStringLiteral("Nudge")),
             "move hints present");
}

void InfoPanelTest::toolHintsOnePerLineCapitalisedReducedFont()
{
    openDocument(QStringLiteral("Hints"));
    const QStringList hints = {QStringLiteral("Arrows nudge 1 px"),
                               QStringLiteral("alt subtract from selection")};
    panel_->setToolInfo(QStringLiteral("Move"), hints);

    const QString text = panel_->toolTextForTest();
    QVERIFY2(text.contains(QStringLiteral("Arrows nudge 1 px\n")), "one hint per line");
    QVERIFY2(text.contains(QStringLiteral("Alt subtract from selection")),
             "hint first letter capitalised");

    auto* label = panel_->findChild<QLabel*>(QStringLiteral("infoTool"));
    QVERIFY(label != nullptr);
    int base = QApplication::font().pixelSize();
    if (base <= 0) {
        base = 12;
    }
    QCOMPARE(label->font().pixelSize(), base - 2);
}

void InfoPanelTest::menuOpensBesideItsButton()
{
    openDocument(QStringLiteral("MenuPos"));
    // The reposition needs the button's screen, so the window must be up.
    window_->show();
    QTest::qWait(0);

    QToolButton* button = nullptr;
    for (QToolButton* candidate : panel_->findChildren<QToolButton*>()) {
        if (candidate->menu()) {
            button = candidate;
            break;
        }
    }
    QVERIFY2(button, "a readout button owns a menu");
    QMenu* menu = button->menu();
    QVERIFY2(menu != nullptr, "the menu is attached");
    // QToolButton::showMenu() blocks until the menu closes, and a real click
    // goes through the same popup(); open it where QToolButton would (below)
    // and let the panel's Show filter move it aside.
    menu->popup(button->mapToGlobal(QPoint(0, button->height())));
    const bool visible = menu->isVisible();
    const QPoint buttonTopLeft = button->mapToGlobal(QPoint(0, 0));
    const QRect buttonRect(buttonTopLeft, button->size());
    const QRect menuRect(menu->geometry());
    const QSize hint = menu->sizeHint();
    const int shownHeight = menu->height();
    // Hide before asserting so a failure never leaves a popup behind.
    menu->hide();

    QVERIFY2(visible, "menu opened");
    QVERIFY2(shownHeight >= hint.height(), "first-open menu is laid out, not clipped");
    QVERIFY2(!menuRect.intersects(buttonRect), "menu does not cover its button");
    QVERIFY2(menuRect.left() >= buttonRect.right() || menuRect.right() <= buttonRect.left(),
             "menu sits beside the button");
    // The panel's Show filter opens the menu flush to the button's right side
    // (`button width + 1`), flipping left only when that would overflow the
    // available area, so the first open is placed explicitly, not merely
    // sized.
    if (QScreen* screen = button->screen()) {
        const QRect area = screen->availableGeometry();
        const int rightPlacement = buttonTopLeft.x() + button->width() + 1;
        if (rightPlacement + hint.width() <= area.right() + 1) {
            QCOMPARE(menuRect.left(), rightPlacement);
        }
        QVERIFY2(area.contains(menuRect),
                 "the first-open menu stays inside the available geometry");
    }
}

void InfoPanelTest::hoverColor(QRgb rgb)
{
    QVERIFY(!view_->add_solid_fill(0xff000000u | rgb).isEmpty());
    QCoreApplication::processEvents();
    panel_->setCursorPosition(QPointF(2, 2));
}

// The picker's Lab fields and the Info panel's Lab readout come from one
// conversion (D50), so the same colour reads the same everywhere.
void InfoPanelTest::labMatchesColorPicker()
{
    openDocument(QStringLiteral("LabAgree"));
    const QColor color(0x22, 0x44, 0xaa);
    hoverColor(color.rgb() & 0xffffff);
    panel_->setColorModeForTest(0, QStringLiteral("Lab"));
    pictura::ColorPickerDialog picker(color);
    const auto field = [&](const char* name) {
        auto* spin = picker.findChild<QSpinBox*>(QLatin1String(name));
        return spin ? spin->value() : 9999;
    };
    const QString expected = QStringLiteral("L : %1  a : %2  b : %3")
                                 .arg(field("colorPickerL"))
                                 .arg(field("colorPickerLabA"))
                                 .arg(field("colorPickerLabB"));
    QCOMPARE(panel_->colorBlockTextForTest(0), expected);
}

void InfoPanelTest::cmykMatchesColorPicker()
{
    openDocument(QStringLiteral("CmykAgree"));
    const QColor color(0xc8, 0x78, 0x50);
    hoverColor(color.rgb() & 0xffffff);
    panel_->setColorModeForTest(0, QStringLiteral("CMYK"));
    pictura::ColorPickerDialog picker(color);
    const auto field = [&](const char* name) {
        auto* spin = picker.findChild<QSpinBox*>(QLatin1String(name));
        return spin ? spin->value() : 9999;
    };
    const QString expected = QStringLiteral("C : %1  M : %2  Y : %3  K : %4")
                                 .arg(field("colorPickerC"))
                                 .arg(field("colorPickerM"))
                                 .arg(field("colorPickerY"))
                                 .arg(field("colorPickerK"));
    QCOMPARE(panel_->colorBlockTextForTest(0).remove(QLatin1Char('!')), expected);
}

// CMYK goes through the working profile, so black is a rich black rather than
// the naive 0/0/0/100.
void InfoPanelTest::cmykReadoutFollowsProfile()
{
    openDocument(QStringLiteral("CmykBlack"));
    hoverColor(0x000000);
    panel_->setColorModeForTest(0, QStringLiteral("CMYK"));
    const QString text = panel_->colorBlockTextForTest(0);
    QCOMPARE(text, cmykText(QColor(0, 0, 0)));
    QVERIFY(!text.contains(QStringLiteral("C : 0")));
}

// [iss_gamut] [iss_in_gamut]
void InfoPanelTest::cmykMarksOutOfGamutColors()
{
    openDocument(QStringLiteral("Gamut"));
    QVERIFY(pictura::add_marker(*view_, 0, 3, 3) >= 0);
    panel_->refresh();
    panel_->setSamplerModeForTest(0, QStringLiteral("CMYK"));
    for (const QColor& color : {QColor(0, 255, 0), QColor(128, 128, 128)}) {
        hoverColor(color.rgb() & 0xffffff);
        pictura::ColorPickerDialog picker(color);
        const auto* alert = picker.findChild<QWidget*>(QStringLiteral("colorPickerGamutAlert"));
        QVERIFY(alert);
        const bool outside = color == QColor(0, 255, 0);
        QCOMPARE(!alert->isHidden(), outside);
        for (const QString& text :
             {panel_->colorBlockTextForTest(1), panel_->samplerCellTextForTest(0)}) {
            QCOMPARE(text.count(QLatin1Char('!')), outside ? 4 : 0);
            QVERIFY2(text.endsWith(cmykText(color)), qPrintable(text));
        }
        QCOMPARE(panel_->colorBlockTextForTest(0), single(color.rgb()));
    }
}

// [iss_pointer] [iss_edge]
void InfoPanelTest::pointerAveragesOverTheSampleSize()
{
    openSamplerBands();
    if (QTest::currentTestFailed()) return;
    panel_->setColorModeForTest(0, QStringLiteral("Actual Color"));
    panel_->setBitDepthForTest(0, 8);
    panel_->setCursorPosition(QPointF(7, 5));
    QCOMPARE(panel_->colorBlockTextForTest(0), single(qRgb(255, 0, 0)));

    window_->findChild<pictura::ToolController*>()->setActiveTool(pictura::ToolId::Eyedropper);
    auto* size = window_->findChild<QComboBox*>(QStringLiteral("optionsEyedropperSize"));
    QVERIFY(size);
    size->setCurrentIndex(size->findData(3));
    QCOMPARE(panel_->colorBlockTextForTest(0), single(qRgb(170, 85, 0)));
    QCOMPARE(panel_->colorBlockTextForTest(0),
             single(pictura::sample_argb_scoped(*view_, 7, 5, 3, 2)));

    for (const int n : {5, 101}) {
        setSampleSize(n);
        for (const QPoint at : {QPoint(0, 0), QPoint(15, 15), QPoint(8, 0)}) {
            panel_->setCursorPosition(at);
            QCOMPARE(panel_->colorBlockTextForTest(0),
                     single(pictura::sample_argb_scoped(*view_, at.x(), at.y(), n, 2)));
        }
    }
    panel_->setCursorPosition(QPointF(0, 0));
    QCOMPARE(panel_->colorBlockTextForTest(0), single(qRgb(127, 127, 0)));
}

// [iss_samplers]
void InfoPanelTest::samplersFollowTheSampleSize()
{
    openSamplerBands();
    if (QTest::currentTestFailed()) return;
    QVERIFY(pictura::add_marker(*view_, 0, 7, 5) >= 0);
    QVERIFY(pictura::add_marker(*view_, 0, 9, 5) >= 0);
    panel_->refresh();
    const auto reads = [this](int index, QRgb color) {
        return panel_->samplerCellTextForTest(index).endsWith(single(color));
    };
    QVERIFY(reads(0, qRgb(255, 0, 0)) && reads(1, qRgb(0, 255, 0)));
    setSampleSize(5);
    QVERIFY2(reads(0, qRgb(153, 102, 0)), qPrintable(panel_->samplerCellTextForTest(0)));
    QVERIFY2(reads(1, qRgb(51, 204, 0)), qPrintable(panel_->samplerCellTextForTest(1)));
    setSampleSize(1);
    QVERIFY(reads(0, qRgb(255, 0, 0)) && reads(1, qRgb(0, 255, 0)));
}

// [iss_alpha] [iss_clear]
void InfoPanelTest::averagesWeightColorByAlpha()
{
    // 20x20 vertical bands: opaque red to x 6, green at one third alpha to x 9, then
    // fully transparent pixels that still hold blue.
    QImage image(20, 20, QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            image.setPixel(x, y, x < 7 ? qRgba(255, 0, 0, 255)
                                       : (x < 10 ? qRgba(0, 255, 0, 85) : qRgba(0, 0, 255, 0)));
        }
    }
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("alpha.png"));
    QVERIFY(image.save(path) && window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    panel_->setView(view_);
    panel_->setColorModeForTest(0, QStringLiteral("Actual Color"));
    panel_->setBitDepthForTest(0, 8);
    setSampleSize(3);
    const QList<QPair<int, QRgb>> expected{
        {10, qRgb(0, 255, 0)}, {6, qRgb(218, 36, 0)}, {15, qRgb(0, 0, 0)}};
    for (const auto& [x, color] : expected) {
        QVERIFY(pictura::add_marker(*view_, 0, x, 10) >= 0);
    }
    const auto check = [&] {
        for (int i = 0; i < expected.size(); ++i) {
            panel_->setCursorPosition(QPointF(expected[i].first, 10));
            QCOMPARE(panel_->colorBlockTextForTest(0), single(expected[i].second));
            QVERIFY2(panel_->samplerCellTextForTest(i).endsWith(single(expected[i].second)),
                     qPrintable(panel_->samplerCellTextForTest(i)));
        }
        // The pointer is over the clear area: no ink, and nothing out of gamut.
        const QString noInk = QStringLiteral("C : 0  M : 0  Y : 0  K : 0");
        QCOMPARE(panel_->colorBlockTextForTest(1), noInk);
        panel_->setSamplerModeForTest(2, QStringLiteral("CMYK"));
        QVERIFY2(panel_->samplerCellTextForTest(2).endsWith(noInk),
                 qPrintable(panel_->samplerCellTextForTest(2)));
        panel_->setSamplerModeForTest(2, QStringLiteral("Actual Color"));
        panel_->setColorModeForTest(1, QStringLiteral("Total Ink"));
        const QString ink = panel_->colorBlockTextForTest(1);
        panel_->setColorModeForTest(1, QStringLiteral("CMYK"));
        QVERIFY2(ink.endsWith(QStringLiteral(": 0")), qPrintable(ink));
    };
    panel_->setColorModeForTest(1, QStringLiteral("CMYK"));
    panel_->refresh();
    check();
    if (QTest::currentTestFailed()) return;
    // The image Match Color previews with is averaged by the panel itself. Swapped
    // channels tell it from the document.
    const auto clear = qScopeGuard([this] { panel_->setColorPreview({}, {}); });
    const auto preview = [](const QImage& straight) { // the format Match Color sends
        return straight.convertToFormat(QImage::Format_RGBA8888);
    };
    panel_->setColorPreview(preview(image.rgbSwapped()), image.rect());
    panel_->setCursorPosition(QPointF(6, 10));
    QCOMPARE(panel_->colorBlockTextForTest(0), single(qRgb(0, 36, 218)));
    panel_->setColorPreview(preview(image), image.rect());
    check();
}

void InfoPanelTest::colourAndDocumentSizeUseNumericLocale()
{
    const pictura::test::ScopedDefaultLocale numbers{QLocale(QLocale::German)};
    openDocument(QStringLiteral("Localized numbers"));
    QVERIFY(panel_ && view_);
    hoverColor(qRgb(128, 128, 128));
    panel_->setBitDepthForTest(0, 32);
    QVERIFY(panel_->colorBlockTextForTest(0).contains(QStringLiteral("R : 0,502")));
    QVERIFY(panel_->docTextForTest().contains(QRegularExpression(QStringLiteral(R"(\d,\d[KM])"))));
}

void InfoPanelTest::rulerAngleAndLengthUseNumericLocale()
{
    const QLocale locale{QLocale::Finnish};
    const pictura::test::ScopedDefaultLocale numbers{locale};
    openDocument(QStringLiteral("Localized ruler"));
    QVERIFY(panel_ && view_);
    panel_->setRulerMode(true);
    const auto restoreMode = qScopeGuard([this] { panel_->setRulerMode(false); });
    pictura::set_ruler(*view_, 2.0, 3.0, 2.0, 13.0, false);
    panel_->refresh();
    QCOMPARE(panel_->rulerTextForTest(), locale.negativeSign() + QStringLiteral("90,0°  10,0"));
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("0 × 10"));
}

void InfoPanelTest::rtlRulerMeasurement()
{
    const auto oldDirection = qApp->layoutDirection();
    const auto restore = qScopeGuard([&] { qApp->setLayoutDirection(oldDirection); });
    qApp->setLayoutDirection(Qt::RightToLeft);
    const pictura::test::ScopedDefaultLocale numbers{QLocale(QLocale::Finnish)};
    openDocument(QStringLiteral("RTL ruler"));
    QVERIFY(panel_ && view_);
    panel_->setRulerMode(true);
    const auto restoreMode = qScopeGuard([this] { panel_->setRulerMode(false); });
    pictura::set_ruler(*view_, 2.0, 3.0, 2.0, 13.0, false);
    panel_->refresh();
    const QString text = panel_->rulerTextForTest();
    QVERIFY(text.contains(QChar(0x2066) + QLocale(QLocale::Finnish).negativeSign() + QStringLiteral("90,0°") + QChar(0x2069)));
    QVERIFY(text.contains(QChar(0x2066) + QStringLiteral("10,0") + QChar(0x2069)));
}

void InfoPanelTest::positionAndSizeUseNumericLocale()
{
    const pictura::test::ScopedDefaultLocale numbers{QLocale(QLocale::German)};
    openDocument(QStringLiteral("Localized position"));
    QVERIFY(panel_ && view_);
    QVERIFY(view_->select_rect(2, 2, 4, 4, QStringLiteral("new"), 0.0));
    panel_->setCursorPosition(QPointF(2, 2));
    panel_->setMeasurementUnitForTest(0, QStringLiteral("Millimeters"));
    panel_->refresh();
    QCOMPARE(panel_->positionTextForTest(), QStringLiteral("0,71, 0,71"));
    QCOMPARE(panel_->sizeTextForTest(), QStringLiteral("1,41 × 1,41"));
}

void InfoPanelTest::customScaleUsesNumericLocale()
{
    const auto previousEdition = qgetenv("PICTURA_EDITION");
    qputenv("PICTURA_EDITION", "extended");
    const auto restoreEdition = qScopeGuard([previousEdition] {
        if (previousEdition.isNull()) qunsetenv("PICTURA_EDITION");
        else qputenv("PICTURA_EDITION", previousEdition);
    });
    const pictura::test::ScopedDefaultLocale numbers{QLocale(QLocale::Finnish)};
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Localized scale"), 16, 16, QStringLiteral("rgb"),
                                8, QStringLiteral("white")));
    auto* view = window->activeView();
    auto* panel = window->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view && panel);
    QVERIFY(pictura::apply_measurement_scale(*view, 50, 1.5, QStringLiteral("µm")));
    panel->setView(view);
    panel->refresh();
    const auto* label = panel->findChild<QLabel*>(QStringLiteral("infoMeasurementScale"));
    QVERIFY(label);
    QCOMPARE(label->text(), QStringLiteral("50 px = 1,5 µm"));
    QCOMPARE(pictura::measurement_scale_values(*view)[1], 1.5);
}


void InfoPanelTest::openSamplerBands()
{
    QTemporaryDir dir;
    QImage image(16, 16, QImage::Format_RGB32);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            image.setPixel(x, y, x < 8 ? qRgb(255, 0, 0) : qRgb(0, 255, 0));
    const QString path = dir.filePath(QStringLiteral("bands.png"));
    QVERIFY(image.save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && panel_);
    panel_->setView(view_);
}

void InfoPanelTest::samplerCellsLayout()
{
    openSamplerBands();
    // Let the panel reach widths the main window's dock can otherwise clamp.
    pictura::InfoPanel panel;
    panel.layout()->setSizeConstraint(QLayout::SetNoConstraint);
    panel.setView(view_);
    panel.resize(500, 700);
    panel.show();
    QVERIFY(QTest::qWaitForWindowExposed(&panel));
    for (int i = 0; i < 4; ++i) {
        QVERIFY(pictura::add_marker(*view_, 0, i + 1, 2) >= 0);
        panel.refresh();
        QCOMPARE(panel.samplerCountForTest(), i + 1);
        QVERIFY(panel.samplerCellTextForTest(i).contains(QStringLiteral("#%1").arg(i + 1)));
    }
    QCOMPARE(panel.samplerColumnsForTest(), 2);
    QWidget* cell = nullptr;
    for (auto* candidate : panel.findChildren<QWidget*>(QStringLiteral("infoBlock"))) {
        if (candidate->property("samplerNumber").toInt() == 1) cell = candidate;
    }
    QVERIFY(cell);
    const int narrowWidth = cell->sizeHint().width() + panel.layout()->contentsMargins().left()
        + panel.layout()->contentsMargins().right();
    panel.resize(narrowWidth, 700);
    QCoreApplication::processEvents();
    QCOMPARE(panel.width(), narrowWidth);
    QCOMPARE(panel.samplerColumnsForTest(), 1);
    for (int i = 0; i < 4; ++i) QVERIFY(panel.samplerCellFitsForTest(i));
}

void InfoPanelTest::samplerCellsStable()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 2, 2) >= 0);
    QVERIFY(pictura::add_marker(*view_, 0, 12, 2) >= 0);
    panel_->refresh();
    const QString a = panel_->samplerCellTextForTest(0);
    const QString b = panel_->samplerCellTextForTest(1);
    QVERIFY(a.contains(QStringLiteral("R : 255")));
    QVERIFY(b.contains(QStringLiteral("G : 255")));
    panel_->setCursorPosition(QPointF(12, 2));
    QVERIFY(panel_->colorBlockTextForTest(0).contains(QStringLiteral("G : 255")));
    panel_->setCursorPosition(QPointF(-1, -1));
    QCOMPARE(panel_->samplerCellTextForTest(0), a);
    QCOMPARE(panel_->samplerCellTextForTest(1), b);
}

void InfoPanelTest::samplerCellsUpdate()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 2, 2) >= 0);
    auto* tools = window_->findChild<pictura::ToolController*>();
    auto* canvas = window_->imageView();
    tools->setActiveTool(pictura::ToolId::ColorSampler);
    canvas->mousePressed(QPointF(2, 2), Qt::LeftButton, 0);
    canvas->mouseMoved(QPointF(12, 2));
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("G : 255")));
    canvas->mouseReleased(QPointF(12, 2));
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("12, 2")));
    QVERIFY(!view_->add_solid_fill(0xff0000ffu).isEmpty());
    QCoreApplication::processEvents();
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("B : 255")));
    QVERIFY(pictura::add_marker(*view_, 0, 3, 3) >= 0);
    QVERIFY(pictura::remove_marker(*view_, 0, 0));
    panel_->refresh();
    QCOMPARE(panel_->samplerCountForTest(), 1);
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("3, 3")));
    openDocument(QStringLiteral("other"));
    QCOMPARE(panel_->samplerCountForTest(), 0);
    window_->closeDocument(window_->activeDocumentIndex(), false);
    panel_->setView(window_->activeView());
    QCOMPARE(panel_->samplerCountForTest(), 1);
}

void InfoPanelTest::samplerCellOutside()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 40, 30) >= 0);
    panel_->refresh();
    const QString text = panel_->samplerCellTextForTest(0);
    QVERIFY(text.contains(QStringLiteral("40, 30")));
    QVERIFY(!text.contains(QStringLiteral("R : 0")));
}

void InfoPanelTest::samplerCellsModes()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 2, 2) >= 0);
    QVERIFY(pictura::add_marker(*view_, 0, 12, 2) >= 0);
    panel_->refresh();
    const QStringList modes = {QStringLiteral("Actual Color"), QStringLiteral("RGB"),
        QStringLiteral("Grayscale"), QStringLiteral("HSB"), QStringLiteral("CMYK"),
        QStringLiteral("Lab"), QStringLiteral("Total Ink")};
    const QStringList menu = panel_->samplerMenuForTest(0);
    for (const auto& mode : modes) QVERIFY(menu.contains(mode));
    QVERIFY(!menu.contains(QStringLiteral("Proof Color")));
    QVERIFY(!menu.contains(QStringLiteral("Opacity")));
    const auto cmyk = pictura::rgbToCmyk(QColor(Qt::red));
    double l = 0, a = 0, b = 0;
    pictura::rgbToLab(QColor(Qt::red), &l, &a, &b);
    const QStringList expected = {
        QStringLiteral("R : 255  G : 0  B : 0"), QStringLiteral("R : 255  G : 0  B : 0"),
        QStringLiteral("K : %1").arg(qGray(qRgb(255, 0, 0))), QStringLiteral("H : 0  S : 100  B : 100"),
        cmykText(Qt::red),
        QStringLiteral("L : %1  a : %2  b : %3").arg(qRound(l)).arg(qRound(a)).arg(qRound(b)),
        QStringLiteral("Ink : %1").arg(qRound(cmyk.c) + qRound(cmyk.m) + qRound(cmyk.y) + qRound(cmyk.k))};
    const auto greenCmyk = pictura::rgbToCmyk(QColor(Qt::green));
    double gl = 0, ga = 0, gb = 0;
    pictura::rgbToLab(QColor(Qt::green), &gl, &ga, &gb);
    const QStringList greenExpected = {
        QStringLiteral("R : 0  G : 255  B : 0"), QStringLiteral("R : 0  G : 255  B : 0"),
        QStringLiteral("K : %1").arg(qGray(qRgb(0, 255, 0))), QStringLiteral("H : 120  S : 100  B : 100"),
        cmykText(Qt::green),
        QStringLiteral("L : %1  a : %2  b : %3").arg(qRound(gl)).arg(qRound(ga)).arg(qRound(gb)),
        QStringLiteral("Ink : %1").arg(qRound(greenCmyk.c) + qRound(greenCmyk.m) + qRound(greenCmyk.y) + qRound(greenCmyk.k))};
    const QString cursorBefore = panel_->colorBlockTextForTest(0);
    for (int i = 0; i < modes.size(); ++i) {
        panel_->setSamplerModeForTest(0, modes[i]);
        panel_->setSamplerModeForTest(1, modes[(i + 1) % modes.size()]);
        QVERIFY2(panel_->samplerCellTextForTest(0).contains(expected[i]), qPrintable(modes[i]));
        QVERIFY2(panel_->samplerCellTextForTest(1).contains(greenExpected[(i + 1) % modes.size()]), qPrintable(modes[(i + 1) % modes.size()]));
        QCOMPARE(panel_->colorBlockTextForTest(0), cursorBefore);
    }
}

void InfoPanelTest::samplerCellsDepth()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 2, 2) >= 0);
    panel_->refresh();
    panel_->setSamplerModeForTest(0, QStringLiteral("RGB"));
    panel_->setSamplerDepthForTest(0, 16);
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("R : 65535")));
    QVERIFY(panel_->samplerFooterForTest(0).contains(QStringLiteral("scaled")));
    panel_->setSamplerDepthForTest(0, 32);
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("R : 1.000")));
    QVERIFY(panel_->samplerFooterForTest(0).contains(QStringLiteral("scaled")));
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("native.psd"));
    QVERIFY(writeSamplerHdrFixture(path));
    QVERIFY(window_->openPath(path));
    view_ = window_->activeView();
    panel_->setView(view_);
    QVERIFY(pictura::add_marker(*view_, 0, 0, 0) >= 0);
    panel_->refresh();
    for (const QString& mode : {QStringLiteral("Actual Color"), QStringLiteral("RGB")}) {
        panel_->setSamplerModeForTest(0, mode);
        panel_->setSamplerDepthForTest(0, 32);
        const QString text = panel_->samplerCellTextForTest(0);
        QVERIFY(text.contains(QStringLiteral("R : 4")));
        QVERIFY(text.contains(QStringLiteral("G : 0.5")));
        QVERIFY(text.contains(QStringLiteral("B : 0.25")));
        QVERIFY(panel_->samplerFooterForTest(0).contains(QStringLiteral("scene")));
    }
    panel_->setSamplerModeForTest(0, QStringLiteral("Grayscale"));
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("K : 1.22605")));
}

void InfoPanelTest::samplerCellsSettings()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 2, 2) >= 0);
    QVERIFY(pictura::add_marker(*view_, 0, 12, 2) >= 0);
    QTemporaryDir dir;
    QVERIFY(window_->saveActiveAs(dir.filePath(QStringLiteral("settings.psd"))));
    QTRY_VERIFY_WITH_TIMEOUT(!view_->is_dirty(), 1000);
    panel_->refresh();
    const QString cursorBefore = panel_->colorBlockTextForTest(0);
    const int historyBefore = view_->history_count();
    panel_->setSamplerModeForTest(1, QStringLiteral("Grayscale"));
    panel_->setSamplerDepthForTest(1, 16);
    QVERIFY(panel_->samplerCellTextForTest(1).contains(QStringLiteral("K : ")));
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("R : 255")));
    QCOMPARE(view_->history_count(), historyBefore);
    QVERIFY(!view_->is_dirty());
    QCOMPARE(panel_->colorBlockTextForTest(0), cursorBefore);

    QVERIFY(pictura::remove_marker(*view_, 0, 0));
    panel_->refresh();
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("12, 2")));
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("K : ")));
    QCOMPARE(panel_->samplerFooterForTest(0), QStringLiteral("16-bit scaled"));

    openDocument(QStringLiteral("switched"));
    QVERIFY(pictura::add_marker(*view_, 0, 1, 1) >= 0);
    panel_->refresh();
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("R : 255")));
    QCOMPARE(panel_->samplerFooterForTest(0), QStringLiteral("8-bit"));
    const auto readout = pictura::sampler_readout(*view_, 0);
    QCOMPARE(int(readout.size()), 2);
    QCOMPARE(readout[0], 0);
    QCOMPARE(readout[1], 8);
}

void InfoPanelTest::samplerSettingsSurviveSave()
{
    openSamplerBands();
    QVERIFY(pictura::add_marker(*view_, 0, 2, 2) >= 0);
    panel_->refresh();
    panel_->setSamplerModeForTest(0, QStringLiteral("Lab"));
    panel_->setSamplerDepthForTest(0, 16);
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("samplers.psd"));
    QVERIFY(window_->saveActiveAs(path));
    window_->closeDocument(window_->activeDocumentIndex(), false);
    QVERIFY(window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    panel_->setView(view_);
    panel_->refresh();
    QCOMPARE(panel_->samplerCountForTest(), 1);
    QVERIFY(panel_->samplerCellTextForTest(0).contains(QStringLiteral("2, 2")));
    QVERIFY2(panel_->samplerCellTextForTest(0).contains(QStringLiteral("L : ")),
             qPrintable(panel_->samplerCellTextForTest(0)));
    QCOMPARE(panel_->samplerFooterForTest(0), QStringLiteral("16-bit scaled"));
}

PICTURA_QT_TEST_MAIN(InfoPanelTest)
#include "tst_info_panel.moc"
