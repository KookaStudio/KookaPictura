#pragma once

#include <QtCore/QPointF>
#include <QtGui/QImage>

namespace pictura {

/// A CPU-warped live projective preview: the warped image, its local
/// destination origin (relative to the moving layer's document origin), and
/// its pixels per document pixel; it covers `image.size() / scale`.
struct WarpedTransformPreview {
    QImage image;
    QPointF origin;
    double scale = 1.0;
    // The target quad crosses itself: an empty image means nothing is visible,
    // not a reason to fall back to Qt's projective draw (which fills outside).
    bool crossed = false;
};

} // namespace pictura
