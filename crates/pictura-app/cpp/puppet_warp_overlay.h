#pragma once

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtGui/QPolygon>

#include <optional>

namespace pictura {

inline constexpr qreal kPuppetWarpRingRadius = 21.0;

struct PuppetWarpPinVisual {
    QPointF position;
    bool selected = false;
    bool active = false;
};

struct PuppetWarpOverlay {
    QList<QPolygonF> mesh;
    QList<PuppetWarpPinVisual> pins;
    std::optional<QPointF> ring;
};

} // namespace pictura
