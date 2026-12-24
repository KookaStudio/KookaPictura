#include "vp_canvas.h"
#include "icons.h"
#include "theme.h"
#include "filter_workspace_profile.h"

#include <QtCore/QTimer>
#include <QtCore/QCoreApplication>

#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QPolygonF>
#include <QtGui/QWheelEvent>

#include <algorithm>
#include <cmath>
#include <vector>
#include <utility>

#include "api/filters_bridge.h"

namespace pictura {

namespace {

constexpr double kMinZoom = 0.0625;
constexpr double kMaxZoom = 16.0;
// How much ground stays between a panned picture and the frame edge.
constexpr double kMargin = 24.0;
// How near (screen pixels) a click must be to pick a node.
constexpr double kHit = 5.0;
// Half a node square's side, screen pixels.
constexpr double kNode = 3.0;

QList<QPointF> pointsFrom(const ::rust::Vec<double>& flat)
{
    QList<QPointF> points;
    for (size_t i = 0; i + 1 < flat.size(); i += 2) {
        points.append(QPointF(flat[i], flat[i + 1]));
    }
    return points;
}

} // namespace

VpCanvas::VpCanvas(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("vpCanvas"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    QPalette surround = palette();
    surround.setColor(QPalette::Window, Theme::tokenColor(QStringLiteral("surface-recessed")));
    setPalette(surround);
    setMinimumSize(320, 240);
    auto* timer = new QTimer(this);
    timer->setObjectName(QStringLiteral("vpPreviewTimer"));
    constexpr int frameInterval = 16;
    connect(timer, &QTimer::timeout, this, [this, timer] {
        if (!previewActive_ || floatEditPending_) {
            if (timer->interval() != frameInterval) { timer->setInterval(frameInterval); }
            return;
        }
        advancePlanes();
        bool capturing;
        if (FilterWorkspaceCancellation::armed() && vp_preview_capture_pending_for_test()) {
            const FilterWorkspaceStage profile("vp-preview-capture", 1);
            capturing = vp_preview_poll();
        } else {
            capturing = vp_preview_poll();
        }
        // Yield to input between copy batches without waiting a whole display frame.
        const int interval = capturing ? 1 : frameInterval;
        if (timer->interval() != interval) { timer->setInterval(interval); }
        const auto publishFrame = [this](QImage frame) {
            if (!vp_preview_present()) {
                VpPreviewMerge::retireImage(std::move(frame));
                return;
            }
            FilterWorkspaceStage profile("vp-preview-publish", 1);
            VpPreviewMerge::retireImage(std::move(view_));
            view_ = std::move(frame);
            previewPending_ = false;
            previewFailed_ = false;
            profile.finish();
            advancePlanes();
            update();
        };
        if ((!planesPending_ || nextPlane_ == planeCount_) && previewMerge_.finished()) {
            bool failed = false;
            QImage merged = previewMerge_.take(&failed);
            if (failed) {
                previewFailed_ = true;
                if (notice) { notice(tr("Preview unavailable")); }
            } else if (!merged.isNull()) {
                publishFrame(std::move(merged));
            }
            mergingRect_ = QRect();
        }
        if ((!planesPending_ || nextPlane_ == planeCount_) && !pausePreviewTake_ && !previewMerge_.busy() && VpPreviewMerge::readyForMerge() && vp_preview_ready()) {
            QImage patch = vp_preview_take();
            const ::rust::Vec<int32_t> rect = vp_preview_taken_rect();
            if (!patch.isNull() && rect.size() == 4) {
                const QRect area(rect[0], rect[1], rect[2], rect[3]);
                const QRect full(0, 0, docWidth_, docHeight_);
                if (area == full) {
                    publishFrame(std::move(patch));
                } else if (!view_.isNull() && previewMerge_.start(view_, patch, area)) {
                    mergingRect_ = area;
                } else {
                    VpPreviewMerge::retireImage(std::move(patch));
                    previewFailed_ = true;
                    if (notice) { notice(tr("Preview unavailable")); }
                }
            }
        }
        if (vp_preview_failed() && !previewFailed_) {
            previewFailed_ = true;
            if (notice) { notice(tr("Preview unavailable")); }
        }
    });
    timer->start(frameInterval);
    updateCursor();
}

VpCanvas::~VpCanvas() { cancelPreview(); }

void VpCanvas::reload()
{
    previewActive_ = true;
    const ::rust::Vec<int32_t> dims = vp_geometry();
    if (dims.size() == 2) {
        docWidth_ = dims[0];
        docHeight_ = dims[1];
    }
    view_ = QImage();
    previewPending_ = false;
    previewFailed_ = false;
    placed_ = width() > 0 && height() > 0;
    refreshAll();
    fitInView();
}

void VpCanvas::syncView()
{
    const ::rust::Vec<int32_t> dirty = vp_view_dirty();
    if (dirty.size() != 4) { return; }
    QRect area(dirty[0], dirty[1], dirty[2], dirty[3]);
    if (previewMerge_.busy()) {
        previewMerge_.cancel();
        area = area.united(mergingRect_);
    }
    previewPending_ = vp_preview_request(area.x(), area.y(), area.width(), area.height());
    previewFailed_ = !previewPending_;
    if (previewFailed_ && notice) { notice(tr("Preview unavailable")); }
}

void VpCanvas::cancelPreview()
{
    previewActive_ = false;
    floatEditPending_ = false;
    floatMarqueePending_ = false;
    replayingFloatInput_ = false;
    deferredZoomRelease_ = false;
    floatPress_.reset();
    floatInput_.clear();
    drag_ = Drag::None;
    spaceHeld_ = false;
    if (heldZoom_ != 0.0) {
        zoom_ = std::exchange(heldZoom_, 0.0);
        clampOffset();
    }
    planesPending_ = false;
    pendingDelete_ = -1;
    retirePlanes(std::move(pendingPlanes_));
    retirePlanes(std::move(planes_));
    previewMerge_.retire();
    VpPreviewMerge::retireImage(std::move(view_));
    previewPending_ = false;
}

void VpCanvas::flushPendingDelete(bool refresh)
{
    const int toDelete = std::exchange(pendingDelete_, -1);
    if (toDelete >= 0 && vp_active() == toDelete && vp_delete_active() && refresh) { changed(); }
}

void VpCanvas::changed(bool geometryChanged)
{
    refreshAll(geometryChanged);
    if (planesChanged) {
        planesChanged();
    }
}

void VpCanvas::refreshAll(bool geometryChanged)
{
    planeInputBlocked_ = planeInputBlocked_ || geometryChanged;
    retirePlanes(std::move(pendingPlanes_));
    nextPlane_ = 0;
    planeCount_ = vp_plane_count();
    planesPending_ = true;
    pendingActive_ = vp_active();
    pendingFloatOutline_ = pointsFrom(vp_float_outline());
    pendingMarqueeOutline_ = pointsFrom(vp_marquee_outline());
    pendingFloatCorners_ = pointsFrom(vp_float_corners());
    syncView();
    update();
}

std::list<QList<VpCanvas::Plane>>& VpCanvas::retiredPlaneLists()
{
    static auto* lists = new std::list<QList<Plane>>();
    return *lists;
}

void VpCanvas::retirePlanes(QList<Plane> planes)
{
    if (planes.isEmpty()) { return; }
    auto& lists = retiredPlaneLists();
    const bool schedule = lists.empty();
    lists.push_back(std::move(planes));
    if (schedule) { QTimer::singleShot(0, QCoreApplication::instance(), [] { reapPlanes(); }); }
}

void VpCanvas::reapPlanes()
{
    auto& lists = retiredPlaneLists();
    int retired = 0;
    while (retired < 8 && !lists.empty()) {
        auto& list = lists.front();
        if (!list.isEmpty()) { list.removeLast(); ++retired; }
        if (list.isEmpty()) { lists.pop_front(); }
    }
    if (!lists.empty()) { QTimer::singleShot(16, QCoreApplication::instance(), [] { reapPlanes(); }); }
}

void VpCanvas::advancePlanes()
{
    if (!planesPending_) { return; }
    const int end = std::min(nextPlane_ + 4, planeCount_);
    FilterWorkspaceStage profile("vp-grid-prepare", end - nextPlane_);
    while (nextPlane_ < end) {
        const int i = nextPlane_++;
        Plane plane;
        plane.corners = pointsFrom(vp_plane_corners(i));
        plane.edgeNodes = pointsFrom(vp_plane_edge_nodes(i));
        plane.validity = vp_plane_validity(i);
        const ::rust::Vec<double> grid = vp_plane_grid_lines(i);
        for (size_t k = 0; k + 3 < grid.size(); k += 4) {
            plane.grid.append(QLineF(grid[k], grid[k + 1], grid[k + 2], grid[k + 3]));
        }
        pendingPlanes_.append(std::move(plane));
    }
    profile.finish();
    if (nextPlane_ == planeCount_ && !previewPending_ && !previewFailed_) {
        retirePlanes(std::move(planes_));
        planes_ = std::move(pendingPlanes_);
        active_ = pendingActive_;
        floatOutline_ = std::move(pendingFloatOutline_);
        marqueeOutline_ = std::move(pendingMarqueeOutline_);
        floatCorners_ = std::move(pendingFloatCorners_);
        planesPending_ = false;
        planeInputBlocked_ = false;
        floatMarqueePending_ = false;
        flushPendingDelete();
        update();
    }
}

void VpCanvas::setMode(Mode mode)
{
    if (mode != mode_) { floatMarqueePending_ = false; }
    mode_ = mode;
    if (mode != Mode::CreatePlane) {
        cancelPending();
    }
    updateCursor();
}

void VpCanvas::setShowEdges(bool on)
{
    showEdges_ = on;
    update();
}

void VpCanvas::setZoom(double zoom)
{
    zoomAbout(zoom, QPointF(width() / 2.0, height() / 2.0));
}

void VpCanvas::zoomBy(double factor)
{
    setZoom(zoom_ * factor);
}

void VpCanvas::fitInView(bool capAtActualPixels)
{
    if (docWidth_ <= 0 || docHeight_ <= 0) {
        return;
    }
    double fit = std::min((width() - 2 * kMargin) / docWidth_,
                          (height() - 2 * kMargin) / docHeight_);
    if (capAtActualPixels) { fit = std::min(fit, 1.0); }
    zoom_ = std::clamp(fit, kMinZoom, kMaxZoom);
    offset_ = QPointF((width() - docWidth_ * zoom_) / 2.0, (height() - docHeight_ * zoom_) / 2.0);
    viewChanged();
}

QPointF VpCanvas::toDocument(const QPointF& widget) const
{
    return (widget - offset_) / zoom_;
}

QPointF VpCanvas::toWidget(const QPointF& document) const
{
    return offset_ + document * zoom_;
}

void VpCanvas::cancelPending()
{
    pending_.clear();
    update();
}

QColor VpCanvas::validityColor(int validity)
{
    switch (validity) {
    case 1:
        return QColor(255, 0, 0);
    case 2:
        return QColor(255, 210, 0);
    default:
        return QColor(60, 110, 255);
    }
}

void VpCanvas::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Window));
    if (docWidth_ <= 0) {
        return;
    }
    const QRectF target(toWidget(QPointF(0, 0)), QSizeF(docWidth_ * zoom_, docHeight_ * zoom_));
    painter.setRenderHint(QPainter::SmoothPixmapTransform, zoom_ < 1.0);
    if (!view_.isNull()) {
        painter.drawImage(target, view_);
    }
    if (!showEdges_) {
        return;
    }

    painter.setRenderHint(QPainter::Antialiasing, true);
    auto pen = [](const QColor& color, double width) {
        QPen p(color, width);
        p.setCosmetic(true);
        return p;
    };
    auto widgetPolygon = [this](const QList<QPointF>& points) {
        QPolygonF polygon;
        for (const QPointF& p : points) {
            polygon << toWidget(p);
        }
        return polygon;
    };
    // Selections: a black-and-white dash, as the canvas's marching ants.
    auto dashed = [&](const QList<QPointF>& outline) {
        if (outline.size() < 2) {
            return;
        }
        const QPolygonF line = widgetPolygon(outline);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(pen(Qt::white, 1.0));
        painter.drawPolyline(line);
        QPen dash = pen(Qt::black, 1.0);
        dash.setDashPattern({4.0, 4.0});
        painter.setPen(dash);
        painter.drawPolyline(line);
    };
    FilterWorkspaceStage profile("vp-grid-draw", planes_.size());
    for (int i = 0; i < planes_.size(); ++i) {
        const Plane& plane = planes_.at(i);
        const QColor color = validityColor(plane.validity);
        QColor gridColor = color;
        gridColor.setAlpha(150);
        painter.setPen(pen(gridColor, 1.0));
        for (const QLineF& line : plane.grid) {
            painter.drawLine(QLineF(toWidget(line.p1()), toWidget(line.p2())));
        }
        painter.setPen(pen(color, i == active_ ? 2.0 : 1.0));
        painter.setBrush(Qt::NoBrush);
        painter.drawPolygon(widgetPolygon(plane.corners));
    }

    profile.finish();

    // Create Plane: the corners so far, and the next edge to the pointer.
    if (!pending_.isEmpty()) {
        QList<QPointF> chain = pending_;
        if (hovering_) {
            chain.append(toDocument(hover_));
        }
        int validity = 0;
        if (chain.size() == 4) {
            std::vector<double> flat;
            for (const QPointF& p : chain) {
                flat.push_back(p.x());
                flat.push_back(p.y());
            }
            validity = vp_quad_validity(::rust::Slice<const double>(flat.data(), flat.size()));
        }
        painter.setPen(pen(validityColor(validity), 1.0));
        const QPolygonF polygon = widgetPolygon(chain);
        if (chain.size() == 4) {
            painter.drawPolygon(polygon);
        } else {
            painter.drawPolyline(polygon);
        }
    }

    dashed(marqueeOutline_);
    dashed(floatOutline_);

    painter.setRenderHint(QPainter::Antialiasing, false);
    auto node = [&painter](const QPointF& at) {
        painter.setPen(QPen(Qt::black, 1.0));
        painter.setBrush(Qt::white);
        painter.drawRect(QRectF(at - QPointF(kNode, kNode), QSizeF(2 * kNode, 2 * kNode)));
    };
    if (active_ >= 0 && active_ < planes_.size()) {
        for (const QPointF& p : planes_.at(active_).corners) {
            node(toWidget(p));
        }
        for (const QPointF& p : planes_.at(active_).edgeNodes) {
            node(toWidget(p));
        }
    }
    for (const QPointF& p : pending_) {
        node(toWidget(p));
    }
    if (mode_ == Mode::Transform) {
        for (const QPointF& p : floatCorners_) {
            node(toWidget(p));
        }
    }
}

