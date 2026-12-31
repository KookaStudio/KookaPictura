// The path selection tools, editing the active shape layer's outline or else
// the document's Work Path (`pictura_core::path`, bridged by
// `cxxqt_object/paths.rs`): Path Selection
// picks a whole subpath (a path component) and drags it, Alt-drag dragging a
// copy; Direct Selection drags one anchor or direction handle, and Alt-click
// picks the whole component. Delete removes a whole-selected component. The
// path is drawn on the canvas while one of these tools is active. Ported from
// photorust's CanvasView::pathSelectPress / pathSelectMove / pathSelectRelease.
// Dragging an anchor or handle of a live shape first asks to turn it into a
// regular path (Photoshop CC's prompt); moving the whole shape keeps it live.
// With a path-type layer selected the tools edit its Type Path, and on-path
// type's start and end markers drag along the path; dragging one across the
// path flips the type (#1684).
//
// Selection lives in the tool and is dropped on a tool switch.

#include "tool_handler.h"

#include "canvas_preferences.h"
#include "image_view.h"
#include "path_overlay.h"
#include "shape_dialogs.h"
#include "tools.h"

#include "api/layers_bridge.h"
#include "api/transform_bridge.h"

#include <QtCore/QLineF>
#include <QtCore/QScopedValueRollback>
#include <QtCore/QSet>
#include <QtGui/QGuiApplication>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

namespace pictura {

namespace {

class PathSelectionToolHandler : public ToolHandler, public PathSelectionSession {
public:
    PathSelectionToolHandler(ToolId id, std::shared_ptr<PenGroup> pen)
        : id_(id)
        , pen_(std::move(pen))
    {
        addOptions(pen_.get());
    }

    QList<int> selectedComponents() const override
    {
        QList<int> out = selectedComponents_.values();
        std::sort(out.begin(), out.end());
        return out;
    }

    QList<int> selectedAnchors() const override
    {
        QList<QPair<int, int>> pairs = selectedAnchors_.values();
        std::sort(pairs.begin(), pairs.end());
        QList<int> out;
        for (const auto& pair : pairs) {
            out.append(pair.first);
            out.append(pair.second);
        }
        return out;
    }

    void onActivate(ToolServices& ctx) override
    {
        ctx_ = &ctx;
        if (PictureView* v = ctx.view()) path_set_selection_focus(*v, true);
        refreshOverlay(ctx);
    }

    void onDeactivate(ToolServices& ctx) override
    {
        // A drag cut short by a tool switch still lands as one state.
        if (PictureView* v = ctx.view(); v && v == pressView_) {
            commitDrag(*v);
            path_gesture_end(*v);
        }
        reset();
        clearSelection();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearPathOverlay();
        }
        if (PictureView* v = ctx.view()) path_set_selection_focus(*v, false);
        ctx_ = nullptr;
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        if (PictureView* v = pressView_) {
            path_gesture_abort(*v);
        }
        reset();
        clearSelection();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearPathOverlay();
        }
    }

