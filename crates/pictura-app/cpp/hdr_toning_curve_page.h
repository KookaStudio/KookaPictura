#pragma once

#include <QtCore/QPointF>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtWidgets/QWidget>

#include <vector>

class QCheckBox;
class QDoubleSpinBox;

namespace pictura {

class CurveWidget;

// The Local Adaptation Toning Curve: the curve over a luminance histogram,
// Input/Output percentages of the selected point, a per-point Corner, and
// Reset. Shared by HDR Toning, HDR Conversion, and Merge to HDR Pro; child
// object names are `<prefix>ToneCurve`, `<prefix>CurveInput`,
// `<prefix>CurveOutput`, `<prefix>CurveCorner`, and `<prefix>CurveReset`.
class HdrToningCurvePage : public QWidget {
    Q_OBJECT

public:
    explicit HdrToningCurvePage(const QString& prefix, QWidget* parent = nullptr);

    CurveWidget* curve() const { return curve_; }

    // An `hdr_toning_histogram` result: min EV, max EV, then 256 bins. Draws
    // the bins and one red tick per EV; anything shorter clears both.
    void setHistogram(const std::vector<double>& histogram);

    // The curve's 256 samples, or empty while it is the identity.
    std::vector<double> samples() const;
    QVector<QPointF> points() const;
    QVector<bool> corners() const;

    // Load a curve, or the identity, without emitting `edited`.
    void setCurve(const QVector<QPointF>& points, const QVector<bool>& corners);
    void reset();

signals:
    void edited();
    void resetClicked();

private:
    void showSelectedPoint();

    CurveWidget* curve_ = nullptr;
    QDoubleSpinBox* input_ = nullptr;
    QDoubleSpinBox* output_ = nullptr;
    QCheckBox* corner_ = nullptr;
};

} // namespace pictura