void VpCanvas::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (!placed_ && docWidth_ > 0) {
        placed_ = true;
        fitInView();
        return;
    }
    viewChanged();
}

bool VpCanvas::beginPlaneGesture(const QPointF& pos, Qt::KeyboardModifiers modifiers)
{
    const QPointF doc = toDocument(pos);
    FilterWorkspaceStage profile("vp-plane-hit");
    const ::rust::Vec<int32_t> hit = vp_hit(doc.x(), doc.y(), kHit / zoom_);
    profile.finish();
    const bool ctrl = modifiers & Qt::ControlModifier;
    const bool alt = modifiers & Qt::AltModifier;
    if (hit.size() != 3) {
        if (ctrl) {
            return false;
        }
        vp_set_active(-1);
        changed();
        return false;
    }
    const int plane = hit[0];
    const int part = hit[1];
    const int nodeIndex = hit[2];
    // Ctrl on an edge node tears off; Ctrl elsewhere walks overlapping planes.
    if (ctrl && part != 1) {
        FilterWorkspaceStage cycle("vp-plane-cycle");
        vp_cycle(doc.x(), doc.y());
        cycle.finish();
        changed();
        return false;
    }
    const int mode = ctrl ? 1 : (alt && part == 1 ? 2 : 0);
    FilterWorkspaceStage begin("vp-plane-press");
    const bool started = vp_drag_begin(plane, part, nodeIndex, mode, doc.x(), doc.y());
    begin.finish();
    changed();
    return started;
}

