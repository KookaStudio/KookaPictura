#include "awa_canvas.h"
#include "icons.h"
#include "filter_workspace_profile.h"
#include <QtCore/QCoreApplication>
#include <QtCore/QTimer>

#include <QtGui/QAction>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QTransform>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QMenu>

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
// How near (screen pixels) a click must be to pick a constraint or handle.
constexpr double kHit = 5.0;

// The Zoom tool menu's levels in CS6's groups; 0 separates.
constexpr double kZoomLevels[] = {0.0625, 0.125, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0,
                                  1.0,    0,     2.0,  3.0,       4.0, 6.0,       8.0,
                                  10.0,   12.0,  16.0};

// Flattened `x, y` pairs, a NaN pair ending each polyline.
QPainterPath pathFrom(const ::rust::Vec<double>& points)
{
    QPainterPath path;
    bool start = true;
    for (size_t i = 0; i + 1 < points.size(); i += 2) {
        if (std::isnan(points[i])) {
            start = true;
            continue;
        }
        const QPointF p(points[i], points[i + 1]);
        if (start) {
            path.moveTo(p);
            start = false;
        } else {
            path.lineTo(p);
        }
    }
    return path;
}

double distance(const QPointF& a, const QPointF& b)
{
    return std::hypot(a.x() - b.x(), a.y() - b.y());
}

} // namespace