    // Undo or another tool can renumber or drop subpaths under the selection.
    void onDocumentRefreshed(ToolServices& ctx) override
    {
        PictureView* v = ctx.view();
        if (v && v->has_document()) {
            path_set_selection_focus(*v, true);
            path_set_layer_target(*v, paths_active(*v) == -2);
        }
        bool stale = v && selectionView_ && (selectionView_ != v || selectionKey_ != path_selection_target_key(*v));
        if (v && selectionView_ == v && !pressView_
            && !static_cast<ToolController&>(ctx).pathTransformCommitInProgress()) {
            const auto outline = path_target_outline(*v);
            // The outline encoding starts each subpath with a NaN marker.
            stale = stale || !std::equal(outline.begin(), outline.end(),
                                         selectionOutline_.begin(), selectionOutline_.end(),
                                         [](double a, double b) {
                                             return a == b || (std::isnan(a) && std::isnan(b));
                                         });
            if (v->history_index() > selectionHistory_) {
                const QString label = v->history_label(v->history_index());
                stale = stale || label == QLatin1String("New Path") || label == QLatin1String("Save Path")
                    || label == QLatin1String("Duplicate Path") || label == QLatin1String("Delete Path");
            }
        }
        if (stale && path_transform_active(*v)) {
            v->cancel_transform();
        }
        if (stale && !v->transform_session_active()) {
            static_cast<ToolController&>(ctx).resetTransformUi();
        }
        if (!v || !v->has_document() || stale || (selectionView_ && v->history_index() < selectionHistory_) || selected_ >= path_subpath_count(*v)) {
            clearSelection();
        } else if (selected_ >= 0 && selectedPoint_ >= path_point_count(*v, selected_)) {
            selectedPoint_ = -1;
        }
        if (v && selectionView_) {
            rememberSelection(*v);
        }
        refreshOverlay(ctx);
        emit static_cast<ToolController&>(ctx).pathTransformContextChanged();
    }