void VpCanvas::addCorner(const QPointF& document)
{
    pending_.append(document);
    if (pending_.size() == 4) {
        std::vector<double> flat;
        for (const QPointF& p : pending_) {
            flat.push_back(p.x());
            flat.push_back(p.y());
        }
        pending_.clear();
        vp_create(::rust::Slice<const double>(flat.data(), flat.size()));
        changed();
        if (planeCreated) {
            planeCreated();
        }
    }
    update();
}

bool VpCanvas::beginToolGesture(Mode mode, const QPointF& doc, Qt::KeyboardModifiers modifiers)
{
    const bool alt = modifiers & Qt::AltModifier;
    const bool ctrl = modifiers & Qt::ControlModifier;
    const FilterWorkspaceStage profile("vp-tool-press", static_cast<int>(mode), "tool");
    switch (mode) {
    case Mode::Marquee:
        return vp_marquee_press(doc.x(), doc.y(), alt, ctrl);
    case Mode::Transform:
        return vp_transform_press(doc.x(), doc.y(), kHit / zoom_);
    case Mode::Stamp:
        if (alt) {
            if (!vp_stamp_source(doc.x(), doc.y()) && notice) {
                notice(tr("Alt-click inside a plane to set the source."));
            }
            return false;
        }
        if (!vp_has_stamp_source()) {
            if (notice) {
                notice(tr("Alt-click inside a plane to set the source first."));
            }
            return false;
        }
        return vp_stroke_press(false, doc.x(), doc.y());
    case Mode::Brush:
        return vp_stroke_press(true, doc.x(), doc.y());
    default:
        return false;
    }
}

