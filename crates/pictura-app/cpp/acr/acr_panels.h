#pragma once

// The eleven ACR panels. One `.cpp` per tab or shared module; each exposes the controls the
// reference screenshots list and writes them into the shared `AcrSettings`.

#include "acr_controls.h"

#include <optional>

class QImage;

namespace pictura {

class AcrParamCurveGraph;

// A camera raw source's as-shot white balance: with one, the Basic panel's
// Temperature is absolute kelvin and Tint runs ±150 (#400).
struct AcrAsShot {
    int temperature = 0;
    int tint = 0;
};

class AcrBasicPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrBasicPanel(AcrSettings* settings, QWidget* parent = nullptr,
                           std::optional<AcrAsShot> asShot = std::nullopt);

private:
    void resetBasic();

    std::optional<AcrAsShot> asShot_;
};

class AcrToneCurvePanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrToneCurvePanel(AcrSettings* settings, QWidget* parent = nullptr);

    // Both graphs use the same preview histogram.
    void setPreviewImage(const QImage& image);
    void reloadFromSettings() override;

private:
    void reloadCurve();
    void syncFields();

    AcrParamCurveGraph* graph_ = nullptr;
    class CurveWidget* editor_ = nullptr;
    QComboBox* channel_ = nullptr;
    QComboBox* curve_ = nullptr;
    AcrValueField* input_ = nullptr;
    AcrValueField* output_ = nullptr;
};

class AcrDetailPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrDetailPanel(AcrSettings* settings, QWidget* parent = nullptr);
};

class AcrHslPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrHslPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;

private:
    QWidget* gray_ = nullptr;
};

class AcrSplitToningPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrSplitToningPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;
};

class AcrLensPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrLensPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;

private:
    AcrSlider* vignette_ = nullptr;
    AcrSlider* midpoint_ = nullptr;
};

class AcrTransformPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrTransformPanel(AcrSettings* settings, QWidget* parent = nullptr);

    void reloadFromSettings() override;
};

class AcrEffectsPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrEffectsPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;
};

class AcrCalibrationPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrCalibrationPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;
};

} // namespace pictura