AwaCanvas::AwaCanvas(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("awaCanvas"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(320, 240);
    auto* timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this] {
        if (!active_) { return; }
        awa_workspace_poll();
        if (processSelection()) { return; }
        if (hoverHit_ != 0 && awa_hit_status(hoverHit_) != 0) {
            const int status = awa_hit_status(hoverHit_);
            const ::rust::Vec<double> point = awa_hit_take(hoverHit_);
            hoverHit_ = 0;
            hoverLayerValid_ = status == 1 && point.size() == 2;
            if (hoverLayerValid_) { hoverLayer_ = QPointF(point[0], point[1]); }
            update();
        }
        if (polygonHit_ != 0 && awa_hit_status(polygonHit_) != 0) {
            const int status = awa_hit_status(polygonHit_);
            const ::rust::Vec<double> point = awa_hit_take(polygonHit_);
            polygonHit_ = 0;
            if (status == 1 && point.size() == 2) {
                corners_.append(QPointF(point[0], point[1]));
                cornerDisplay_.append(polygonHitDisplay_);
            } else if (status < 0) {
                inputFailed_ = true;
                polygonClicks_.clear();
                pendingAccept_ = {};
                setToolTip(tr("Unable to map the selected point"));
            }
            processPolygonClicks();
            update();
            if (!hasPendingInput() && pendingAccept_) {
                auto accept = std::move(pendingAccept_);
                pendingAccept_ = {};
                accept();
                return;
            }
        }
        if (lineHit_ != 0 && awa_hit_status(lineHit_) != 0) {
            const int status = awa_hit_status(lineHit_);
            const ::rust::Vec<double> point = awa_hit_take(lineHit_);
            lineHit_ = 0;
            if (lineHitStart_) {
                lineStartPending_ = false;
                if (status == 1 && point.size() == 2) {
                    lineStart_ = QPointF(point[0], point[1]);
                    lineEnd_ = lineStart_;
                    if (lineQueued_) {
                        const QPointF display = lineQueuedDisplay_;
                        const bool final = lineQueuedFinal_;
                        lineQueued_ = false;
                        requestLineHit(display, false, final);
                    }
                } else {
                    drag_ = Drag::None;
                    lineQueued_ = false;
                    if (status < 0) {
                        inputFailed_ = true;
                        pendingAccept_ = {};
                        setToolTip(tr("Unable to map the selected point"));
                    }
                }
            } else {
                lineEndValid_ = status == 1 && point.size() == 2;
                if (lineEndValid_) { lineEnd_ = QPointF(point[0], point[1]); }
                if (status < 0) {
                    inputFailed_ = true;
                    pendingAccept_ = {};
                    setToolTip(tr("Unable to map the selected point"));
                }
                if (lineHitFinal_ && lineEndValid_ && distance(lineReleaseWidget_, pressWidget_) > 3.0) {
                    int orientation = 0;
                    if (lineReleaseModifiers_ & Qt::ShiftModifier) {
                        const QPointF d = lineReleaseWidget_ - pressWidget_;
                        orientation = std::abs(d.x()) >= std::abs(d.y()) ? 1 : 2;
                    }
                    const int index = awa_add_line(lineStart_.x(), lineStart_.y(), lineEnd_.x(), lineEnd_.y(), orientation);
                    refreshAll();
                    pendingSelection_ = index;
                }
            }
            update();
            if (!hasPendingInput() && pendingAccept_) {
                auto accept = std::move(pendingAccept_);
                pendingAccept_ = {};
                accept();
                return;
            }
        }
        if (dragHit_ != 0 && awa_hit_status(dragHit_) != 0) {
            const int status = awa_hit_status(dragHit_);
            const ::rust::Vec<double> point = awa_hit_take(dragHit_);
            dragHit_ = 0;
            if (status == 1 && point.size() == 2) {
                inputFailed_ = false;
                pendingHandle_ = true;
                pendingLayer_ = QPointF(point[0], point[1]);
                if (!viewPending_) { flushPendingDrag(); }
            } else if (status < 0) {
                inputFailed_ = true;
                setToolTip(tr("Unable to map the selected point"));
                pendingAccept_ = {};
            }
            update();
            if (dragHitFinal_ && pendingAccept_) {
                auto accept = std::move(pendingAccept_);
                pendingAccept_ = {};
                accept();
                return;
            }
        }
        QImage next = awa_render_take(0);
        if (!next.isNull()) {
            next.setDevicePixelRatio(requestedDpr_);
            pendingView_ = std::move(next);
            pendingMeshPoints_ = awa_workspace_mesh_take();
            pendingGeometry_ = awa_workspace_geometry_take();
            pendingShapes_.clear();
            pendingShape_ = Shape{};
            geometryPart_ = GeometryPart::Header;
            geometryOffset_ = 0;
            geometryBatches_ = 0;
            geometryPaths_ = geometryPathPoints_ = geometryHandles_ = 0;
            pendingMesh_ = QPainterPath();
            pendingMeshOffset_ = 0;
            pendingMeshStart_ = true;
        }
        if (!pendingView_.isNull()) {
            const size_t end = std::min(pendingMeshOffset_ + size_t(4096), pendingMeshPoints_.size());
            while (pendingMeshOffset_ + 1 < end) {
                const double x = pendingMeshPoints_[pendingMeshOffset_++];
                const double y = pendingMeshPoints_[pendingMeshOffset_++];
                if (std::isnan(x)) {
                    pendingMeshStart_ = true;
                } else if (pendingMeshStart_) {
                    pendingMesh_.moveTo(x, y);
                    pendingMeshStart_ = false;
                } else {
                    pendingMesh_.lineTo(x, y);
                }
            }
            const bool geometryReady = consumePendingGeometry();
            if (pendingMeshOffset_ >= pendingMeshPoints_.size() && geometryReady && selectionHit_ == 0 && dragHit_ == 0 && lineHit_ == 0 && polygonHit_ == 0 && polygonClicks_.isEmpty()) {
                if (!awa_workspace_present()) {
                    pendingView_ = QImage();
                    pendingMeshPoints_ = ::rust::Vec<double>();
                    return;
                }
                view_ = std::move(pendingView_);
                pendingView_ = QImage();
                mesh_ = std::move(pendingMesh_);
                pendingMeshPoints_ = ::rust::Vec<double>();
                viewPending_ = false;
                displayedPreview_ = pendingPreview_;
                cornerArcs_.clear();
                shapes_ = std::move(pendingShapes_);
                pendingGeometry_ = ::rust::Vec<double>();
                if (selected_ >= shapes_.size()) { selected_ = -1; }
                if (pendingSelection_ >= 0) {
                    const int selection = pendingSelection_;
                    pendingSelection_ = -1;
                    select(selection);
                }
                flushPendingDrag();
                if (hovering_ && hoverMoved) {
                    hoverMoved(toDisplay(hover_));
                }
                update();
                if (!hasPendingInput() && pendingAccept_) {
                    auto accept = std::move(pendingAccept_);
                    pendingAccept_ = {};
                    accept();
                    return;
                }
            }
        } else if (awa_workspace_failed() && !previewFailed_) {
            previewFailed_ = true;
            pendingAccept_ = {};
            setToolTip(tr("Preview unavailable"));
            update();
        }
        buildCornerArcs();
    });
    timer->start(16);
    updateCursor();
}

