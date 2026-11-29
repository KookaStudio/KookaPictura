#pragma once

#include <QtCore/QPoint>
#include <QtCore/QPointF>
#include <QtGui/QImage>

namespace pictura {

struct CloneOverlay {
    QImage source;
    QPoint origin;
    int sourceStep = 1;
    QPointF sourceAnchor;
    QPointF destinationAnchor;
    QPointF pointer;
    double scaleX = 1.0;
    double scaleY = 1.0;
    double angle = 0.0;
    double brushSize = 1.0;
    double brushRoundness = 1.0;
    double brushAngle = 0.0;
    int opacity = 100;
    int mode = 0;
    bool clipped = false;
};

} // namespace pictura
