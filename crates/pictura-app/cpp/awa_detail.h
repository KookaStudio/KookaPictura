#pragma once

// CS6's Adaptive Wide Angle Detail pane: the corrected picture at 100%
// around the pointer, with the constraints over it in their state colours
// when Show Constraints is on.

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtGui/QBrush>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainterPath>
#include <QtWidgets/QWidget>

namespace pictura {

// The light checkerboard the workspace shows transparency on.
const QBrush& awaCheckerBrush();

// One constraint as the Detail view draws it: its traced path in display
// coordinates and its state colour.
struct AwaOverlayPath {
    QPainterPath path;
    QColor color;
};

class AwaDetail : public QWidget {
    Q_OBJECT

public:
    explicit AwaDetail(QWidget* parent = nullptr);

    // Render the picture around display point `display`, then draw
    // `overlay` (display coordinates) over it.
    void showAt(const QPointF& display, bool preview,
                const QList<AwaOverlayPath>& overlay = {});
    const QImage& image() const { return image_; }
    void deactivate() { active_ = false; }

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    bool active_ = true;
    QImage image_;
    QPointF requestedOrigin_;
    double requestedDpr_ = 1.0;
    QList<AwaOverlayPath> requestedOverlay_;
};

} // namespace pictura
