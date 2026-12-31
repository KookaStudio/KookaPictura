#include "tools.h"

#include "api/transform_api.h"
#include "icons.h"
#include "canvas_preferences.h"
#include "image_view.h"
#include "memory_refusal.h"
#include "transform_commit.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QPointer>
#include <QtCore/QTimer>

#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/transform_bridge.h"

#include <QtCore/QStringList>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pictura {

namespace {

// Free Transform's rotate handle (`transform_hit_test`'s ROTATE_HANDLE).
constexpr int kRotateHandle = 8;
// The reference point's drag handle (`PIVOT_HANDLE`).
constexpr int kPivotHandle = 10;

// The centre of a transform quad's four document-space corners, or `fallback`.
QPointF quadCentre(const transform_api::Quad& quad, const QPointF& fallback)
{
    if (quad.corners.size() != 4) {
        return fallback;
    }
    QPointF sum;
    for (const QPointF& corner : quad.corners) {
        sum += corner;
    }
    return sum / 4.0;
}

// Move an axis-aligned transform box that lies between pixels, as a 90° turn of
// an even-by-odd box does, onto the pixel grid.
void alignBoxToPixels(PictureView& view)
{
    const ::rust::Vec<double> quad = transform_quad_extents(view);
    if (quad.size() < 8) {
        return;
    }
    QPolygonF box;
    for (int i = 0; i < 4; ++i) {
        box << QPointF(quad[2 * i], quad[2 * i + 1]);
    }
    constexpr double kTolerance = 1e-6;
    const QPointF side = box[1] - box[0];
    if (std::min(std::abs(side.x()), std::abs(side.y())) > kTolerance) {
        return;
    }
    const QPointF corner = box.boundingRect().topLeft();
    // Half a pixel goes one way on a quarter turn and back on the next, so a
    // full turn ends where it began.
    const bool quarter = std::abs(side.x()) <= kTolerance;
    const auto land = [quarter](double value) {
        return quarter ? std::floor(value + 0.5 + kTolerance) : std::ceil(value - 0.5 - kTolerance);
    };
    const QPointF shift(land(corner.x()) - corner.x(), land(corner.y()) - corner.y());
    if (std::max(std::abs(shift.x()), std::abs(shift.y())) > kTolerance) {
        transform_shift_to_grid(view, shift.x(), shift.y());
    }
}

// The same after a repeated transform, if that one turned the box.
void alignRepeatToPixels(PictureView& view)
{
    if (canvasPreferences().snapToPixelGrid && std::abs(transform_angle_degrees(view)) > 1e-6) {
        alignBoxToPixels(view);
    }
}

} // namespace

bool ToolController::beginFreeTransform(const QString& path)
{
    return beginTransformImpl(path, QString());
}

bool ToolController::beginTransformMode(const QString& path, const QString& mode)
{
    return beginTransformImpl(path, mode);
}

ToolController::PathTransformContext ToolController::pathTransformContext() const
{
    PictureView* v = view();
    if (!v || !v->has_document()) {
        return PathTransformContext::None;
    }
    if (path_transform_active(*v)) {
        return PathTransformContext::Components;
    }
    if (auto* selection = dynamic_cast<PathSelectionSession*>(registry_.forTool(active_))) {
        if (!selection->selectedComponents().isEmpty()) {
            return PathTransformContext::Components;
        }
        if (!selection->selectedAnchors().isEmpty()) {
            return PathTransformContext::Points;
        }
    }
    if ((active_ == ToolId::Pen || active_ == ToolId::FreeformPen)
        && paths_active(*v) != -2 && path_subpath_count(*v) > 0) {
        return PathTransformContext::Components;
    }
    return PathTransformContext::None;
}

QList<int> ToolController::pathTransformSelection(bool points) const
{
    if (auto* selection = dynamic_cast<PathSelectionSession*>(registry_.forTool(active_))) {
        return points ? selection->selectedAnchors() : selection->selectedComponents();
    }
    QList<int> components;
    if (!points && pathTransformContext() == PathTransformContext::Components) {
        const int count = path_subpath_count(*view());
        components.reserve(count);
        for (int component = 0; component < count; ++component) {
            components.append(component);
        }
    }
    return components;
}

