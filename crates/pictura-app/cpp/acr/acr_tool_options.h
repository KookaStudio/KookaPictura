#pragma once

// The Camera Raw toolbar's contextual options strip: the local adjustment
// amounts for Brush/Graduated/Radial, the size/feather settings for Brush and
// Spot Removal, and Pupil Size/Darken for Red Eye.

#include "acr_tool.h"
#include "acr_tool_state.h"

#include <QtWidgets/QWidget>

class QDoubleSpinBox;
class QLabel;
class QComboBox;
class QCheckBox;
class QTabWidget;

namespace pictura
{

class AcrToolOptions : public QWidget
{
    Q_OBJECT

public:
    explicit AcrToolOptions(QWidget* parent = nullptr);

    void setDepthAvailable(bool available);
    void setActiveTool(AcrTool tool);
    void load(const AcrRawLocal& local);
    void load(const AcrRawSpot& spot);
    void load(const AcrRawRedEye& eye);
    void store(AcrRawLocal& local) const;
    void store(AcrRawSpot& spot) const;
    void store(AcrRawRedEye& eye) const;
    void sampleColor(QColor color);
    void stepSize(int direction);
    bool refining() const;
    bool erasing() const;
    bool pressureEnabled() const;
    void toggleAutoMask();
    void toggleOverlay();
    void toggleMask();
    void setSelected(bool active);
    double exposure() const;
    double contrast() const;
    double highlights() const;
    double shadows() const;
    double saturation() const;
    double temperature() const;
    double tint() const;
    double clarity() const;
    double size() const;
    double feather() const;
    double pupil() const;
    double darken() const;

    AcrRawLocalEffects localEffects() const;
    QDoubleSpinBox* spinForTest(const QString& name) const;

signals:
    void optionsChanged();
    void newRequested();
    void deleteRequested();
    void clearRequested();
    void overlayChanged(bool enabled);
    void maskChanged(bool enabled);
    void visualizeChanged(bool enabled);
    void sampleRequested();

private:
    struct BrushProfile {
        double size = 0.03, feather = 0.5, flow = 100, density = 100;
        bool autoMask = false;
    };
    BrushProfile profiles_[4];
    int profile_ = 0;
    QCheckBox* pressure_;
    QTabWidget* pages_;
    QWidget* detailRow_;
    QWidget* rangeRow_;
    QWidget* spotRow_;
    QComboBox* mode_;
    QComboBox* range_;
    QCheckBox *autoMask_, *invert_, *clone_, *pet_, *catchlight_, *overlay_, *mask_;
    QColor color_ = Qt::black;
    QColor wash_ = Qt::black;
    QWidget* localRow_ = nullptr;
    QWidget* brushRow_ = nullptr;
    QWidget* eyeRow_ = nullptr;
    QDoubleSpinBox* exposure_ = nullptr;
    QDoubleSpinBox* contrast_ = nullptr;
    QDoubleSpinBox* highlights_ = nullptr;
    QDoubleSpinBox* shadows_ = nullptr;
    QDoubleSpinBox* saturation_ = nullptr;
    QDoubleSpinBox* temperature_ = nullptr;
    QDoubleSpinBox* tint_ = nullptr;
    QDoubleSpinBox* clarity_ = nullptr;
    QDoubleSpinBox* size_ = nullptr;
    QDoubleSpinBox* feather_ = nullptr;
    QDoubleSpinBox* pupil_ = nullptr;
    QDoubleSpinBox* darken_ = nullptr;
};

} // namespace pictura
