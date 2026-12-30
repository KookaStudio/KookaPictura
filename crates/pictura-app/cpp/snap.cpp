#include "snap.h"

#include "image_view.h"

#include "api/view_bridge.h"

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

constexpr double kEpsilon = 1e-6;

SnapAxis nearest(const QList<SnapLine>& lines, double gridStep, double tolerance,
                 std::initializer_list<double> values)
{
    SnapAxis best;
    double bestDistance = 0.0;
    const auto consider = [&](double value, const SnapLine& line) {
        const double delta = line.position - value;
        const double distance = std::abs(delta);
        if (distance > tolerance + kEpsilon) {
            return;
        }
        const bool closer = distance < bestDistance - kEpsilon;
        const bool tieWins = std::abs(distance - bestDistance) <= kEpsilon
            && int(line.kind) < int(best.line.kind);
        if (!best.found || closer || tieWins) {
            best = SnapAxis{true, delta, line};
            bestDistance = distance;
        }
    };
    for (const double value : values) {
        for (const SnapLine& line : lines) {
            consider(value, line);
        }
        if (gridStep > 0.0) {
            consider(value, SnapLine{std::round(value / gridStep) * gridStep, SnapKind::Grid});
        }
    }
    return best;
}

void addEdges(SnapTargets& out, const QRectF& rect, SnapKind kind)
{
    out.xs.append({rect.left(), kind});
    out.xs.append({rect.right(), kind});
    out.ys.append({rect.top(), kind});
    out.ys.append({rect.bottom(), kind});
}

bool sameRect(const QRectF& a, const QRectF& b)
{
    return std::abs(a.left() - b.left()) < 0.5 && std::abs(a.top() - b.top()) < 0.5
        && std::abs(a.right() - b.right()) < 0.5 && std::abs(a.bottom() - b.bottom()) < 0.5;
}

} // namespace

SnapAxis SnapTargets::axisX(std::initializer_list<double> values) const
{
    return nearest(xs, gridX, toleranceX, values);
}

SnapAxis SnapTargets::axisY(std::initializer_list<double> values) const
{
    return nearest(ys, gridY, toleranceY, values);
}

QPointF SnapTargets::snapPoint(const QPointF& p, bool pixelGrid) const
{
    const SnapAxis x = axisX({p.x()});
    const SnapAxis y = axisY({p.y()});
    const auto land = [pixelGrid](const SnapAxis& axis, double value) {
        return pixelGrid && !axis.found ? std::round(value) : value + axis.delta;
    };
    return {land(x, p.x()), land(y, p.y())};
}

QPointF SnapTargets::snapOffset(const QRectF& start, const QPointF& delta, bool pixelGrid) const
{
    const QRectF moved = start.translated(delta);
    const SnapAxis x = axisX({moved.left(), moved.right()});
    const SnapAxis y = axisY({moved.top(), moved.bottom()});
    const bool point = start.width() == 0.0 && start.height() == 0.0;
    const auto land = [pixelGrid, point](const SnapAxis& axis, double from, double by) {
        if (axis.found || !pixelGrid) {
            return by + axis.delta;
        }
        return point ? std::round(from + by) - from : std::round(by);
    };
    return {land(x, start.left(), delta.x()), land(y, start.top(), delta.y())};
}

QRectF SnapTargets::snapBox(const QRectF& box, BoxGrip grip) const
{
    if (grip == BoxGrip::None) {
        return box;
    }
    if (grip == BoxGrip::Move) {
        return box.translated(snapOffset(box, QPointF()));
    }
    QRectF out = box;
    const bool left = grip == BoxGrip::TopLeft || grip == BoxGrip::Left || grip == BoxGrip::BottomLeft;
    const bool right =
        grip == BoxGrip::TopRight || grip == BoxGrip::Right || grip == BoxGrip::BottomRight;
    const bool top = grip == BoxGrip::TopLeft || grip == BoxGrip::Top || grip == BoxGrip::TopRight;
    const bool bottom =
        grip == BoxGrip::BottomLeft || grip == BoxGrip::Bottom || grip == BoxGrip::BottomRight;
    if (left) out.setLeft(box.left() + axisX({box.left()}).delta);
    if (right) out.setRight(box.right() + axisX({box.right()}).delta);
    if (top) out.setTop(box.top() + axisY({box.top()}).delta);
    if (bottom) out.setBottom(box.bottom() + axisY({box.bottom()}).delta);
    return out;
}

QList<SmartGuideLine> SnapTargets::linesAt(const QPointF& p) const
{
    QList<SmartGuideLine> lines;
    if (const SnapAxis x = axisX({p.x()}); x.found && std::abs(x.delta) < kEpsilon) {
        lines.append({true, x.line.position});
    }
    if (const SnapAxis y = axisY({p.y()}); y.found && std::abs(y.delta) < kEpsilon) {
        lines.append({false, y.line.position});
    }
    return lines;
}