void AwaCanvas::reload()
{
    const ::rust::Vec<int32_t> dims = awa_geometry();
    if (dims.size() == 2) {
        layerWidth_ = dims[0];
        layerHeight_ = dims[1];
    }
    // CS6 opens the workspace at 100%, centred.
    zoom_ = 1.0;
    offset_ = QPointF((width() - layerWidth_) / 2.0, (height() - layerHeight_) / 2.0);
    placed_ = width() > 0 && height() > 0;
    viewChanged();
}

void AwaCanvas::refreshAll()
{
    const double dpr = devicePixelRatioF();
    const int w = static_cast<int>(std::ceil(width() * dpr));
    const int h = static_cast<int>(std::ceil(height() * dpr));
    const QPointF origin = toDisplay(QPointF(0, 0));
    requestedDpr_ = dpr;
    pendingPreview_ = preview_;
    awa_input_cancel(hoverHit_);
    hoverHit_ = 0;
    hoverLayerValid_ = false;
    pendingView_ = QImage();
    pendingMeshPoints_ = ::rust::Vec<double>();
    pendingGeometry_ = ::rust::Vec<double>();
    pendingShapes_.clear();
    pendingMesh_ = QPainterPath();
    viewPending_ = awa_render_start(0, origin.x(), origin.y(), zoom_ * dpr, w, h, preview_, showMesh_);
    previewFailed_ = !viewPending_;
    setToolTip(viewPending_ ? QString() : tr("Preview unavailable"));
    update();
}

void AwaCanvas::requestLineHit(const QPointF& display, bool start, bool final)
{
    lineHitStart_ = start;
    lineHitFinal_ = final;
    lineHit_ = awa_hit_start(display.x(), display.y(), displayedPreview_);
    if (lineHit_ == 0) {
        inputFailed_ = true;
        drag_ = Drag::None;
        lineStartPending_ = false;
        lineQueued_ = false;
        pendingAccept_ = {};
        setToolTip(tr("Unable to map the selected point"));
    } else {
        inputFailed_ = false;
    }
}

void AwaCanvas::requestHandleHit(const QPointF& pos, bool final)
{
    const QPointF display = toDisplay(pos);
    dragHitFinal_ = final;
    pendingConstraint_ = selected_;
    pendingHandleIndex_ = handle_;
    dragHit_ = awa_hit_start(display.x(), display.y(), displayedPreview_);
    if (dragHit_ != 0) { inputFailed_ = false; }
    if (dragHit_ == 0) {
        inputFailed_ = true;
        setToolTip(tr("Unable to map the selected point"));
        pendingAccept_ = {};
        update();
    }
}

void AwaCanvas::flushPendingDrag()
{
    if (!pendingHandle_) {
        return;
    }
    pendingHandle_ = false;
    awa_move_point(pendingConstraint_, pendingHandleIndex_, pendingLayer_.x(), pendingLayer_.y());
    refreshAll();
}

bool AwaCanvas::consumePendingGeometry()
{
    ++geometryBatches_;
    const auto available = [this](size_t n) { return n <= pendingGeometry_.size() - geometryOffset_; };
    for (size_t budget = 0; budget < 2048; ++budget) {
        switch (geometryPart_) {
        case GeometryPart::Header:
            if (geometryOffset_ == pendingGeometry_.size()) { return true; }
            if (!available(4)) { previewFailed_ = true; pendingView_ = QImage(); update(); return false; }
            pendingShape_ = Shape{};
            pendingShape_.state = static_cast<int>(pendingGeometry_[geometryOffset_++]);
            pendingShape_.polygon = pendingGeometry_[geometryOffset_++] != 0.0;
            geometryPaths_ = static_cast<size_t>(pendingGeometry_[geometryOffset_++]);
            geometryHandles_ = static_cast<size_t>(pendingGeometry_[geometryOffset_++]);
            geometryPart_ = geometryPaths_ ? GeometryPart::PathLength : GeometryPart::Handle;
            break;
        case GeometryPart::PathLength:
            if (!available(1)) { previewFailed_ = true; pendingView_ = QImage(); update(); return false; }
            geometryPathPoints_ = static_cast<size_t>(pendingGeometry_[geometryOffset_++]);
            geometryPathStart_ = true;
            if (geometryPathPoints_ == 0) {
                --geometryPaths_;
                geometryPart_ = geometryPaths_ ? GeometryPart::PathLength : GeometryPart::Handle;
            } else {
                geometryPart_ = GeometryPart::PathPoint;
            }
            break;
        case GeometryPart::PathPoint: {
            if (!available(2)) { previewFailed_ = true; pendingView_ = QImage(); update(); return false; }
            const double x = pendingGeometry_[geometryOffset_++];
            const double y = pendingGeometry_[geometryOffset_++];
            if (geometryPathStart_) { pendingShape_.path.moveTo(x, y); geometryPathStart_ = false; }
            else { pendingShape_.path.lineTo(x, y); }
            if (--geometryPathPoints_ == 0) {
                --geometryPaths_;
                geometryPart_ = geometryPaths_ ? GeometryPart::PathLength : GeometryPart::Handle;
            }
            break;
        }
        case GeometryPart::Handle:
            if (geometryHandles_ == 0) {
                pendingShapes_.append(std::move(pendingShape_));
                geometryPart_ = GeometryPart::Header;
            } else {
                if (!available(2)) { previewFailed_ = true; pendingView_ = QImage(); update(); return false; }
                const double x = pendingGeometry_[geometryOffset_++];
                const double y = pendingGeometry_[geometryOffset_++];
                pendingShape_.points.append(QPointF(x, y));
                --geometryHandles_;
            }
            break;
        }
    }
    return geometryPart_ == GeometryPart::Header && geometryOffset_ == pendingGeometry_.size();
}