bool ToolController::canPathTransform(bool points, bool repeat) const
{
    PictureView* v = view();
    const auto expected = points ? PathTransformContext::Points : PathTransformContext::Components;
    if (!v || transformPending() || pathTransformContext() != expected
        || !path_selection_target_editable(*v)) {
        return false;
    }
    const QList<int> selection = pathTransformSelection(points);
    const ::rust::Slice<const std::int32_t> indices(selection.constData(), selection.size());
    return path_transform_can_begin(*v, points ? ::rust::Slice<const std::int32_t>{} : indices,
                                    points ? indices : ::rust::Slice<const std::int32_t>{}, repeat);
}

bool ToolController::beginPathTransform(const QString& mode, bool points, bool repeat)
{
    PictureView* v = view();
    if (!v || !canPathTransform(points, repeat)) {
        return false;
    }
    const QList<int> selection = pathTransformSelection(points);
    const ::rust::Slice<const std::int32_t> indices(selection.constData(), selection.size());
    const ::rust::Slice<const std::int32_t> components = points ? decltype(indices){} : indices;
    const ::rust::Slice<const std::int32_t> anchors = points ? indices : decltype(indices){};
    const QString initial = mode == QLatin1String("warp") ? QStringLiteral("free") : mode;
    if (!path_transform_begin(*v, components, anchors, initial, repeat)) {
        return false;
    }
    if (mode == QLatin1String("warp") && !transform_enter_warp(*v)) {
        v->cancel_transform();
        return false;
    }
    transform_set_controls(*v, false);
    if (canvas_) {
        canvas_->beginTransformOverlay();
        updateTransformOverlay(v);
        canvas_->setSpacePan(false);
        canvas_->setPanEnabled(false);
        canvas_->setFocus();
    }
    emit transformChanged();
    return true;
}

bool ToolController::repeatPathTransform(bool points)
{
    PictureView* v = view();
    if (!v || !path_transform_has_repeat(*v) || !beginPathTransform(QStringLiteral("free"), points, true)) {
        return false;
    }
    if (!path_transform_repeat(*v)) {
        cancelFreeTransform();
        return false;
    }
    alignRepeatToPixels(*v);
    commitFreeTransform();
    return true;
}

bool ToolController::beginTransformSelection()
{
    PictureView* v = view();
    if (!v) {
        return false;
    }
    if (transformControlsSession()) {
        // A user command takes the Move tool's controls box over.
        clearControlsBox();
        v->cancel_transform();
    }
    if (transformPending() || !begin_transform_selection(*v)) {
        return false;
    }
    transform_set_controls(*v, false);
    transformSnap_ = false;
    if (canvas_) {
        canvas_->beginTransformOverlay();
        canvas_->clearSelectionContour();
        updateTransformOverlay(v);
        canvas_->setSpacePan(false);
        canvas_->setPanEnabled(false);
        canvas_->setFocus();
    }
    emit transformChanged();
    return true;
}

bool ToolController::transformSelectionTarget() const
{
    PictureView* v = view();
    return v && transform_session_is_selection(*v);
}

