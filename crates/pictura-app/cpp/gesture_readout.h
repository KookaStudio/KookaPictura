#pragma once

#include <QtCore/QPointF>
#include <QtCore/QSizeF>

namespace pictura {

// The geometry of the drag in progress, in document pixels, for the Info
// panel's gesture readouts (PAN-013 readout grid). A tool publishes it through
// `ToolServices::setGestureReadout`; the controller clears it when the drag
// ends.
struct GestureReadout {
    enum class Kind {
        None,
        // A marquee: `size` is its W/H.
        Box,
        // A crop box: `size` is its W/H, `angle` its rotation in degrees.
        Crop,
        // A line-like drag: from `start` by `delta`.
        Line,
        // A Free Transform handle drag; the values are read from the session.
        Transform
    };

    Kind kind = Kind::None;
    QPointF start;
    QPointF delta;
    QSizeF size;
    double angle = 0.0;

    static GestureReadout box(const QSizeF& size) { return {Kind::Box, {}, {}, size, 0.0}; }
    static GestureReadout crop(const QSizeF& size, double degrees)
    {
        return {Kind::Crop, {}, {}, size, degrees};
    }
    static GestureReadout line(const QPointF& start, const QPointF& end)
    {
        return {Kind::Line, start, end - start, {}, 0.0};
    }
    static GestureReadout transform() { return {Kind::Transform, {}, {}, {}, 0.0}; }

    bool operator==(const GestureReadout& other) const
    {
        return kind == other.kind && start == other.start && delta == other.delta
            && size == other.size && angle == other.angle;
    }
    bool operator!=(const GestureReadout& other) const { return !(*this == other); }
};

} // namespace pictura