void AwaCanvas::setMode(Mode mode)
{
    std::function<void()> accept;
    if (mode != Mode::Polygon && (polygonHit_ != 0 || !polygonClicks_.isEmpty()
        || (selectionHit_ != 0 && selectionPress_.mode == Mode::Polygon && !selectionPress_.menu))) {
        accept = std::move(pendingAccept_);
        pendingAccept_ = {};
    }
    mode_ = mode;
    if (mode != Mode::Polygon) { cancelPolygon(); }
    updateCursor();
    update();
    if (accept) { accept(); }
}

void AwaCanvas::setPreview(bool on)
{
    std::function<void()> accept;
    if (polygonHit_ != 0 || !polygonClicks_.isEmpty()
        || (selectionHit_ != 0 && selectionPress_.mode == Mode::Polygon && !selectionPress_.menu)) {
        accept = std::move(pendingAccept_);
        pendingAccept_ = {};
    }
    preview_ = on;
    cancelPolygon();
    refreshAll();
    if (accept) { accept(); }
}

void AwaCanvas::setShowConstraints(bool on)
{
    showConstraints_ = on;
    if (hovering_ && !viewPending_ && !previewFailed_ && hoverMoved) {
        hoverMoved(toDisplay(hover_));
    }
    update();
}

void AwaCanvas::setShowMesh(bool on)
{
    showMesh_ = on;
    refreshAll();
}

void AwaCanvas::setZoom(double zoom)
{
    zoomAbout(zoom, QPointF(width() / 2.0, height() / 2.0));
}

void AwaCanvas::zoomBy(double factor)
{
    setZoom(zoom_ * factor);
}

void AwaCanvas::fitInView()
{
    fit(true);
}

void AwaCanvas::fitOnScreen()
{
    fit(false);
}

void AwaCanvas::fit(bool capAtActualPixels)
{
    if (layerWidth_ <= 0 || layerHeight_ <= 0) {
        return;
    }
    double fit = std::min((width() - 2 * kMargin) / layerWidth_,
                          (height() - 2 * kMargin) / layerHeight_);
    if (capAtActualPixels) {
        fit = std::min(fit, 1.0);
    }
    zoom_ = std::clamp(fit, kMinZoom, kMaxZoom);
    offset_ = QPointF((width() - layerWidth_ * zoom_) / 2.0, (height() - layerHeight_ * zoom_) / 2.0);
    viewChanged();
}

QList<QAction*> AwaCanvas::zoomMenuActions(QObject* owner)
{
    QList<QAction*> actions;
    auto add = [&](const QString& text, std::function<void()> run) {
        auto* action = new QAction(text, owner);
        connect(action, &QAction::triggered, this, std::move(run));
        actions.append(action);
    };
    for (double level : kZoomLevels) {
        if (level == 0) {
            auto* separator = new QAction(owner);
            separator->setSeparator(true);
            actions.append(separator);
            continue;
        }
        add(QStringLiteral("%1%").arg(static_cast<int>(level * 100.0)),
            [this, level] { setZoom(level); });
    }
    auto* separator = new QAction(owner);
    separator->setSeparator(true);
    actions.append(separator);
    add(QStringLiteral("Actual Pixels"), [this] { setZoom(1.0); });
    add(QStringLiteral("Fit in View"), [this] { fitInView(); });
    add(QStringLiteral("Fit on Screen"), [this] { fitOnScreen(); });
    return actions;
}