bool ToolController::setTransformMode(const QString& mode)
{
    PictureView* v = view();
    if (!v || content_aware_active(*v) || !transform_set_mode(*v, mode)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::applyTransformOp(const QString& op, bool commit, const QString& label)
{
    PictureView* v = view();
    if (!v || !transform_apply(*v, op)) {
        return false;
    }
    if (canvasPreferences().snapToPixelGrid && op.startsWith(QLatin1String("rotate90"))) {
        alignBoxToPixels(*v);
    }
    if (commit) {
        transform_set_history_label(*v, label);
        commitFreeTransform();
    } else {
        updateTransformOverlay(v);
        emit transformChanged();
    }
    return true;
}

bool ToolController::repeatTransform()
{
    PictureView* v = view();
    if (!v || !transform_repeat(*v)) {
        return false;
    }
    alignRepeatToPixels(*v);
    transform_set_history_label(*v, QStringLiteral("Transform Again"));
    commitFreeTransform();
    return true;
}

bool ToolController::beginTransformImpl(const QString& path, const QString& mode, bool controls)
{
    PictureView* v = view();
    if (!v || puppetWarpActive()) {
        return false;
    }
    const bool contentAware = mode == QStringLiteral("content-aware");
    if (contentAware && v->transform_session_active()) {
        return false;
    }
    if (transformControlsSession() && !controls) {
        // A user command takes the Move tool's controls box over as a modal
        // session (the same path would otherwise be a begin no-op).
        clearControlsBox();
        if (v->transform_session_active()) {
            v->cancel_transform();
        }
    }
    const bool ok = contentAware ? content_aware_begin(*v, path)
        : mode.isEmpty() ? v->begin_free_transform(path) : v->begin_transform_mode(path, mode);
    if (!ok) {
        if (!v->transform_session_active()) {
            resetTransformUi();
        }
        if (edit_refused_for_memory()) {
            refused(transformMemoryRefusalMessage());
        }
        return false;
    }
    transform_set_controls(*v, controls);
    transformSnap_ = false;
    if (canvas_) {
        canvas_->beginTransformPreview(v->move_preview_base(), v->move_preview_layer(),
                                      QPointF(v->move_preview_x(), v->move_preview_y()),
                                      v->move_preview_opacity() / 255.0,
                                      transform_api::previewBaseOrigin(*v),
                                      transform_preview_scale(*v), v->move_preview_above(),
                                      transform_api::previewAboveOrigin(*v),
                                      transform_api::previewAboveScale(*v));
        canvas_->setTransformShapeLayer(shape_is_shape(*v, path) ? path : QString());
        updateTransformOverlay(v);
        // A transform session is modal: drop any transient Space pan so its
        // pan-disable is not swallowed by the override's pan guard.
        canvas_->setSpacePan(false);
        canvas_->setPanEnabled(false);
        // Only the modal command takes the keyboard. The Move tool's controls
        // box is rebuilt on every refresh and must not pull focus from a text
        // field.
        if (!controls) {
            canvas_->setFocus();
        }
    }
    if (contentAware) {
        auto* timer = new QTimer(this);
        const QPointer<PictureView> target(v);
        timer->setInterval(25);
        connect(timer, &QTimer::timeout, this, [this, target, timer]() {
            if (target && target != view() && content_aware_active(*target)) {
                target->cancel_transform();
            }
            if (!target || target != view() || !content_aware_active(*target)) {
                timer->stop();
                timer->deleteLater();
                return;
            }
            if (content_aware_poll(*target)) {
                updateTransformOverlay(target);
                emit transformChanged();
                if (!content_aware_ready(*target) && !content_aware_pending(*target)) {
                    refused(QCoreApplication::translate("PicturaUi", "Content-Aware Scale preview could not be computed."));
                }
            }
        });
        timer->start();
    }
    emit transformChanged();
    return true;
}

bool ToolController::transformSessionActive() const
{
    PictureView* v = view();
    return v && v->transform_session_active();
}

bool ToolController::transformControlsSession() const
{
    // The idle box is a controls session with no Rust session; a handle gesture
    // mid-drag is one the Rust side marks. A promoted pending transform is
    // neither. One owner: `controlsIdle_` here, the flag over the bridge.
    PictureView* v = view();
    return controlsIdle_ || (v && transform_api::controlsSessionActive(*v));
}

void ToolController::updateTransformOverlay(PictureView* v)
{
    if (!canvas_ || !v) {
        return;
    }
    canvas_->setTransformQuad(transform_api::quad(*v).corners);
    if (content_aware_active(*v)) {
        content_aware_request(*v);
        canvas_->setTransformPivot(QPointF(transform_pivot_x(*v), transform_pivot_y(*v)),
                                   transform_show_pivot(*v));
        canvas_->updateTransformPreviewLayer(v->move_preview_layer(),
                                              QPointF(v->move_preview_x(), v->move_preview_y()));
        canvas_->setTransformPreview(1.0, 1.0, 0.0, 0.0, 0.0);
        return;
    }
    const bool warping = transform_warp_active(*v);
    const bool warpStored = transform_warp_stored(*v);
    // Warp mode has no reference point: the grid replaces the box.
    canvas_->setTransformPivot(QPointF(transform_pivot_x(*v), transform_pivot_y(*v)),
                               transform_show_pivot(*v) && !warping);
    if (path_transform_active(*v)) {
        if (ToolHandler* handler = registry_.forTool(active_)) {
            handler->onOptionsChanged(*this);
        }
        canvas_->setTransformWarp(warping ? transform_api::warpOverlay(*v)
                                          : transform_api::WarpOverlay());
        return;
    }
    if (transform_session_is_selection(*v)) {
        // No moving image: the box and the mapped border are the whole preview.
        canvas_->setTransformWarp(warping ? transform_api::warpOverlay(*v)
                                          : transform_api::WarpOverlay());
        canvas_->setTransformedSelectionPreview(transform_api::selectionContour(*v));
        return;
    }
    if (warpStored) {
        // The moving layer already carries the warp and the frame; it is a new
        // image after every re-warp, so the canvas must be handed the latest.
        canvas_->updateTransformPreviewLayer(v->move_preview_layer(),
                                             QPointF(v->move_preview_x(), v->move_preview_y()));
    }
    if (warping) {
        canvas_->setTransformWarp(transform_api::warpOverlay(*v));
    } else {
        canvas_->setTransformWarp(transform_api::WarpOverlay());
    }
    const transform_api::Matrix matrix = transform_api::previewLocalMatrix(*v);
    if (matrix.valid) {
        // A preview layer with a stored warp already carries the warp and frame,
        // so it is drawn whole (an empty source); otherwise sample the box.
        QRectF source;
        const QStringList parts = warpStored
            ? QStringList()
            : transform_session_rect(*v).split(QLatin1Char(' '));
        if (parts.size() == 4) {
            const double x = v->move_preview_x();
            const double y = v->move_preview_y();
            source = QRectF(parts[0].toDouble() - x, parts[1].toDouble() - y,
                            parts[2].toDouble() - parts[0].toDouble(),
                            parts[3].toDouble() - parts[1].toDouble());
        }
        canvas_->setTransformPreviewProjective(matrix.coefficients, source);
    } else {
        canvas_->setTransformPreview(1.0, 1.0, 0.0, 0.0, 0.0);
    }
}

bool ToolController::resolvePendingTransform()
{
    if (!transformPending()) {
        return true;
    }
    const bool puppet = puppetWarpActive();
    switch (transformPrompt_ ? transformPrompt_() : TransformDecision::DontApply) {
    case TransformDecision::Apply:
        if (puppet) {
            return commitPuppetWarp();
        }
        commitFreeTransform();
        return !transformPending();
    case TransformDecision::DontApply:
        if (puppet) {
            cancelPuppetWarp();
        } else {
            cancelFreeTransform();
        }
        return true;
    case TransformDecision::Cancel:
        return false;
    }
    return false;
}

void ToolController::updateTransformReadout(PictureView* v, const QPointF& imagePos)
{
    if (!canvas_) {
        return;
    }
    const double angle = v ? transform_drag_angle_degrees(*v) : std::nan("");
    if (std::isfinite(angle)) {
        canvas_->setDragSizeHint(QStringLiteral("∠: %1°").arg(angle, 0, 'f', 1),
                                 imagePos);
    } else {
        canvas_->clearDragSizeHint();
    }
}

QPointF ToolController::transformSnapPointer(const QPointF& imagePos)
{
    if (!transformSnap_) {
        return imagePos;
    }
    const SnapTargets& targets = snapTargets(transformSnapQuery_);
    const QPointF delta = imagePos - transformPressPos_;
    const bool pixelGrid = canvasPreferences().snapToPixelGrid;
    if (transformSnapHit_ == 9) {
        return transformPressPos_ + targets.snapOffset(transformStartBounds_, delta, pixelGrid);
    }
    const QPointF proposed = transformStartCorner_ + delta;
    return imagePos + (targets.snapPoint(proposed, pixelGrid) - proposed);
}

void ToolController::showTransformSnapLines(PictureView& v)
{
    if (!canvas_) {
        return;
    }
    // Lines only where the handle or box actually sits on a target: a clamp
    // that stopped a Distort corner short of one leaves no line for it.
    const ::rust::Vec<double> quad = transform_quad_extents(v);
    if (quad.size() < 8) {
        return;
    }
    const auto corner = [&quad](int i) {
        return QPointF(quad[2 * (i % 4)], quad[2 * (i % 4) + 1]);
    };
    const SnapTargets& targets = snapTargets(transformSnapQuery_);
    QList<SmartGuideLine> lines;
    if (transformSnapHit_ == 9) {
        QPolygonF box;
        for (int i = 0; i < 4; ++i) {
            box << corner(i);
        }
        const QRectF bounds = box.boundingRect();
        lines = targets.linesAt(bounds.topLeft());
        for (const SmartGuideLine& line : targets.linesAt(bounds.bottomRight())) {
            if (!lines.contains(line)) {
                lines.append(line);
            }
        }
    } else {
        const int hit = transformSnapHit_;
        lines = targets.linesAt(hit <= 3 ? corner(hit) : (corner(hit - 4) + corner(hit - 3)) / 2.0);
    }
    canvas_->setSmartGuides(lines, {});
}

void ToolController::setTransformCursor(const QPointF& imagePos)
{
    PictureView* v = view();
    if (!canvas_ || !v) {
        return;
    }
    // A drag keeps the cursor of the handle it grabbed, wherever the pointer goes.
    const int dragged = v->transform_drag_handle();
    const int hit = dragged >= 0
        ? dragged
        : v->transform_hit_test(imagePos.x(), imagePos.y(), canvas_->zoom());
    setHandleCursor(hit, imagePos, quadCentre(transform_api::quad(*v), imagePos));
}

bool ToolController::handleTransformPress(PictureView* v, const QPointF& imagePos,
                                          Qt::KeyboardModifiers mods)
{
    const double z = canvas_ ? canvas_->zoom() : 1.0;
    const int hit = v->transform_press(imagePos.x(), imagePos.y(), z,
                                       mods.testFlag(Qt::ShiftModifier),
                                       mods.testFlag(Qt::AltModifier));
    transformSnap_ = false;
    transformPressPos_ = imagePos;
    transformDragPos_ = imagePos;
    if (transformControlsSession() && (hit < 0 || hit == 9)) {
        // Inside or outside the Move tool's controls box: an ordinary Move
        // drag. Suspend the box for the drag; the release path brings it
        // back on the moved layer.
        v->transform_release();
        v->cancel_transform();
        if (canvas_) {
            canvas_->clearTransformPreview();
            canvas_->clearSmartGuides();
        }
        return false;
    }
    if (hit >= 0) {
        // Free Transform's transient projective gestures: Perspective wins on
        // Ctrl+Alt+Shift+corner, then the Ctrl+Shift side-handle skew, then the
        // Ctrl corner distort.
        const bool ctrlDown = mods.testFlag(Qt::ControlModifier);
        const bool shiftDown = mods.testFlag(Qt::ShiftModifier);
        const bool altDown = mods.testFlag(Qt::AltModifier);
        if (hit <= 3 && ctrlDown && altDown && shiftDown) {
            transform_begin_free_perspective(*v);
        } else if (hit >= 4 && hit <= 7 && ctrlDown && shiftDown) {
            transform_begin_free_skew(*v);
        } else if (hit <= 3 && ctrlDown) {
            transform_begin_free_distort(*v);
        }
        // View > Snap: a corner or side handle snaps by where it was grabbed, a
        // move by the box's bounds; a rotation (8) does not snap.
        const ::rust::Vec<double> quad = transform_quad_extents(*v);
        if ((hit <= 7 || hit == 9) && quad.size() >= 8) {
            transformSnapQuery_ = SnapQuery{};
            transformSnapQuery_.excludeLayers = move_group_paths(*v);
            const auto corner = [&quad](int i) {
                return QPointF(quad[2 * (i % 4)], quad[2 * (i % 4) + 1]);
            };
            QPolygonF box;
            for (int i = 0; i < 4; ++i) {
                box << corner(i);
            }
            transformSnapHit_ = hit;
            transformStartCorner_ = hit <= 3 ? corner(hit) : (corner(hit - 4) + corner(hit - 3)) / 2.0;
            transformStartBounds_ = box.boundingRect();
            transformSnap_ = canvasPreferences().snapToPixelGrid
                || !snapTargets(transformSnapQuery_).empty();
        }
        updateTransformOverlay(v);
        setTransformCursor(imagePos);
        emit transformChanged();
    }
    return true;
}

void ToolController::dragTransform(PictureView& v, const QPointF& imagePos,
                                   Qt::KeyboardModifiers mods)
{
    transformDragPos_ = imagePos;
    const QPointF pointer = transformSnapPointer(imagePos);
    v.transform_move(pointer.x(), pointer.y(), canvas_->zoom(), mods.testFlag(Qt::ShiftModifier),
                     mods.testFlag(Qt::AltModifier));
    if (transformSnap_) {
        showTransformSnapLines(v);
    }
    updateTransformOverlay(&v);
    updateTransformReadout(&v, imagePos);
    setGestureReadout(GestureReadout::transform());
    emit transformChanged();
}

void ToolController::releaseTransformHandle(PictureView& v)
{
    const bool rotated = v.transform_drag_handle() == kRotateHandle && !transform_warp_active(v);
    v.transform_release();
    if (rotated && canvasPreferences().snapToPixelGrid) {
        alignBoxToPixels(v);
        updateTransformOverlay(&v);
        emit transformChanged();
    }
}

void ToolController::setHandleCursor(int hit, const QPointF& imagePos, const QPointF& centre)
{
    switch (hit) {
    case 0:
    case 2:
        canvas_->setCursor(pictura::cursor(Qt::SizeFDiagCursor));
        break;
    case 1:
    case 3:
        canvas_->setCursor(pictura::cursor(Qt::SizeBDiagCursor));
        break;
    case 4:
    case 6:
        canvas_->setCursor(pictura::cursor(Qt::SizeVerCursor));
        break;
    case 5:
    case 7:
        canvas_->setCursor(pictura::cursor(Qt::SizeHorCursor));
        break;
    case 9: {
        PictureView* v = view();
        canvas_->setCursor(
            pictura::cursor(v && v->transform_drag_handle() >= 0 ? Qt::ClosedHandCursor
                           : Qt::OpenHandCursor));
        break;
    }
    case kPivotHandle:
        canvas_->setCursor(pictura::cursor(Qt::SizeAllCursor));
        break;
    case kRotateHandle:
        // In widget space, so a turned view (Rotate View) turns the arrow too.
        canvas_->setCursor(
            rotateCursor(canvas_->imageToWidget(centre), canvas_->imageToWidget(imagePos)));
        break;
    default:
        canvas_->setCursor(pictura::cursor(Qt::ArrowCursor));
        break;
    }
}

void ToolController::commitFreeTransform()
{
    PictureView* v = view();
    if (!v || !v->transform_session_active()) {
        return;
    }
    if (content_aware_active(*v)) {
        content_aware_request(*v);
        if (!content_aware_ready(*v)) {
            return;
        }
        const bool committed = content_aware_commit(*v);
        if (committed) {
            resetTransformUi(true);
        }
        return;
    }
    transform_set_controls(*v, false);
    pathTransformCommitInProgress_ = path_transform_active(*v);
    const bool committed = runTransformCommit(canvas_ ? canvas_->window() : nullptr, *v);
    pathTransformCommitInProgress_ = false;
    if (!committed && v->transform_session_active()) {
        // Cancelled from the progress window: the transform ends, as Esc ends it.
        v->cancel_transform();
    }
    transformSnap_ = false;
    resetTransformUi(committed);
    if (edit_refused_for_memory()) {
        refused(transformMemoryRefusalMessage());
    }
}

// A Move tool controls gesture that changed the target becomes a pending Free
// Transform session on release: the idle box gives way to the session overlay
// with its reference point, and the options bar switches to the transform page
// with Confirm/Reject. The session is not committed here.
void ToolController::promoteControlsTransform(PictureView& v)
{
    transform_set_controls(v, false);
    transform_set_show_pivot(v, true);
    updateTransformOverlay(&v);
    if (canvas_) {
        canvas_->setFocus();
    }
    emit transformChanged();
}

void ToolController::cancelFreeTransform()
{
    PictureView* v = view();
    if (!v || !v->transform_session_active()) {
        return;
    }
    transform_set_controls(*v, false);
    v->cancel_transform();
    transformSnap_ = false;
    resetTransformUi();
}

void ToolController::resetTransformUi(bool keepPreview)
{
    transformSnap_ = false;
    clearControlsBox();
    if (canvas_) {
        canvas_->clearSelectionPreview();
        if (keepPreview) {
            canvas_->endTransformOverlay();
        } else {
            canvas_->clearTransformPreview();
        }
        canvas_->clearSmartGuides();
    }
    applyToolPolicy();
    if (active_ == ToolId::PathSelection || active_ == ToolId::DirectSelection) {
        if (ToolHandler* handler = registry_.forTool(active_)) {
            handler->onOptionsChanged(*this);
        }
    }
    emit transformChanged();
}

// The Move tool's `Show Transform Controls` box. Idle, it is only drawn: the
// box round the active layer's content (`controls_box_extents`), the layer
// untouched, so filters and other edits see its full extent. A press on one of
// its handles starts a Free Transform session for that gesture; releasing a
// changed gesture promotes it to pending with the transform page up, while an
// identity gesture returns to the idle box (`handleReleased`). With a
// selection the box hugs what a handle gesture transforms, as CS6 draws it:
// the selected pixels it would lift, or the whole layer when the selection
// reaches every pixel the layer shows (#1778). Hidden for any other tool, an
// unchecked box, or an untransformable layer; rebuilt when the target layer,
// its rect, the selection's bounds, or the history step changed.
void ToolController::syncTransformControls()
{
    if (puppetWarpActive()) {
        return;
    }
    PictureView* v = view();
    if (!v) {
        clearControlsBox();
        return;
    }
    // A modal (Ctrl+T) session owns the overlay; never touch it here.
    if (v->transform_session_active() && !transformControlsSession()) {
        return;
    }
    // A gesture in progress keeps its session until the release applies it.
    if (transformControlsSession() && v->transform_session_active()) {
        return;
    }
    const bool want = active_ == ToolId::Move && move_->get().showTransformControls;
    const QString active = layer_selection_anchor(*v);
    const QRectF selection = selectionBounds(v);
    // The content and selection scans run only when the layer, its rect, the
    // selection, or the history step changed; a refresh or a press on an
    // unchanged box reuses the last one.
    const QString key = want && !active.isEmpty()
        ? QStringLiteral("%1 %2 %3 %4 %5 %6")
              .arg(active, transform_api::layerRect(*v, active).toString())
              .arg(v->history_index())
              .arg(layers_api::rowForPath(*v, active).visible ? 1 : 0)
              .arg(layer_link_key(*v, active))
              .arg(QStringLiteral("%1,%2,%3,%4")
                       .arg(selection.x())
                       .arg(selection.y())
                       .arg(selection.width())
                       .arg(selection.height()))
        : QString();
    if (controlsIdle_ && !key.isEmpty() && key == controlsKey_) {
        return;
    }
    const ::rust::Vec<int32_t> box = !key.isEmpty() && v->layer_can_free_transform(active)
        ? controls_box_extents(*v, active)
        : ::rust::Vec<int32_t>();
    if (box.size() != 4) {
        if (transformControlsSession()) {
            clearControlsBox();
            emit transformChanged();
        }
        return;
    }
    const bool was = transformControlsSession();
    controlsIdle_ = true;
    controlsPath_ = active;
    controlsKey_ = key;
    controlsBox_ = QRect(QPoint(box[0], box[1]), QPoint(box[2] - 1, box[3] - 1));
    if (canvas_) {
        canvas_->setControlsBox(QPolygonF(QRectF(QPointF(box[0], box[1]), QPointF(box[2], box[3]))));
    }
    if (!was) {
        emit transformChanged();
    }
}

int ToolController::controlsHit(const QPointF& imagePos) const
{
    return controls_box_hit_test(controlsBox_.left(), controlsBox_.top(), controlsBox_.right() + 1,
                                 controlsBox_.bottom() + 1, imagePos.x(), imagePos.y(),
                                 canvas_ ? canvas_->zoom() : 1.0);
}

void ToolController::clearControlsBox()
{
    controlsIdle_ = false;
    controlsKey_.clear();
    if (canvas_) {
        canvas_->setControlsBox(QPolygonF());
    }
}

bool ToolController::beginControlsGesture(PictureView* v)
{
    clearControlsBox();
    if (!beginTransformImpl(controlsPath_, QString(), true)) {
        return false;
    }
    // CS6's controls box has no reference point (that is the modal command's).
    transform_set_show_pivot(*v, false);
    updateTransformOverlay(v);
    return true;
}

bool ToolController::setTransformPivot(double x, double y)
{
    PictureView* v = view();
    if (!v || !transform_set_pivot(*v, x, y)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformPosition(double x, double y)
{
    PictureView* v = view();
    if (!v || !transform_set_position(*v, x, y)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformPivotPreset(int anchor)
{
    PictureView* v = view();
    if (!v || !transform_set_pivot_preset(*v, anchor)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

void ToolController::setTransformShowPivot(bool on)
{
    PictureView* v = view();
    if (!v) {
        return;
    }
    transform_set_show_pivot(*v, on);
    updateTransformOverlay(v);
    emit transformChanged();
}

bool ToolController::setTransformWidth(double pct, bool link)
{
    PictureView* v = view();
    if (!v || !transform_set_width(*v, pct, link)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformHeight(double pct, bool link)
{
    PictureView* v = view();
    if (!v || !transform_set_height(*v, pct, link)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformAngle(double degrees)
{
    PictureView* v = view();
    if (!v || content_aware_active(*v) || !transform_set_angle(*v, degrees)) {
        return false;
    }
    if (canvasPreferences().snapToPixelGrid) {
        alignBoxToPixels(*v);
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformSkew(double hDegrees, double vDegrees)
{
    PictureView* v = view();
    if (!v || content_aware_active(*v) || !transform_set_skew(*v, hDegrees, vDegrees)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformInterpolation(const QString& id)
{
    PictureView* v = view();
    if (!v || !transform_set_interpolation(*v, id)) {
        return false;
    }
    emit transformChanged();
    return true;
}

bool ToolController::beginWarp(const QString& path)
{
    if (!transformSessionActive() && !beginFreeTransform(path)) {
        return false;
    }
    return enterTransformWarp();
}

bool ToolController::enterTransformWarp()
{
    PictureView* v = view();
    if (!v || content_aware_active(*v) || !transform_enter_warp(*v)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::leaveTransformWarp()
{
    PictureView* v = view();
    if (!v || !transform_leave_warp(*v)) {
        return false;
    }
    if (canvas_ && !transform_session_is_selection(*v)) {
        canvas_->updateTransformPreviewLayer(v->move_preview_layer(),
                                             QPointF(v->move_preview_x(), v->move_preview_y()));
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformWarpStyle(const QString& id)
{
    PictureView* v = view();
    if (!v || !transform_set_warp_style(*v, id)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformWarpValues(double bend, double hDistort, double vDistort)
{
    PictureView* v = view();
    if (!v || !transform_set_warp_values(*v, bend, hDistort, vDistort)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

bool ToolController::setTransformWarpVertical(bool vertical)
{
    PictureView* v = view();
    if (!v || !transform_set_warp_vertical(*v, vertical)) {
        return false;
    }
    updateTransformOverlay(v);
    emit transformChanged();
    return true;
}

QString transformMemoryRefusalMessage()
{
    const auto limit = memoryLimitRefusal();
    const QString memory = limit
        ? QObject::tr("Could not transform: Kooka Pictura's Memory Usage limit (%1 % of memory, "
                      "%2) is reached. Make the result smaller, or raise Memory Usage in Edit > "
                      "Preferences > Performance, then try again.")
              .arg(limit->percent)
              .arg(limit->ceiling)
        : QObject::tr("Could not transform: not enough memory. Make the result smaller, close "
                      "other documents, or free memory and try again.");
    const QString scratchFull = QObject::tr("Could not transform: the scratch disks are full. Free "
                                            "space on the scratch disks, then try again.");
    const QString unreadable = QObject::tr("Could not transform: image data could not be read back "
                                           "from the scratch disk. Check the scratch disks, then "
                                           "try again.");
    const QString message = refusalMessage(last_refusal(), memory, scratchFull, unreadable);
    return message.isEmpty() ? memory : message;
}

} // namespace pictura