    void onOptionsChanged(ToolServices& ctx) override { refreshOverlay(ctx); }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        ctx_ = &ctx;
        PictureView* v = ctx.view();
        reset();
        if (!v || !v->has_document()) {
            return true;
        }
        path_set_layer_target(*v, paths_active(*v) == -2);
        const double radius = hitRadius(ctx);
        bool typeHit = false;
        if (path_target_is_type(*v) && path_selection_target_editable(*v)) {
            const auto handle = id_ == ToolId::DirectSelection
                ? path_hit_handle(*v, imagePos.x(), imagePos.y(), radius)
                : ::rust::Vec<std::int32_t>{};
            typeHit = (handle.size() == 3 && handle[0] == selected_)
                || markerAt(ctx, *v, imagePos) >= 0
                || path_selection_hit(*v, imagePos.x(), imagePos.y(), radius) >= 0;
        }
        if (paths_active(*v) == -2 && !typeHit) {
            const QString hit = path_pick_shape_layer(
                *v, imagePos.x(), imagePos.y(), radius, pen_->get().pathAllLayers);
            if (!hit.isEmpty()) {
                path_focus_shape_layer(*v, hit, mods.testFlag(Qt::ShiftModifier));
            }
        }
        if (!path_selection_target_editable(*v)) {
            clearSelection();
            refreshOverlay(ctx);
            return true;
        }
        if (selectionView_ && (selectionView_ != v || selectionKey_ != path_selection_target_key(*v))) {
            clearSelection();
        }
        selectionView_ = v;
        selectionKey_ = path_selection_target_key(*v);
        path_gesture_begin(*v);
        pressView_ = v;
        press_ = last_ = imagePos;
        const bool alt = mods.testFlag(Qt::AltModifier);
        if (!alt && pressMarker(ctx, *v, imagePos)) {
            refreshOverlay(ctx);
            return true;
        }
        if (id_ == ToolId::DirectSelection && !alt) {
            pressDirect(ctx, *v, imagePos, mods);
        } else {
            const int hit = path_selection_hit(*v, imagePos.x(), imagePos.y(), hitRadius(ctx));
            const bool shift = mods.testFlag(Qt::ShiftModifier);
            if (!shift && hit >= 0 && selectedComponents_.contains(hit)) {
                replaceOnClick_ = true;
            } else if (!shift) {
                clearSelection();
            }
            selected_ = hit;
            if (selected_ >= 0) {
                if (shift && selectedComponents_.contains(selected_)) {
                    selectedComponents_.remove(selected_);
                    selected_ = selectedComponents_.isEmpty() ? -1 : *selectedComponents_.constBegin();
                    refreshOverlay(ctx);
                    return true;
                } else {
                    selectedComponents_.insert(selected_);
                }
            }
            if (selected_ >= 0) {
                whole_ = true;
                gesture_ = Gesture::Component;
                copy_ = alt && id_ == ToolId::PathSelection;
            } else if (hit < 0 && !shift) {
                gesture_ = Gesture::Marquee;
            }
        }
        if (!selectedAnchors_.isEmpty() || !selectedComponents_.isEmpty()) {
            selectionView_ = v;
            selectionKey_ = path_selection_target_key(*v);
            rememberSelection(*v);
        }
        refreshOverlay(ctx);
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v || v != pressView_ || gesture_ == Gesture::None) {
            return;
        }
        // A press that wobbles under two screen pixels stays a click.
        if (!moved_ && QLineF(press_, imagePos).length() * zoom(ctx) < 2.0) {
            return;
        }
        if (!moved_ && (gesture_ == Gesture::Anchor || gesture_ == Gesture::Handle
                        || gesture_ == Gesture::Segment)
            && path_target_is_live_shape(*v)) {
            // The prompt is modal: when it closes, the button may be up and
            // the release long gone, so the drag only goes on while held.
            const QString target = path_selection_target_key(*v);
            bool asked = false;
            const bool accepted = confirmLiveShapeToPath(ctx.canvas(), &asked);
            // A layer or document change can cancel this gesture while the modal prompt is open.
            if (ctx.view() != v || pressView_ != v || gesture_ == Gesture::None
                || path_selection_target_key(*v) != target) {
                return;
            }
            if (!accepted) {
                path_gesture_abort(*v);
                reset();
                refreshOverlay(ctx);
                return;
            }
            path_convert_live_shape(*v);
            if (asked && !QGuiApplication::mouseButtons().testFlag(Qt::LeftButton)) {
                path_gesture_end(*v);
                reset();
                refreshOverlay(ctx);
                return;
            }
        }
        // Components and anchors move by the snapped offset of their press-time
        // bounds; a lone anchor's bounds are its point.
        const bool pixelGrid = canvasPreferences().snapToPixelGrid;
        QPointF step = imagePos - last_;
        if (gesture_ == Gesture::Segment && pixelGrid) {
            const QPointF offset((imagePos - press_).toPoint());
            step = offset - applied_;
            applied_ = offset;
        }
        if (gesture_ == Gesture::Component || gesture_ == Gesture::Anchor) {
            if (!dragBoundsReady_) {
                dragBounds_ = movingBounds(*v);
                dragBoundsReady_ = true;
            }
            const QPointF offset = dragBounds_
                ? ctx.snapTargets().snapOffset(*dragBounds_, imagePos - press_, pixelGrid)
                : imagePos - press_;
            step = offset - applied_;
            applied_ = offset;
        }
        switch (gesture_) {
        case Gesture::Component:
            if (!moved_ && copy_) {
                QSet<int> copies;
                for (int component : selectedComponents()) {
                    const int copy = path_duplicate_subpath(*v, component);
                    if (copy < 0) {
                        path_gesture_abort(*v);
                        reset();
                        clearSelection();
                        refreshOverlay(ctx);
                        return;
                    }
                    copies.insert(copy);
                    if (component == selected_) {
                        selected_ = copy;
                    }
                }
                selectedComponents_ = copies;
            }
            moved_ = moveComponents(*v, step) || moved_;
            break;
        case Gesture::Anchor:
            moved_ = moveAnchors(*v, step) || moved_;
            break;
        case Gesture::Handle:
            moved_ = path_move_handle(*v, selected_, handlePoint_, handleSide_, imagePos.x(),
                                      imagePos.y(), mods.testFlag(Qt::AltModifier))
                || moved_;
            break;
        case Gesture::Marker: {
            const int now = type_path_marker_drag(*v, marker_, imagePos.x(), imagePos.y(),
                                                  kFlipDistance / zoom(ctx));
            if (now >= 0) {
                marker_ = now;
                moved_ = true;
            }
            break;
        }
        case Gesture::Segment:
            moved_ = path_drag_segment(*v, selected_, segment_, step.x(), step.y(),
                                       constrainSegment_) || moved_;
            break;
        case Gesture::Marquee:
        case Gesture::None:
            break;
        }
        last_ = imagePos;
        refreshOverlay(ctx);
    }

    void onRelease(ToolServices& ctx, const QPointF& position, Qt::KeyboardModifiers) override
    {
        if (PictureView* v = ctx.view(); v && v == pressView_) {
            if (gesture_ == Gesture::Marquee && QLineF(press_, position).length() * zoom(ctx) >= 2.0) {
                selectMarquee(*v, QRectF(press_, position).normalized());
                selectionView_ = v;
                selectionKey_ = path_selection_target_key(*v);
                rememberSelection(*v);
            }
            if (replaceOnClick_ && !moved_) {
                const int component = selected_;
                const int point = selectedPoint_;
                const bool whole = whole_;
                clearSelection();
                selected_ = component;
                selectedPoint_ = point;
                whole_ = whole;
                if (whole) selectedComponents_.insert(component);
                else selectedAnchors_.insert(qMakePair(component, point));
                selectionView_ = v;
                selectionKey_ = path_selection_target_key(*v);
            }
            commitDrag(*v);
            path_gesture_end(*v);
            if (selectionView_) rememberSelection(*v);
        }
        reset();
        refreshOverlay(ctx);
    }

    bool onMergeShapeComponents() override
    {
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        if (!v || gesture_ != Gesture::None || pressView_ || !path_selection_target_editable(*v)
            || !path_merge_shape_components(*v)) {
            return false;
        }
        clearSelection();
        refreshOverlay(*ctx_);
        return true;
    }

    // Arrow keys move the selection: whole pixels on the pixel grid, otherwise
    // screen pixels, so 200% moves it half a pixel.
    bool nudge(int dx, int dy) override
    {
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        const bool anchors = !selectedAnchors_.isEmpty();
        if (!v || gesture_ != Gesture::None || pressView_ || selectionView_ != v
            || selectionKey_ != path_selection_target_key(*v)
            || (!anchors && selectedComponents_.isEmpty()) || path_transform_active(*v)
            || !path_selection_target_editable(*v)) {
            return false;
        }
        if (anchors && path_target_is_live_shape(*v)) {
            const QString target = selectionKey_;
            if (!confirmLiveShapeToPath(ctx_->canvas()) || ctx_->view() != v
                || path_selection_target_key(*v) != target) {
                return true;
            }
        }
        // As in a drag, the refresh of the commit must not drop the selection.
        pressView_ = v;
        path_gesture_begin(*v);
        if (anchors && path_target_is_live_shape(*v)) {
            path_convert_live_shape(*v);
        }
        const double scale = canvasPreferences().snapToPixelGrid ? 1.0 : 1.0 / zoom(*ctx_);
        const QPointF step = QPointF(dx, dy) * scale;
        if (anchors ? moveAnchors(*v, step) : moveComponents(*v, step)) {
            path_commit_drag(*v, anchors ? "Drag Anchor Point" : "Drag Path");
        }
        path_gesture_end(*v);
        pressView_ = nullptr;
        rememberSelection(*v);
        refreshOverlay(*ctx_);
        return true;
    }

    // Delete / Backspace removes a component selected whole.
    bool onDeletePoint() override
    {
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        if (!v || !v->has_document() || !whole_ || gesture_ != Gesture::None
            || !path_selection_target_editable(*v)) {
            return false;
        }
        const QList<int> components = selectedComponents();
        if (components.isEmpty()
            || !path_remove_subpaths(*v, ::rust::Slice<const std::int32_t>(components.constData(), components.size()))) {
            return false;
        }
        clearSelection();
        refreshOverlay(*ctx_);
        return true;
    }