void VpCanvas::mousePressEvent(QMouseEvent* event)
{
    if (floatEditPending_ || replayingFloatInput_) {
        queueFloatPress(event, false);
        return;
    }
    setFocus(Qt::MouseFocusReason);
    const QPointF pos = event->position();
    const Mode mode = event->button() == Qt::MiddleButton ? Mode::Hand : effectiveMode();
    if (mode == Mode::Hand) {
        drag_ = Drag::Pan;
        pressWidget_ = pos;
        panOffset_ = offset_;
        setCursor(pictura::cursor(Qt::ClosedHandCursor));
        return;
    }
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (planesPending_ && mode != Mode::Zoom && !(floatMarqueePending_ && mode == Mode::Marquee) &&
        (planeInputBlocked_ || (mode != Mode::Brush && mode != Mode::Stamp))) { return; }
    const QPointF doc = toDocument(pos);
    switch (mode) {
    case Mode::Zoom:
        zoomAbout(zoom_ * ((event->modifiers() & Qt::AltModifier) ? 0.5 : 2.0), pos);
        return;
    case Mode::EditPlane:
        if (beginPlaneGesture(pos, event->modifiers())) {
            drag_ = Drag::Plane;
        }
        return;
    case Mode::CreatePlane: {
        // Existing nodes still drag while no corner is pending.
        if (pending_.isEmpty()) {
            FilterWorkspaceStage profile("vp-plane-hit");
            const ::rust::Vec<int32_t> hit = vp_hit(doc.x(), doc.y(), kHit / zoom_);
            profile.finish();
            if (hit.size() == 3 && hit[1] != 2) {
                if (beginPlaneGesture(pos, event->modifiers())) {
                    drag_ = Drag::Plane;
                }
                return;
            }
        }
        addCorner(doc);
        return;
    }
    case Mode::Eyedropper: {
        FilterWorkspaceStage profile("vp-eyedropper");
        const ::rust::Vec<int32_t> rgb = vp_sample(doc.x(), doc.y());
        profile.finish();
        if (rgb.size() == 3 && colourPicked) {
            colourPicked(QColor(rgb[0], rgb[1], rgb[2]));
        }
        return;
    }
    case Mode::Marquee:
    case Mode::Transform:
    case Mode::Stamp:
    case Mode::Brush:
        if (deferFloatGesture(mode, doc, event->modifiers())) {
            return;
        }
        if (beginToolGesture(mode, doc, event->modifiers())) {
            drag_ = Drag::Tool;
            dragMode_ = mode;
        }
        changed(mode != Mode::Brush && mode != Mode::Stamp);
        return;
    case Mode::Hand:
        return;
    }
}