SnapTargets collectSnapTargets(const SnapSettings& settings, const ImageView& canvas,
                               PictureView* view, const SnapQuery& query)
{
    SnapTargets out;
    const double zoomY = canvas.zoom() > kEpsilon ? canvas.zoom() : 1.0;
    const double zoomX = canvas.horizontalZoom() > kEpsilon ? canvas.horizontalZoom() : zoomY;
    out.toleranceX = kSnapDistancePx / zoomX;
    out.toleranceY = kSnapDistancePx / zoomY;
    if (!settings.enabled) {
        return out;
    }
    // ponytail: a target attracts only while it is shown; CS6 does not say
    // whether a hidden grid or hidden guides still snap.
    if (settings.guides && query.guides && canvas.guidesVisible_) {
        for (const ImageView::GuideLine& guide : canvas.guides_) {
            (guide.vertical ? out.xs : out.ys).append({guide.position, SnapKind::Guide});
        }
    }
    if (settings.grid && canvas.gridVisible_ && canvas.gridEveryX_ > 0.0
        && canvas.gridEveryY_ > 0.0) {
        const int subdivisions = std::max(1, canvas.gridSubdivisions_);
        out.gridX = canvas.gridEveryX_ / subdivisions;
        out.gridY = canvas.gridEveryY_ / subdivisions;
    }
    if (settings.slices && canvas.slicesVisible_) {
        for (const ImageView::SliceOverlay& slice : canvas.sliceOverlay_) {
            // Auto slices only fill the gaps around the user slices, so their
            // edges would hold an edited slice to where it started.
            if (slice.user
                && (query.excludeSlice.isEmpty() || !sameRect(slice.rect, query.excludeSlice))) {
                addEdges(out, slice.rect, SnapKind::Slice);
            }
        }
    }
    const bool document = view && view->has_document();
    if (settings.layers && document) {
        for (const QRectF& rect : smartGuideReferences(*view, query.excludeLayers)) {
            addEdges(out, rect, SnapKind::Layer);
        }
    }
    if (settings.documentBounds) {
        const QSizeF size = document ? QSizeF(view->document_width(), view->document_height())
                                     : QSizeF(canvas.documentSize());
        if (!size.isEmpty()) {
            addEdges(out, QRectF(QPointF(), size), SnapKind::Document);
        }
    }
    return out;
}

SmartGuideResult mergeSnap(SmartGuideResult smart, const QRectF& moving,
                           const SnapTargets& targets)
{
    const auto hasLine = [&smart](bool vertical) {
        return std::any_of(smart.lines.cbegin(), smart.lines.cend(),
                           [vertical](const SmartGuideLine& l) { return l.vertical == vertical; });
    };
    const auto takeAxis = [&smart](bool vertical, double delta) {
        if (vertical) {
            smart.snap.setX(delta);
        } else {
            smart.snap.setY(delta);
        }
        smart.lines.removeIf([vertical](const SmartGuideLine& l) { return l.vertical == vertical; });
        smart.gaps.removeIf([vertical](const SmartGuideGap& g) { return g.verticalGuide == vertical; });
    };
    const SnapAxis x = targets.axisX({moving.left(), moving.right()});
    if (x.found && (!hasLine(true) || std::abs(x.delta) < std::abs(smart.snap.x()))) {
        takeAxis(true, x.delta);
    }
    const SnapAxis y = targets.axisY({moving.top(), moving.bottom()});
    if (y.found && (!hasLine(false) || std::abs(y.delta) < std::abs(smart.snap.y()))) {
        takeAxis(false, y.delta);
    }
    return smart;
}

namespace {

struct BoxSnap {
    SmartGuideResult result;
    bool foundX = false;
    bool foundY = false;
};

BoxSnap snapOneBox(const QRectF& box, const QList<QRectF>& references, const QSizeF& document,
                   double zoom, double pullPx, bool smartGuides, const SnapTargets& targets)
{
    BoxSnap out;
    out.result = mergeSnap(smartGuides ? smartGuideSnap(box, references, document, zoom, pullPx)
                                       : SmartGuideResult{},
                           box, targets);
    const auto hasLine = [&out](bool vertical) {
        return std::any_of(out.result.lines.cbegin(), out.result.lines.cend(),
                           [vertical](const SmartGuideLine& l) { return l.vertical == vertical; });
    };
    out.foundX = hasLine(true) || targets.axisX({box.left(), box.right()}).found;
    out.foundY = hasLine(false) || targets.axisY({box.top(), box.bottom()}).found;
    return out;
}

} // namespace

SmartGuideResult snapTypeBoxes(const QRectF& ink, const QRectF& dashed,
                               const QList<QRectF>& references, const QSizeF& document,
                               double zoom, double pullPx, bool smartGuides,
                               const SnapTargets& targets)
{
    QList<BoxSnap> boxes{snapOneBox(ink, references, document, zoom, pullPx, smartGuides, targets)};
    if (dashed.width() > 0.0 && dashed.height() > 0.0) {
        boxes.append(snapOneBox(dashed, references, document, zoom, pullPx, smartGuides, targets));
    }
    SmartGuideResult out;
    const auto takeAxis = [&boxes, &out](bool vertical) {
        const BoxSnap* best = nullptr;
        for (const BoxSnap& box : boxes) {
            const bool found = vertical ? box.foundX : box.foundY;
            const double delta = vertical ? box.result.snap.x() : box.result.snap.y();
            const double bestDelta =
                best ? (vertical ? best->result.snap.x() : best->result.snap.y()) : 0.0;
            if (found && (!best || std::abs(delta) < std::abs(bestDelta) - kEpsilon)) {
                best = &box;
            }
        }
        if (!best) {
            return;
        }
        if (vertical) {
            out.snap.setX(best->result.snap.x());
        } else {
            out.snap.setY(best->result.snap.y());
        }
        for (const SmartGuideLine& line : best->result.lines) {
            if (line.vertical == vertical) {
                out.lines.append(line);
            }
        }
        for (const SmartGuideGap& gap : best->result.gaps) {
            if (gap.verticalGuide == vertical) {
                out.gaps.append(gap);
            }
        }
    };
    takeAxis(true);
    takeAxis(false);
    return out;
}

} // namespace pictura