private:
    enum class Gesture { None, Component, Anchor, Handle, Segment, Marquee, Marker };

    bool moveComponents(PictureView& v, const QPointF& step)
    {
        bool moved = false;
        for (int component : selectedComponents_) {
            moved = path_move_subpath(v, component, step.x(), step.y()) || moved;
        }
        return moved;
    }

    bool moveAnchors(PictureView& v, const QPointF& step)
    {
        bool moved = false;
        for (const auto& item : selectedAnchors_) {
            const auto point = path_point(v, item.first, item.second);
            if (point.size() == 9) {
                moved = path_move_anchor(v, item.first, item.second, point[0] + step.x(),
                                         point[1] + step.y())
                    || moved;
            }
        }
        return moved;
    }

    // How far past the path, in screen pixels, a marker drag flips the type.
    static constexpr double kFlipDistance = 6.0;

    // The on-path type marker under `pos` (0 start, 1 end), or -1. With
    // Direct Selection an anchor or a handle of the selected component wins.
    int markerAt(ToolServices& ctx, PictureView& v, const QPointF& pos)
    {
        const ::rust::Vec<double> markers = type_path_marker_points(v);
        if (markers.size() != 8) {
            return -1;
        }
        const double radius = hitRadius(ctx);
        if (id_ == ToolId::DirectSelection) {
            const ::rust::Vec<std::int32_t> handle = path_hit_handle(v, pos.x(), pos.y(), radius);
            if ((handle.size() == 3 && handle[0] == selected_)
                || path_hit_anchor(v, pos.x(), pos.y(), radius).size() == 2) {
                return -1;
            }
        }
        int best = -1;
        double nearest = radius;
        for (int i = 0; i < 2; ++i) {
            const double d = QLineF(pos, QPointF(markers[4 * i], markers[4 * i + 1])).length();
            if (d <= nearest) {
                nearest = d;
                best = i;
            }
        }
        return best;
    }

    bool pressMarker(ToolServices& ctx, PictureView& v, const QPointF& pos)
    {
        const int marker = markerAt(ctx, v, pos);
        if (marker < 0) {
            return false;
        }
        marker_ = marker;
        gesture_ = Gesture::Marker;
        return true;
    }

    // Each marker as a tick across the path towards the type, the end's
    // closed off with a small circle, sized in screen pixels.
    static void addMarkers(ImageView::PathOverlay& overlay, const PictureView& v, double zoom)
    {
        const ::rust::Vec<double> m = type_path_marker_points(v);
        if (m.size() != 8) {
            return;
        }
        const double length = 12.0 / zoom;
        for (int i = 0; i < 2; ++i) {
            const QPointF at(m[4 * i], m[4 * i + 1]);
            const QPointF up(m[4 * i + 2], m[4 * i + 3]);
            overlay.curve.moveTo(at - up * (length / 3.0));
            overlay.curve.lineTo(at + up * length);
            if (i == 1) {
                overlay.curve.addEllipse(at + up * length, 2.5 / zoom, 2.5 / zoom);
            }
        }
    }

    // A handle on the selected component wins over an anchor (the smaller
    // target). Then pick an anchor or segment before beginning a marquee.
    void pressDirect(ToolServices& ctx, PictureView& v, const QPointF& pos, Qt::KeyboardModifiers mods)
    {
        const double radius = hitRadius(ctx);
        const ::rust::Vec<std::int32_t> handle = path_hit_handle(v, pos.x(), pos.y(), radius);
        if (handle.size() == 3 && handle[0] == selected_) {
            handlePoint_ = handle[1];
            handleSide_ = handle[2];
            gesture_ = Gesture::Handle;
            return;
        }
        const bool shift = mods.testFlag(Qt::ShiftModifier);
        const ::rust::Vec<std::int32_t> anchor = path_hit_anchor(v, pos.x(), pos.y(), radius);
        if (!shift && anchor.size() == 2
            && selectedAnchors_.contains(qMakePair(int(anchor[0]), int(anchor[1])))) {
            replaceOnClick_ = true;
        } else if (!shift) {
            clearSelection();
        }
        if (anchor.size() == 2) {
            selected_ = anchor[0];
            selectedPoint_ = anchor[1];
            const QPair<int, int> item(selected_, selectedPoint_);
            if (shift && selectedAnchors_.contains(item)) {
                selectedAnchors_.remove(item);
                if (selectedAnchors_.isEmpty()) {
                    selected_ = selectedPoint_ = -1;
                } else {
                    const auto remaining = *selectedAnchors_.constBegin();
                    selected_ = remaining.first;
                    selectedPoint_ = remaining.second;
                }
            } else {
                selectedAnchors_.insert(item);
                gesture_ = Gesture::Anchor;
            }
            return;
        }
        if (!shift) {
            gesture_ = Gesture::Marquee;
        }
        const ::rust::Vec<double> seg = path_hit_segment(v, pos.x(), pos.y(), radius);
        if (seg.size() == 3 && !shift && !path_target_is_type(v)) {
            selected_ = int(seg[0]);
            segment_ = int(seg[1]);
            constrainSegment_ = pen_->get().constrainPathDragging;
            gesture_ = Gesture::Segment;
        }
    }

    void commitDrag(PictureView& v)
    {
        if (!moved_) {
            return;
        }
        switch (gesture_) {
        case Gesture::Component:
            path_commit_drag(v, copy_ ? "Duplicate Path Component" : "Drag Path");
            break;
        case Gesture::Anchor:
            path_commit_drag(v, "Drag Anchor Point");
            break;
        case Gesture::Handle:
            path_commit_drag(v, "Drag Direction Point");
            break;
        case Gesture::Marker:
            path_commit_drag(v, "Edit Type Layer");
            break;
        case Gesture::Segment:
            path_commit_drag(v, "Drag Path Segment");
            break;
        case Gesture::Marquee:
        case Gesture::None:
            break;
        }
        moved_ = false;
    }

    void reset()
    {
        gesture_ = Gesture::None;
        moved_ = false;
        dragBounds_.reset();
        dragBoundsReady_ = false;
        applied_ = QPointF();
        copy_ = false;
        replaceOnClick_ = false;
        pressView_ = nullptr;
    }

    // The bounds of what a Component or Anchor drag moves, or nothing.
    std::optional<QRectF> movingBounds(PictureView& v) const
    {
        std::optional<QRectF> bounds;
        const auto unite = [&bounds](const QRectF& r) { bounds = bounds ? bounds->united(r) : r; };
        if (gesture_ == Gesture::Component) {
            for (int component : selectedComponents_) {
                const ::rust::Vec<double> b = path_subpath_bounds(v, component);
                if (b.size() == 4) {
                    unite(QRectF(QPointF(b[0], b[1]), QPointF(b[2], b[3])));
                }
            }
        } else {
            for (const auto& item : selectedAnchors_) {
                const auto point = path_point(v, item.first, item.second);
                if (point.size() == 9) {
                    // QRectF::united drops a zero-size rect, so grow by hand.
                    const QPointF p(point[0], point[1]);
                    bounds = bounds ? QRectF(QPointF(std::min(bounds->left(), p.x()),
                                                     std::min(bounds->top(), p.y())),
                                             QPointF(std::max(bounds->right(), p.x()),
                                                     std::max(bounds->bottom(), p.y())))
                                    : QRectF(p, p);
                }
            }
        }
        return bounds;
    }

    void clearSelection()
    {
        selected_ = -1;
        selectedPoint_ = -1;
        whole_ = false;
        selectedAnchors_.clear();
        selectedComponents_.clear();
        selectionView_ = nullptr;
        selectionKey_.clear();
        selectionOutline_.clear();
    }

    void rememberSelection(const PictureView& view)
    {
        selectionHistory_ = view.history_index();
        const auto outline = path_target_outline(view);
        selectionOutline_.assign(outline.begin(), outline.end());
    }

    void selectMarquee(const PictureView& v, const QRectF& box)
    {
        for (int sp = 0; sp < path_subpath_count(v); ++sp) {
            if (id_ == ToolId::PathSelection) {
                const auto b = path_subpath_bounds(v, sp);
                if (b.size() == 4 && box.contains(QPointF(b[0], b[1]))
                    && box.contains(QPointF(b[2], b[3]))) {
                    selectedComponents_.insert(sp);
                    selected_ = sp;
                    whole_ = true;
                }
            } else {
                for (int pt = 0; pt < path_point_count(v, sp); ++pt) {
                    const auto p = path_point(v, sp, pt);
                    if (p.size() == 9 && box.contains(QPointF(p[0], p[1]))) {
                        selectedAnchors_.insert(qMakePair(sp, pt));
                        selected_ = sp;
                        selectedPoint_ = pt;
                    }
                }
            }
        }
    }

    static double zoom(ToolServices& ctx)
    {
        return ctx.canvas() ? qMax(ctx.canvas()->zoom(), 1e-6) : 1.0;
    }

    // Eight screen pixels, so the grab area keeps its size at any zoom.
    static double hitRadius(ToolServices& ctx) { return 8.0 / zoom(ctx); }

    // The whole path's outline; the selected component's anchors (solid when
    // selected whole) and, for Direct Selection, its handles.
    void refreshOverlay(ToolServices& ctx)
    {
        ImageView* canvas = ctx.canvas();
        if (!canvas) {
            return;
        }
        PictureView* v = ctx.view();
        if (!v || !v->has_document()) {
            canvas->setPathOverlay({});
            return;
        }
        path_set_layer_target(*v, paths_active(*v) == -2);
        // A shape layer's outline always shows its anchors, as CC draws it.
        const bool multi = !selectedAnchors_.isEmpty() || !selectedComponents_.isEmpty();
        bool spansComponents = selectedComponents_.size() > 1;
        for (const auto& item : selectedAnchors_) {
            spansComponents = spansComponents || item.first != selected_;
        }
        const int pointsOf = spansComponents ? -1 : (selected_ >= 0 ? selected_ : (path_target_is_layer(*v) ? -1 : -2));
        ImageView::PathOverlay overlay = workPathOverlay(*v, pointsOf);
        overlay.passiveCurve = selectedShapePathCurve(*v, true);
        overlay.lineColor = pen_->get().pathLineColor;
        overlay.lineWidth = pen_->get().pathLineWidth;
        if (multi) {
            int index = 0;
            for (int sp = 0; sp < path_subpath_count(*v); ++sp) {
                if (!spansComponents && sp != pointsOf) {
                    continue;
                }
                for (int pt = 0; pt < path_point_count(*v, sp); ++pt, ++index) {
                    if (selectedComponents_.contains(sp) || selectedAnchors_.contains(qMakePair(sp, pt))) {
                        overlay.selectedAnchors.append(index);
                    }
                }
            }
            if (!spansComponents && selectedComponents_.size() == 1) {
                overlay.anchorsSolid = true;
            }
            if (!spansComponents && selectedAnchors_.size() == 1) {
                overlay.activeAnchor = selectedPoint_;
            }
        } else {
            overlay.anchorsSolid = whole_;
            overlay.activeAnchor = selectedPoint_;
        }
        if (id_ == ToolId::PathSelection) {
            overlay.handles.clear();
            if (pen_->get().showBoundingBox && !path_transform_active(*v)) {
                bool first = true;
                for (int component : selectedComponents_) {
                    const ::rust::Vec<double> b = path_subpath_bounds(*v, component);
                    if (b.size() != 4) {
                        continue;
                    }
                    const QRectF bounds(QPointF(b[0], b[1]), QPointF(b[2], b[3]));
                    overlay.bounds = first ? bounds : overlay.bounds.united(bounds);
                    first = false;
                }
            }
        }
        addMarkers(overlay, *v, zoom(ctx));
        canvas->setPathOverlay(overlay);
    }

    const ToolId id_;
    ToolServices* ctx_ = nullptr;
    Gesture gesture_ = Gesture::None;
    PictureView* pressView_ = nullptr;
    QPointF press_;
    QPointF last_;
    bool moved_ = false;
    std::optional<QRectF> dragBounds_;
    bool dragBoundsReady_ = false;
    QPointF applied_;
    bool copy_ = false;
    bool replaceOnClick_ = false;
    PictureView* selectionView_ = nullptr;
    QString selectionKey_;
    std::vector<double> selectionOutline_;
    int selectionHistory_ = -1;
    QSet<int> selectedComponents_;
    QSet<QPair<int, int>> selectedAnchors_;
    int selected_ = -1;
    int selectedPoint_ = -1;
    bool whole_ = false;
    int handlePoint_ = -1;
    int handleSide_ = 0;
    int marker_ = -1;
    int segment_ = -1;
    bool constrainSegment_ = false;
    std::shared_ptr<PenGroup> pen_;
};

} // namespace