void AwaCanvas::showZoomMenu(const QPoint& globalPos)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("awaZoomMenu"));
    menu.addActions(zoomMenuActions(&menu));
    menu.exec(globalPos);
}

QPointF AwaCanvas::toDisplay(const QPointF& widget) const
{
    return (widget - offset_) / zoom_;
}

QPointF AwaCanvas::toWidget(const QPointF& display) const
{
    return offset_ + display * zoom_;
}

void AwaCanvas::select(int index)
{
    pendingSelection_ = -1;
    selected_ = index >= 0 && index < shapes_.size() ? index : -1;
    update();
}

QMenu* AwaCanvas::constraintMenu(int index, QWidget* owner)
{
    auto* menu = new QMenu(owner);
    menu->setObjectName(QStringLiteral("awaConstraintMenu"));
    if (!awa_constraint_polygon(index)) {
        const struct {
            const char* label;
            int code;
        } orientations[] = {{"Unfixed", 0}, {"Horizontal", 1}, {"Vertical", 2}, {"Arbitrary", 3}};
        for (const auto& o : orientations) {
            QAction* action = menu->addAction(QString::fromLatin1(o.label));
            action->setObjectName(QStringLiteral("awaOrient") + QString::fromLatin1(o.label));
            connect(action, &QAction::triggered, this, [this, index, code = o.code] {
                awa_set_orientation(index, code);
                refreshAll();
            });
        }
        menu->addSeparator();
    }
    QAction* remove = menu->addAction(QCoreApplication::translate("PicturaUi", "Delete"));
    remove->setObjectName(QStringLiteral("awaDelete"));
    connect(remove, &QAction::triggered, this, [this, index] {
        awa_remove(index);
        selected_ = -1;
        refreshAll();
    });
    return menu;
}

QColor AwaCanvas::stateColor(int state)
{
    switch (state) {
    case 1:
        return QColor(255, 255, 0); // horizontal
    case 2:
        return QColor(255, 0, 255); // vertical
    case 3:
        return QColor(0, 255, 0); // fixed
    case 4:
        return QColor(255, 0, 0); // invalid
    default:
        return QColor(0, 255, 255); // unfixed
    }
}

QColor AwaCanvas::constraintColor(int index) const
{
    return index >= 0 && index < shapes_.size() ? stateColor(shapes_.at(index).state) : QColor();
}

bool AwaCanvas::chord(int index, QPointF* a, QPointF* b) const
{
    if (index < 0 || index >= shapes_.size() || shapes_.at(index).polygon) {
        return false;
    }
    const QPainterPath& path = shapes_.at(index).path;
    if (path.elementCount() < 2) {
        return false;
    }
    const QPainterPath::Element first = path.elementAt(0);
    const QPainterPath::Element last = path.elementAt(path.elementCount() - 1);
    *a = QPointF(first.x, first.y);
    *b = QPointF(last.x, last.y);
    return true;
}

QList<QPointF> AwaCanvas::rotationHandles(int index) const
{
    QPointF a;
    QPointF b;
    if (!chord(index, &a, &b)) {
        return {};
    }
    return {a + (b - a) * 0.25, a + (b - a) * 0.75};
}

int AwaCanvas::rotationHandleAt(const QPointF& pos) const
{
    if (!showConstraints_) {
        return -1;
    }
    const QList<QPointF> handles = rotationHandles(selected_);
    for (int k = 0; k < handles.size(); ++k) {
        if (distance(toWidget(handles.at(k)), pos) <= kHit + 1.0) {
            return k;
        }
    }
    return -1;
}

QList<AwaOverlayPath> AwaCanvas::constraintOverlay() const
{
    QList<AwaOverlayPath> out;
    if (showConstraints_) {
        const FilterWorkspaceStage profile("awa-detail-overlay", shapes_.size());
        for (const Shape& shape : shapes_) {
            out.append({shape.path, stateColor(shape.state)});
        }
    }
    return out;
}

