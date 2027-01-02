#pragma once

#include "panel_content.h"

#include <QtCore/QList>
#include <QtCore/QMetaObject>
#include <QtCore/QPointF>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtGui/QImage>

#include <array>

#include "gesture_readout.h"

class QEvent;
class QGridLayout;
class QLabel;
class QMenu;
class QResizeEvent;
class QTimer;
class QToolButton;
class QVBoxLayout;

namespace pictura {

class PictureView;

class InfoPanel : public PanelContent {
    Q_OBJECT

public:
    explicit InfoPanel(QWidget* parent = nullptr);
    ~InfoPanel() override;

    void setView(PictureView* view) override;
    // `image` holds straight alpha: premultiplying loses the color of faint pixels.
    void setColorPreview(const QImage& image, const QRect& area)
    {
        colorPreview_ = image;
        previewArea_ = area;
        refresh(false);
        refreshSamplers();
    }
    void setCursorPosition(const QPointF& imagePos);
    // The Eyedropper's Sample Size: every colour readout averages N×N pixels.
    void setSampleSize(int size);
    void setZoom(double zoom);
    void setRulerCoordinates(const QPointF& origin, int unit);
    // The Ruler tool's mode: the panel shows A/L and points W/H at the ruler.
    void setRulerMode(bool on);
    bool rulerMode() const { return rulerMode_; }
    // The drag in progress's geometry; Kind::None returns to the idle readouts.
    void setGestureReadout(const GestureReadout& readout);
    // The active tool and its keyboard hints, shown as their own readout row.
    void setToolInfo(const QString& name, const QStringList& hints);
    using PanelContent::refresh;
    void updatePanelMenu(QMenu* menu);

    QString samplerTextForTest() const;
    int samplerCountForTest() const;
    int samplerColumnsForTest() const;
    bool samplerCellFitsForTest(int index) const;
    QString samplerCellTextForTest(int index) const;
    QString samplerFooterForTest(int index) const;
    QStringList samplerMenuForTest(int index) const;
    void setSamplerModeForTest(int index, const QString& mode);
    void setSamplerDepthForTest(int index, int bits);
    void refreshSamplers();
    QString colorBlockTextForTest(int index = 0) const;
    QString colorFooterForTest(int index = 0) const;
    QString colorModeForTest(int index = 0) const;
    QStringList colorMenuTextsForTest(int index = 0) const;
    QString positionTextForTest() const;
    QString sizeTextForTest() const;
    // The measure block (Ruler or gesture) in place of the top-right colour
    // block; rulerTextForTest reads its values.
    QString rulerTextForTest() const;
    bool measureShownForTest() const { return measureShown_; }
    QStringList sizeKeysForTest() const { return size_->keyNames; }
    QString docTextForTest() const;
    QString documentDetailsForTest() const;
    QString layerDetailsForTest() const;
    QString layerPixelForTest() const;
    QString toolTextForTest() const;
    bool sizeBlockHasMenuForTest() const;
    void setColorModeForTest(int index, const QString& mode);
    void setMeasurementUnitForTest(int index, const QString& unit);
    void setBitDepthForTest(int index, int bits);

private:
    void refreshContent() override;
    enum class ColorReadout {
        ActualColor,
        ProofColor,
        Grayscale,
        Rgb,
        Hsb,
        Cmyk,
        Lab,
        TotalInk,
        Opacity
    };
    enum class MeasureUnit { Pixels, Inches, Centimeters, Millimeters, Points, Picas, Percent };
    enum class MenuKind { None, Color, Sampler, Unit };

    struct Readout {
        QWidget* widget = nullptr;
        QToolButton* button = nullptr;
        QGridLayout* keysHost = nullptr;
        QVBoxLayout* valuesHost = nullptr;
        QStringList keyNames;
        QList<QLabel*> values;
        QLabel* footer = nullptr;
        QLabel* position = nullptr;
        ColorReadout colorMode = ColorReadout::ActualColor;
        MeasureUnit unit = MeasureUnit::Pixels;
        int bits = 8;
    };

    Readout* addReadout(QGridLayout* grid, int row, int column, const QStringList& keys,
                        const QString& iconId, const QString& footer, MenuKind menu);
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void layoutSamplers();
    void rebuildRows(Readout* readout, const QStringList& keys);
    void setValues(Readout* readout, const QStringList& values);
    void applyColorMode(Readout* readout, ColorReadout mode);
    static QStringList colorKeys(ColorReadout mode);
    // The sampler slot `readout` shows, or -1 for a cursor block.
    int samplerIndex(const Readout* readout) const;
    // Save a sampler slot's mode and depth on its document sampler.
    void storeSamplerReadout(const Readout* readout);
    static const ColorReadout kSamplerSpaces[7];
    void applyUnit(Readout* readout, MeasureUnit unit);
    void setBitDepth(Readout* readout, int bits);
    // One sample's values, read once for every block that shows it: the picture
    // as shown, or the pictures before and after a live adjustment.
    struct ColorSample {
        QVector<QColor> colors;
        QVector<std::array<double, 3>> scenes;
    };
    QColor previewColor(int x, int y) const;
    // Show the sample centred on (x, y) in `readout`; true when it read native 32-bit
    // scene values.
    bool showColor(Readout* readout, int x, int y, ColorSample& sample);
    QStringList colorValues(const Readout* readout, const QColor& color) const;
    // Refresh the colours as the bound view's live adjustment changes: its
    // region previews do not refresh the panels.
    void followAdjustments();
    void refresh(bool full);
    void refreshDocumentRows(int width, int height);
    void updateDocumentDetails();
    void refreshLayerPixel(int x, int y, bool inside);
    // Show the measure block or the colour block in the top-right cell and
    // key the size block, rebuilding rows only when the keys change.
    void updateMeasureBlocks();
    QStringList measureKeys() const;
    void refreshGesture(int width, int height);
    QString formatAngle(double degrees) const;
    void refreshToolLabel();
    QString blockText(const Readout* readout) const;
    QString colorModeName(ColorReadout mode) const;
    QString formatChannel(int value, int bits) const;
    QString formatMeasure(double value, MeasureUnit unit, double percentBase) const;

    QImage colorPreview_;
    QRect previewArea_;
    PictureView* view_ = nullptr;
    QTimer* adjustmentTimer_ = nullptr;
    QList<QMetaObject::Connection> adjustmentLinks_;
    bool adjustmentShown_ = false;
    QPointF cursor_;
    int sampleSize_ = 1;
    QPointF rulerOrigin_;
    int rulerUnit_ = -1;
    bool rulerMode_ = false;
    QGridLayout* grid_ = nullptr;
    Readout* topLeft_ = nullptr;
    Readout* topRight_ = nullptr;
    Readout* measure_ = nullptr;
    bool measureShown_ = false;
    GestureReadout gesture_;
    Readout* position_ = nullptr;
    Readout* size_ = nullptr;
    QWidget* contentWidget_ = nullptr;
    QLabel* docLabel_ = nullptr;
    QLabel* docDetailsLabel_ = nullptr;
    QStringList docDetailLines_;
    double zoom_ = 1.0;
    QLabel* layerInfoLabel_ = nullptr;
    QLabel* layerPixelLabel_ = nullptr;
    QLabel* scaleLabel_ = nullptr;
    bool showScale_ = false;
    QGridLayout* samplerGrid_ = nullptr;
    Readout* samplers_[4] = {};
    int samplerCount_ = 0;
    int samplerColumns_ = 2;
    QLabel* toolLabel_ = nullptr;
    QString toolName_;
    QStringList toolHints_;
};

} // namespace pictura