void ToolController::refreshPathSelectionContext()
{
    if (active_ == ToolId::PathSelection || active_ == ToolId::DirectSelection
        || active_ == ToolId::Pen || active_ == ToolId::FreeformPen) {
        if (ToolHandler* handler = registry_.forTool(active_)) {
            handler->onDocumentRefreshed(*this);
        }
    }
}

bool ToolController::pathSelectionCanEditShape() const
{
    PictureView* v = view();
    return active_ == ToolId::PathSelection && v && path_target_is_layer(*v)
        && path_editable_shape_layer(*v) && !transformSessionActive();
}

int ToolController::pathSelectedComponentCount() const
{
    PictureView* v = view();
    if (active_ != ToolId::PathSelection || !v || !path_selection_target_editable(*v)
        || path_target_is_type(*v) || dragging_ || transformSessionActive()) {
        return 0;
    }
    return int(pathTransformSelection(false).size());
}

bool ToolController::applySelectedPathOperation(int operation)
{
    PictureView* v = view();
    if (operation < 1 || operation > 4 || active_ != ToolId::PathSelection || !v
        || dragging_ || transformSessionActive() || sliceEditingBlocked()) {
        return false;
    }
    const QList<int> components = pathTransformSelection(false);
    if (!components.isEmpty()) {
        return pathSelectedComponentCount() > 0 && path_apply_component_operation(*v,
            {components.constData(), size_t(components.size())}, operation);
    }
    if (path_selected_shape_layer_operation_state(*v) == 0) {
        return false;
    }
    if (!path_apply_selected_shape_layer_operation(*v, operation)) {
        refused(tr("Could not apply the path operation to the selected shape layers."));
        return false;
    }
    return true;
}

