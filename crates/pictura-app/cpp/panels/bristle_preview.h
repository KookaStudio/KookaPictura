#pragma once

#include "api/paint_bridge.h"

#include <QtCore/QPointF>
#include <QtWidgets/QWidget>

#include <optional>

namespace pictura {

// The Brush panel's bristle head, seen from the side. Drag or the arrow keys
// turn it, and a double-click or Home restores the opening view. The engine
// supplies the turned strands (`bristle_preview`), so it needs no GPU.
// ponytail: it follows the settings and the Brush Pose overrides, not the
// live pen; CS6's preview also moves with the stylus while painting.
class BristlePreview : public QWidget {
    Q_OBJECT

public:
    explicit BristlePreview(QWidget* parent = nullptr);

    void setTip(const PaintTip& tip);
    // Degrees around the handle, in [0, 360), and toward the viewer, ±90.
    double yaw() const { return yaw_; }
    double pitch() const { return pitch_; }
    void setView(double yaw, double pitch);

    QSize sizeHint() const override;

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;

private:
    std::optional<PaintTip> tip_;
    double yaw_;
    double pitch_;
    QPointF last_;
    bool dragging_ = false;
};

} // namespace pictura