void VpCanvas::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (floatEditPending_ || replayingFloatInput_) {
        queueFloatPress(event, true);
        return;
    }
    if (planesPending_ && !(floatMarqueePending_ && effectiveMode() == Mode::Marquee)) {
        if (effectiveMode() == Mode::Brush || effectiveMode() == Mode::Stamp) { mousePressEvent(event); }
        return;
    }
    if (effectiveMode() == Mode::Marquee && event->button() == Qt::LeftButton) {
        const QPointF doc = toDocument(event->position());
        FilterWorkspaceStage profile("vp-select-plane");
        vp_select_plane(doc.x(), doc.y());
        profile.finish();
        changed();
        return;
    }
    mousePressEvent(event);
}

void VpCanvas::mouseMoveEvent(QMouseEvent* event)
{
    const QPointF pos = event->position();
    hover_ = pos;
    hovering_ = true;
    const QPointF doc = toDocument(pos);
    const bool shift = event->modifiers() & Qt::ShiftModifier;
    if (floatEditPending_ || replayingFloatInput_) {
        if (event->buttons().testFlag(Qt::LeftButton) && acceptsFloatInput()) {
            floatInput_.append(FloatInput{FloatInput::Move, doc, event->modifiers()});
        }
        return;
    }
    switch (drag_) {
    case Drag::Pan:
        offset_ = panOffset_ + (pos - pressWidget_);
        viewChanged();
        return;
    case Drag::Plane: {
        FilterWorkspaceStage profile("vp-plane-drag");
        vp_drag_to(doc.x(), doc.y());
        profile.finish();
        changed();
        return;
    }
    case Drag::Tool:
        moveToolGesture(doc, shift);
        return;
    case Drag::None:
        if (!pending_.isEmpty()) {
            update();
        }
        return;
    }
}

void VpCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (floatEditPending_ || replayingFloatInput_) {
        if (event->button() == Qt::LeftButton && acceptsFloatInput()) {
            floatInput_.append(FloatInput{FloatInput::Release, {}, {}});
        }
        return;
    }
    finishDrag();
}

void VpCanvas::finishDrag()
{
    if (drag_ == Drag::Plane) {
        vp_drag_end();
        changed();
    } else if (drag_ == Drag::Tool) {
        releaseToolGesture();
    }
    drag_ = Drag::None;
    updateCursor();
}

void VpCanvas::wheelEvent(QWheelEvent* event)
{
    if (floatEditPending_ || replayingFloatInput_) { return; }
    const QPoint delta = event->angleDelta();
    if (event->modifiers() & Qt::ControlModifier) {
        zoomAbout(zoom_ * (delta.y() > 0 ? 1.25 : 0.8), event->position());
    } else {
        const bool sideways = event->modifiers() & Qt::ShiftModifier;
        offset_ += sideways ? QPointF(delta.y() / 2.0, 0) : QPointF(delta.x() / 2.0, delta.y() / 2.0);
        viewChanged();
    }
    event->accept();
}

void VpCanvas::keyPressEvent(QKeyEvent* event)
{
    if (floatEditPending_ || replayingFloatInput_) {
        QWidget::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
    case Qt::Key_Space:
        if (!event->isAutoRepeat()) {
            spaceHeld_ = true;
            updateCursor();
        }
        return;
    case Qt::Key_X:
        // Hold X to look closer about the pointer.
        if (!event->isAutoRepeat() && heldZoom_ == 0.0 && event->modifiers() == Qt::NoModifier) {
            heldZoom_ = zoom_;
            const QPointF at = hovering_ ? hover_ : QPointF(width() / 2.0, height() / 2.0);
            zoomAbout(zoom_ * 2.0, at);
        }
        return;
    case Qt::Key_Backspace:
        if (!pending_.isEmpty()) {
            pending_.removeLast();
            update();
            return;
        }
        [[fallthrough]];
    case Qt::Key_Delete:
        if (planesPending_) { pendingDelete_ = vp_active(); return; }
        if (vp_delete_active()) {
            changed();
        }
        return;
    case Qt::Key_Escape:
        if (!pending_.isEmpty()) {
            cancelPending();
            return;
        }
        break;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

void VpCanvas::keyReleaseEvent(QKeyEvent* event)
{
    if (event->isAutoRepeat()) {
        QWidget::keyReleaseEvent(event);
        return;
    }
    if (floatEditPending_ || replayingFloatInput_) {
        if (event->key() == Qt::Key_X && heldZoom_ != 0.0) {
            deferredZoomRelease_ = true;
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Space) { spaceHeld_ = false; }
        QWidget::keyReleaseEvent(event);
        return;
    }
    if (event->key() == Qt::Key_Space) {
        spaceHeld_ = false;
        updateCursor();
        return;
    }
    if (event->key() == Qt::Key_X && heldZoom_ != 0.0) {
        restoreTemporaryZoom();
        return;
    }
    QWidget::keyReleaseEvent(event);
}

void VpCanvas::restoreTemporaryZoom()
{
    const double back = std::exchange(heldZoom_, 0.0);
    const QPointF at = hovering_ ? hover_ : QPointF(width() / 2.0, height() / 2.0);
    zoomAbout(back, at);
}

VpCanvas::Mode VpCanvas::effectiveMode() const
{
    return spaceHeld_ ? Mode::Hand : mode_;
}

void VpCanvas::updateCursor()
{
    switch (effectiveMode()) {
    case Mode::Hand:
        setCursor(pictura::cursor(Qt::OpenHandCursor));
        break;
    case Mode::EditPlane:
        setCursor(pictura::cursor(Qt::ArrowCursor));
        break;
    case Mode::Transform:
        setCursor(pictura::cursor(Qt::SizeAllCursor));
        break;
    case Mode::Zoom:
    case Mode::CreatePlane:
    case Mode::Marquee:
    case Mode::Stamp:
    case Mode::Brush:
    case Mode::Eyedropper:
        setCursor(pictura::cursor(Qt::CrossCursor));
        break;
    }
}

void VpCanvas::zoomAbout(double zoom, const QPointF& anchor)
{
    const double next = std::clamp(zoom, kMinZoom, kMaxZoom);
    const QPointF doc = toDocument(anchor);
    zoom_ = next;
    offset_ = anchor - doc * zoom_;
    viewChanged();
}

void VpCanvas::viewChanged()
{
    clampOffset();
    update();
    if (zoomChanged) {
        zoomChanged();
    }
}

void VpCanvas::clampOffset()
{
    const double w = docWidth_ * zoom_;
    const double h = docHeight_ * zoom_;
    auto clampAxis = [](double offset, double extent, double frame) {
        if (extent <= frame - 2 * kMargin) {
            return (frame - extent) / 2.0;
        }
        return std::clamp(offset, frame - extent - kMargin, kMargin);
    };
    offset_ = QPointF(clampAxis(offset_.x(), w, width()), clampAxis(offset_.y(), h, height()));
}

} // namespace pictura

#include "moc_vp_canvas.cpp"
