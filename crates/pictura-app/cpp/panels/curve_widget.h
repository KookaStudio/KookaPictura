#pragma once

#include <QtCore/QMargins>
#include <QtCore/QPointF>
#include <QtCore/QPair>
#include <QtCore/QRectF>
#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtWidgets/QWidget>

#include <array>
#include <cstdint>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

namespace pictura {

// The Curves editor on a dark face: a histogram, a 4x4 grid, a baseline
// diagonal, and the monotone cubic-spline curve through its control points.
// Clicking adds a point (up to the `curv` block's 14) and selects it; dragging
// moves it, merging it into any non-endpoint point it is dropped over; dragging a
// non-endpoint off the face, Ctrl-clicking it, or Delete removes it. Optional ramps down the left and along the bottom show the
// output and input tones. An interior point may be a corner: the spline runs
// separately on each side of it, so the curve is angular there. Each change
// emits `curveChanged`.
class CurveWidget : public QWidget {
    Q_OBJECT

public:
    static constexpr int kMaxPoints = 14;

    explicit CurveWidget(QWidget* parent = nullptr);

    void useRawStyle(bool showPoints = true)
    {
        rawStyle_ = true;
        showPoints_ = showPoints;
        update();
    }
    void setBins(const std::array<int, 256>& bins);
    void setShowHistogram(bool v)
    {
        showHisto_ = v;
        update();
    }
    void setShowBaseline(bool v)
    {
        showBaseline_ = v;
        update();
    }
    void setShowRamps(bool v)
    {
        showRamps_ = v;
        update();
    }
    // Draw and LUT the points as straight segments instead of the spline. The
    // contour editor uses this so its curve matches the engine's piecewise
    // linear lookup table.
    void setLinearInterpolation(bool linear);

    void resetCurve();
    void setPoints(const QVector<QPointF>& pts);
    // `corners` runs parallel to `pts`; endpoint flags are ignored.
    void setPoints(const QVector<QPointF>& pts, const QVector<bool>& corners);
    QVector<QPointF> points() const { return points_; }
    QVector<bool> corners() const { return corners_; }
    bool isCorner(int index) const { return index >= 0 && index < corners_.size() && corners_[index]; }
    // Mark the selected interior point as a corner, or smooth it again.
    void setSelectedCorner(bool corner);
    // Red ticks dividing the bottom edge into `intervals` equal steps (one
    // per EV on the HDR Toning curve); 0 draws none.
    void setEvTicks(int intervals);
    int evTicks() const { return evTicks_; }
    // As the `curv` block stores them: whole levels, strictly increasing
    // inputs, `"x,y x,y …"`.
    QString pointsText() const;
    // Load `"x,y x,y …"` without emitting `curveChanged`.
    void setPointsText(const QString& text);

    // The selected point's index, or -1.
    int selected() const { return selected_; }
    // Move the selected point to (`input`, `output`) in 0..255, its input
    // kept strictly between its neighbours'. Endpoint input movement is opt-in.
    void moveSelected(int input, int output);
    void selectFirstPoint();

    void buildLut(uint8_t lut[256]) const;
    const float (&normalizedSamples() const)[256] { return curve_; }

    void enableCurvesControls() { secondaryControls_ = true; }
    void setGraphOptions(bool detailed, bool guides, bool reversed);
    void setOverlays(const QVector<QPair<QColor, QString>>& overlays);
    bool hasDenseCurve() const { return points_.size() == 256; }
    bool setPencilEnabled(bool enabled);
    void smoothPencil();
    void setEndpoint(bool white, int input, bool resetOutput = true);
    bool selectTone(int input);
    int outputAt(int input) const;

    void useSquareLayout();
    // Fill the whole widget, so the plot may be wider than it is tall.
    void useStretchLayout() { stretch_ = true; }
    QMargins plotInsets() const;
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;

signals:
    void curveChanged();
    void selectionChanged();
    void gestureStarted();
    void gestureEnded();
    void gridToggled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void interpolate();
    void select(int index);
    void removeAt(int index);
    // Removes the dragged point's non-endpoint neighbours whose squares the
    // cursor overlaps, repeatedly; true when any went.
    bool absorbUnder(QPointF cursor);
    void drawPencilTo(QPointF position);
    // The square the curve is drawn in, right of / above the ramps; under
    // `useStretchLayout` the whole rectangle there instead.
    QRectF plot() const;
    QPointF toWidget(QPointF p) const;
    QPointF fromWidget(QPointF p) const;

    QVector<QPointF> points_;
    QVector<bool> corners_;
    float curve_[256]{};
    int dragging_ = -1;
    int selected_ = -1;
    std::array<int, 256> histo_{};
    bool rawStyle_ = false;
    bool showPoints_ = true;
    bool showHisto_ = true;
    bool showBaseline_ = true;
    bool showRamps_ = false;
    bool linear_ = false;
    bool secondaryControls_ = false;
    bool detailedGrid_ = false;
    bool guides_ = false;
    bool reversed_ = false;
    bool pencil_ = false;
    bool stretch_ = false;
    bool gesture_ = false;
    int pencilLast_ = -1;
    int evTicks_ = 0;
    QVector<QPair<QColor, QVector<float>>> overlays_;
};

} // namespace pictura
