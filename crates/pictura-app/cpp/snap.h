#pragma once

// View > Snap and View > Snap To (#305): the shown guides, grid, slices, layer
// content edges and document bounds that a dragged point, box edge or grip
// lands on. `SnapTargets` is collected once per press and is pure, so the
// geometry is tested without a canvas.

#include "crop_grip.h"
#include "smart_guides.h"

#include <QtCore/QList>
#include <QtCore/QPointF>
#include <QtCore/QRectF>
#include <QtCore/QSizeF>
#include <QtCore/QStringList>

namespace pictura {

class ImageView;
class PictureView;

// The screen distance within which a target attracts. ponytail: CS6 does not
// document its snap distance; 8 matches Smart Guides and the Distort snap.
inline constexpr double kSnapDistancePx = 8.0;

struct SnapSettings {
    bool enabled = true;
    bool guides = true;
    bool grid = true;
    bool layers = true;
    bool slices = true;
    bool documentBounds = true;

    bool operator==(const SnapSettings& o) const
    {
        return enabled == o.enabled && guides == o.guides && grid == o.grid && layers == o.layers
            && slices == o.slices && documentBounds == o.documentBounds;
    }
};

// Equal distances prefer the lower kind.
enum class SnapKind { Guide, Grid, Slice, Layer, Document };

struct SnapLine {
    double position = 0.0;
    SnapKind kind = SnapKind::Document;
};

// One axis's snap: the adjustment to add and the line it landed on.
struct SnapAxis {
    bool found = false;
    double delta = 0.0;
    SnapLine line;
};

struct SnapTargets {
    // Candidate x (vertical lines) and y (horizontal lines) positions.
    QList<SnapLine> xs;
    QList<SnapLine> ys;
    // The grid's subdivision step on each axis; 0 when the grid is not a target.
    double gridX = 0.0;
    double gridY = 0.0;
    // The attraction distance in document pixels on each axis.
    double toleranceX = kSnapDistancePx;
    double toleranceY = kSnapDistancePx;

    bool empty() const { return xs.isEmpty() && ys.isEmpty() && gridX <= 0.0 && gridY <= 0.0; }

    // The nearest target in reach of `values` (each tried in turn), on one axis.
    SnapAxis axisX(std::initializer_list<double> values) const;
    SnapAxis axisY(std::initializer_list<double> values) const;

    // With `pixelGrid`, an axis no target reaches lands on a whole pixel.
    QPointF snapPoint(const QPointF& p, bool pixelGrid = false) const;
    // `start` moved by `delta`: on each axis the edge nearest a target decides,
    // and the adjusted delta is returned. A zero-size box is a point. With
    // `pixelGrid`, an axis no target reaches moves a point onto a whole pixel
    // and a box by whole pixels.
    QPointF snapOffset(const QRectF& start, const QPointF& delta, bool pixelGrid = false) const;
    // The edges `grip` drags snap; `Move` translates the box by its nearest edges.
    QRectF snapBox(const QRectF& box, BoxGrip grip) const;
    // The snapped axes of `p` as lines, for drawing what a point landed on.
    QList<SmartGuideLine> linesAt(const QPointF& p) const;
};

// What a drag wants from the targets: the layers being dragged and the slice
// being edited are left out, and a guide drag leaves the guides out.
struct SnapQuery {
    QStringList excludeLayers;
    QRectF excludeSlice;
    bool guides = true;

    bool operator==(const SnapQuery& o) const
    {
        return excludeLayers == o.excludeLayers && excludeSlice == o.excludeSlice
            && guides == o.guides;
    }
    bool operator!=(const SnapQuery& o) const { return !(*this == o); }
};

// The enabled, shown targets on `canvas` at its zoom; empty with Snap off.
// `view` supplies the layer content boxes and the document size.
SnapTargets collectSnapTargets(const SnapSettings& settings, const ImageView& canvas,
                               PictureView* view, const SnapQuery& query = {});

// The Move tool's merge: on each axis keep the Smart Guide or the Snap To
// offset, whichever adjusts less. A Snap To win drops that axis's Smart Guides.
SmartGuideResult mergeSnap(SmartGuideResult smart, const QRectF& moving,
                           const SnapTargets& targets);

// The Type tool's text move (#1550): the ink box and the dashed type box move
// together, and each snaps as `mergeSnap` snaps the Move tool's box (Smart
// Guides only when `smartGuides`). On each axis the box needing the smaller
// adjustment wins, the ink box on a tie; a dashed box with no area is skipped.
SmartGuideResult snapTypeBoxes(const QRectF& ink, const QRectF& dashed,
                               const QList<QRectF>& references, const QSizeF& document,
                               double zoom, double pullPx, bool smartGuides,
                               const SnapTargets& targets);

} // namespace pictura
