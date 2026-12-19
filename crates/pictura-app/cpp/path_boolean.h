#pragma once

// Flat anchor/handle outline <-> QPainterPath helpers shared by the shape
// tools' path operations and the Pen's shape-mode path operations.

#include "api/layers_bridge.h"

#include <QtCore/QPointF>
#include <QtCore/QVector>
#include <QtGui/QPainterPath>

#include <cmath>
#include <limits>

namespace pictura {

inline QPainterPath pathFromOutlineCoords(const ::rust::Vec<double>& coords)
{
    QPainterPath path;
    const int length = int(coords.size());
    for (int a = 0; a < length;) {
        const bool marker = std::isnan(coords[a]);
        const bool closed = !marker || coords[a + 1] != 0.0;
        if (marker) {
            a += 6;
        }
        int end = a;
        while (end < length && !std::isnan(coords[end])) {
            end += 6;
        }
        if (end - a >= 12) {
            path.moveTo(coords[a], coords[a + 1]);
            for (int i = a; i + 6 < end || (closed && i < end); i += 6) {
                const int j = i + 6 < end ? i + 6 : a;
                path.cubicTo(QPointF(coords[i + 4], coords[i + 5]),
                             QPointF(coords[j + 2], coords[j + 3]),
                             QPointF(coords[j], coords[j + 1]));
            }
            if (closed) {
                path.closeSubpath();
            }
        }
        a = end;
    }
    return path;
}

inline ::rust::Vec<double> encodeOutlinePath(const QPainterPath& path)
{
    ::rust::Vec<double> out;
    int index = 0;
    while (index < path.elementCount()) {
        if (path.elementAt(index).type != QPainterPath::MoveToElement) {
            ++index;
            continue;
        }
        struct Point {
            QPointF anchor;
            QPointF in;
            QPointF out;
            bool hasIn = false;
            bool hasOut = false;
        };
        QVector<Point> points;
        const auto start = path.elementAt(index);
        points.push_back(Point{QPointF(start.x, start.y), {}, {}, false, false});
        ++index;
        while (index < path.elementCount()
               && path.elementAt(index).type != QPainterPath::MoveToElement) {
            const auto element = path.elementAt(index);
            if (element.type == QPainterPath::CurveToElement) {
                if (index + 2 >= path.elementCount()) {
                    break;
                }
                const auto control2 = path.elementAt(index + 1);
                const auto end = path.elementAt(index + 2);
                points.last().out = QPointF(element.x, element.y);
                points.last().hasOut = true;
                points.push_back(Point{QPointF(end.x, end.y),
                                       QPointF(control2.x, control2.y), {}, true, false});
                index += 3;
                continue;
            }
            if (element.type == QPainterPath::LineToElement) {
                points.push_back(Point{QPointF(element.x, element.y), {}, {}, false, false});
            }
            ++index;
        }
        const bool closed = points.size() > 2 && points.first().anchor == points.last().anchor;
        if (closed) {
            points.pop_back();
        }
        out.push_back(std::numeric_limits<double>::quiet_NaN());
        out.push_back(closed ? 1.0 : 0.0);
        out.push_back(0.0);
        out.push_back(0.0);
        out.push_back(0.0);
        out.push_back(0.0);
        for (const Point& point : points) {
            out.push_back(point.anchor.x());
            out.push_back(point.anchor.y());
            out.push_back(point.hasIn ? point.in.x() : point.anchor.x());
            out.push_back(point.hasIn ? point.in.y() : point.anchor.y());
            out.push_back(point.hasOut ? point.out.x() : point.anchor.x());
            out.push_back(point.hasOut ? point.out.y() : point.anchor.y());
        }
    }
    return out;
}

} // namespace pictura
