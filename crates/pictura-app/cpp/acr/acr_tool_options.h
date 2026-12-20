#pragma once

// The Camera Raw toolbar's contextual options strip: the local adjustment
// amounts for Brush/Graduated/Radial, the size/feather settings for Brush and
// Spot Removal, and Pupil Size/Darken for Red Eye.

#include "acr_tool.h"
#include "acr_tool_state.h"

#include <QtWidgets/QWidget>

class QDoubleSpinBox;
class QLabel;

namespace pictura {

class AcrToolOptions : public QWidget {
    Q_OBJECT

public:
    explicit AcrToolOptions(QWidget* parent = nullptr);

    void setActiveTool(AcrTool tool);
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

private:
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
