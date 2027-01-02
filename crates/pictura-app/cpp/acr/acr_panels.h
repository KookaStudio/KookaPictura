#pragma once

// The eleven ACR panels. One `.cpp` per tab or shared module; each exposes the controls the
// reference screenshots list and writes them into the shared `AcrSettings`.

#include "acr_controls.h"

#include <optional>

#include <QtCore/QLineF>
#include <QtCore/QVariant>
#include <QtGui/QImage>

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

    void setSourceImage(const QImage& image)
    {
        source_ = image.isNull() ? QImage() : image.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    void setAsShot(AcrAsShot shot, bool rendered = false);
    bool importProfile(const QString& path);
    void reloadFromSettings() override;

private:
    void resetBasic();
    void autoTone();
    void applyBalance();
    void browseProfiles();
    QImage source_;
    bool rendered_ = false;
    QList<AcrEnumItem> lighting_;
    AcrCombo* balance_ = nullptr;
    AcrCombo* profile_ = nullptr;

    std::optional<AcrAsShot> asShot_;
};

class AcrToneCurvePanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrToneCurvePanel(AcrSettings* settings, QWidget* parent = nullptr);

    // Both graphs use the same preview histogram.
    void setPreviewBins(const QVector<quint32>& bins);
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
    void reloadFromSettings() override;

private:
    void syncEnabled();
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
    QString previewText() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QByteArray inspecting_;
};

class AcrLensPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrLensPanel(AcrSettings* settings, QWidget* parent = nullptr, bool raw = false);
    void setCameraInfo(QString camera, QString lens, bool rendered = false);
    void sampleFringe(const QColor& color);
    bool importProfile(const QString& path);
    void reloadFromSettings() override;

signals:
    void fringeSampleRequested();
    void profileChanged();

private:
    QWidget* optics_ = nullptr;
    QLabel* profileLabel_ = nullptr;
    QString camera_;
    QString lens_;
    void syncProfile();
    void selectProfile(const QVariantMap& profile);
    void browseProfiles();
    AcrSlider* vignette_ = nullptr;
    AcrSlider* midpoint_ = nullptr;
};

class AcrTransformPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrTransformPanel(AcrSettings* settings, QWidget* parent = nullptr);

    void reloadFromSettings() override;
    void setSourceImage(const QImage& image)
    {
        source_ = image.isNull() ? QImage() : image.scaled(320, 320, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    void reanalyze();
    void setGuides(const QList<QLineF>& guides);
signals:
    void guideRequested();

private:
    void solve(int mode, const QList<QLineF>& guides);
    QImage source_;
};

class AcrEffectsPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrEffectsPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;

private:
    void syncEnabled();
};

class AcrCalibrationPanel : public AcrPanel {
    Q_OBJECT

public:
    explicit AcrCalibrationPanel(AcrSettings* settings, QWidget* parent = nullptr);
    void reloadFromSettings() override;
};

} // namespace pictura