void AwaCanvas::removeLastCorner()
{
    if (!corners_.isEmpty()) {
        corners_.removeLast();
        cornerDisplay_.removeLast();
        if (!cornerArcs_.isEmpty() && cornerArcs_.size() >= corners_.size()) {
            cornerArcs_.removeLast();
        }
        update();
    }
}

void AwaCanvas::cancelPolygon()
{
    cancelPolygonSelection();
    corners_.clear();
    cornerDisplay_.clear();
    cornerArcs_.clear();
    polygonClicks_.clear();
    awa_input_cancel(polygonHit_);
    awa_input_cancel(hoverHit_);
    polygonHit_ = 0;
    hoverHit_ = 0;
    hoverLayerValid_ = false;
    update();
}

QPainterPath AwaCanvas::meshPathForTest() const
{
    return QTransform::fromTranslate(offset_.x(), offset_.y()).scale(zoom_, zoom_).map(mesh_);
}

QPainterPath AwaCanvas::arcPath(const QPointF& a, const QPointF& b) const
{
    return pathFrom(awa_arc(a.x(), a.y(), b.x(), b.y(), displayedPreview_));
}

void AwaCanvas::addCorner(const QPointF& pos)
{
    polygonClicks_.append({pos, toDisplay(pos)});
    processPolygonClicks();
}

void AwaCanvas::processPolygonClicks()
{
    if (polygonHit_ != 0 || polygonClicks_.isEmpty()) { return; }
    const PolygonClick click = polygonClicks_.takeFirst();
    if (corners_.size() >= 3 && distance(toWidget(cornerDisplay_.first()), click.widget) <= kHit + 2.0) {
        std::vector<double> flat;
        for (const QPointF& c : corners_) {
            flat.push_back(c.x());
            flat.push_back(c.y());
        }
        const int index = awa_add_polygon(::rust::Slice<const double>(flat.data(), flat.size()));
        auto remaining = std::move(polygonClicks_);
        cancelPolygon();
        polygonClicks_ = std::move(remaining);
        refreshAll();
        pendingSelection_ = index;
        processPolygonClicks();
        return;
    }
    polygonHitDisplay_ = click.display;
    polygonHit_ = awa_hit_start(click.display.x(), click.display.y(), displayedPreview_);
    if (polygonHit_ == 0) {
        inputFailed_ = true;
        polygonClicks_.clear();
        pendingAccept_ = {};
        setToolTip(tr("Unable to map the selected point"));
    } else {
        inputFailed_ = false;
    }
    update();
}

void AwaCanvas::buildCornerArcs()
{
    if (viewPending_ || previewFailed_ || cornerArcs_.size() + 1 >= corners_.size()) { return; }
    // A single arc has a bounded sample count. Reproject only a few
    // completed polygon edges per timer tick when the displayed warp changes.
    const auto end = qMin(cornerArcs_.size() + 4, corners_.size() - 1);
    while (cornerArcs_.size() < end) {
        const auto i = cornerArcs_.size();
        cornerArcs_.append(arcPath(corners_.at(i), corners_.at(i + 1)));
    }
    update();
}