bool ToolController::arrangeSelectedPathComponents(int operation)
{
    const int minimum = operation >= 6 ? 3 : 2;
    if (pathSelectedComponentCount() < minimum) {
        return false;
    }
    const QList<int> components = pathTransformSelection(false);
    const QScopedValueRollback<bool> keepSelection(pathTransformCommitInProgress_, true);
    return path_arrange_components(*view(), {components.constData(), size_t(components.size())},
                                   operation);
}

bool ToolController::alignSelectedPathEdges()
{
    if (!pathSelectionCanEditShape() || dragging_) {
        return false;
    }
    const QList<int> components = pathTransformSelection(false);
    const QScopedValueRollback<bool> keepSelection(pathTransformCommitInProgress_, true);
    return path_align_edges(*view(), {components.constData(), size_t(components.size())});
}

bool ToolController::mergeShapeComponents()
{
    if (!transformSessionActive() && !sliceEditingBlocked()) {
        if (ToolHandler* handler = registry_.forTool(active_)) {
            return handler->onMergeShapeComponents();
        }
    }
    return false;
}

std::unique_ptr<ToolHandler> makePathSelectionToolHandler(ToolId id,
                                                          std::shared_ptr<PenGroup> pen)
{
    return std::make_unique<PathSelectionToolHandler>(id, std::move(pen));
}

} // namespace pictura