void AwaCanvas::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0xa8, 0xa8, 0xa8));
    if (layerWidth_ <= 0) {
        return;
    }
    const QRectF target(toWidget(QPointF(0, 0)), QSizeF(layerWidth_ * zoom_, layerHeight_ * zoom_));
    painter.save();
    painter.setBrushOrigin(target.topLeft());
    painter.fillRect(target, awaCheckerBrush());
    painter.restore();
    if (!view_.isNull()) {
        painter.drawImage(QPointF(0, 0), view_);
    }

    if (previewFailed_ || inputFailed_) {
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(rect().adjusted(12, 12, -12, -12), Qt::AlignTop | Qt::AlignLeft,
                         previewFailed_ ? tr("Preview unavailable") : tr("Unable to map the selected point"));
    }
    if (viewPending_ || previewFailed_) {
        return;
    }
    painter.save();
    painter.translate(offset_);
    painter.scale(zoom_, zoom_);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(Qt::NoBrush);
    auto pen = [](const QColor& color, double width) {
        QPen p(color, width);
        p.setCosmetic(true);
        return p;
    };
    if (showMesh_) {
        painter.setPen(pen(QColor(128, 128, 128), 1.0));
        painter.drawPath(mesh_);
    }
    if (showConstraints_) {
        const FilterWorkspaceStage profile("awa-viewport-constraints", shapes_.size());
        for (int i = 0; i < shapes_.size(); ++i) {
            painter.setPen(pen(stateColor(shapes_.at(i).state), i == selected_ ? 2.0 : 1.0));
            painter.drawPath(shapes_.at(i).path);
        }
    }
    if (drag_ == Drag::Rotate) {
        // The circle the line turns on, and the line, in the fixed colour.
        const QColor fixed = stateColor(3);
        painter.setPen(pen(fixed, 1.0));
        painter.drawEllipse(rotateCentre_, rotateRadius_, rotateRadius_);
        QPointF a;
        QPointF b;
        if (chord(selected_, &a, &b)) {
            painter.setPen(pen(fixed, 2.0));
            painter.drawLine(a, b);
        }
    }
    const QColor pending = stateColor(0);
    if (drag_ == Drag::Line && lineEndValid_) {
        painter.setPen(pen(pending, 1.0));
        painter.drawPath(arcPath(lineStart_, lineEnd_));
    }
    if (!corners_.isEmpty()) {
        painter.setPen(pen(pending, 1.0));
        for (const auto& arc : cornerArcs_) {
            painter.drawPath(arc);
        }
        if (hovering_ && hoverLayerValid_) {
            painter.drawPath(arcPath(corners_.last(), hoverLayer_));
        }
    }
    painter.restore();

    // Handles: the selected constraint's points and the pending corners.
    painter.setRenderHint(QPainter::Antialiasing, false);
    auto handle = [&painter](const QPointF& at) {
        painter.setPen(QPen(Qt::black, 1.0));
        painter.setBrush(Qt::white);
        painter.drawRect(QRectF(at - QPointF(3, 3), QSizeF(6, 6)));
    };
    if (showConstraints_ && selected_ >= 0 && selected_ < shapes_.size()) {
        for (const QPointF& p : shapes_.at(selected_).points) {
            handle(toWidget(p));
        }
        // Rotation handles are round, so they read apart from the end points.
        painter.setRenderHint(QPainter::Antialiasing, true);
        for (const QPointF& p : rotationHandles(selected_)) {
            painter.setPen(QPen(Qt::black, 1.0));
            painter.setBrush(Qt::white);
            painter.drawEllipse(toWidget(p), 3.5, 3.5);
        }
    }
    for (const QPointF& p : cornerDisplay_) {
        handle(toWidget(p));
    }
}

void AwaCanvas::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (!placed_ && layerWidth_ > 0) {
        reload();
        return;
    }
    viewChanged();
}


AwaCanvas::Mode AwaCanvas::effectiveMode() const
{
    return spaceHeld_ ? Mode::Hand : mode_;
}

void AwaCanvas::updateCursor()
{
    switch (effectiveMode()) {
    case Mode::Hand:
        setCursor(pictura::cursor(Qt::OpenHandCursor));
        break;
    case Mode::Move:
        setCursor(pictura::cursor(Qt::SizeAllCursor));
        break;
    case Mode::Zoom:
    case Mode::Constraint:
    case Mode::Polygon:
        setCursor(pictura::cursor(Qt::CrossCursor));
        break;
    }
}

void AwaCanvas::zoomAbout(double zoom, const QPointF& anchor)
{
    const double next = std::clamp(zoom, kMinZoom, kMaxZoom);
    const QPointF display = toDisplay(anchor);
    zoom_ = next;
    offset_ = anchor - display * zoom_;
    viewChanged();
}

void AwaCanvas::viewChanged()
{
    clampOffset();
    refreshAll();
    if (zoomChanged) {
        zoomChanged();
    }
}

void AwaCanvas::clampOffset()
{
    const double w = layerWidth_ * zoom_;
    const double h = layerHeight_ * zoom_;
    auto clampAxis = [](double offset, double extent, double frame) {
        if (extent <= frame - 2 * kMargin) {
            return (frame - extent) / 2.0;
        }
        return std::clamp(offset, frame - extent - kMargin, kMargin);
    };
    offset_ = QPointF(clampAxis(offset_.x(), w, width()), clampAxis(offset_.y(), h, height()));
    const double dpr = devicePixelRatioF();
    offset_ = QPointF(std::round(offset_.x() * dpr) / dpr, std::round(offset_.y() * dpr) / dpr);
}


} // namespace pictura

#include "moc_awa_canvas.cpp"
