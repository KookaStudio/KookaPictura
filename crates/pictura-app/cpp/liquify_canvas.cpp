#include "liquify_canvas.h"
#include "icons.h"

#include <QtGui/QAction>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPen>
#include <QtGui/QTabletEvent>
#include <QtGui/QTransform>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QMenu>

#include <algorithm>
#include <cmath>
#include <utility>

#include "api/filters_bridge.h"

namespace pictura {

namespace {

// CS6's zoom range in the Liquify dialog.
constexpr double kMinZoom = 0.0625;
constexpr double kMaxZoom = 16.0;
constexpr double kMaxBrush = 15000.0;
// Brush Rate ticks while a held tool stays still.
constexpr int kHoldIntervalMs = 40;
// How much ground stays between a panned picture and the frame edge.
constexpr double kMargin = 24.0;

// The Zoom tool menu's levels in CS6's groups; 0 separates.
constexpr double kZoomLevels[] = {0.0625, 0.125, 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0,
                                  1.0,    0,     2.0,  3.0,       4.0, 6.0,       8.0,
                                  10.0,   12.0,  16.0};

QList<int> toList(const ::rust::Vec<int32_t>& v)
{
    QList<int> out;
    for (int32_t value : v) {
        out.append(value);
    }
    return out;
}

const QBrush& checkerBrush()
{
    static const QBrush brush = [] {
        QPixmap tile(16, 16);
        tile.fill(Qt::white);
        QPainter p(&tile);
        p.fillRect(0, 0, 8, 8, QColor(0xcc, 0xcc, 0xcc));
        p.fillRect(8, 8, 8, 8, QColor(0xcc, 0xcc, 0xcc));
        return QBrush(tile);
    }();
    return brush;
}

} // namespace

LiquifyCanvas::LiquifyCanvas(QWidget* parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("liquifyCanvas"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setMinimumSize(320, 240);
    holdTimer_.setInterval(kHoldIntervalMs);
    renderPoll_.setInterval(16);
    meshPoll_.setInterval(16);
    connect(&meshPoll_, &QTimer::timeout, this, &LiquifyCanvas::pollMesh);
    connect(&renderPoll_, &QTimer::timeout, this, &LiquifyCanvas::pollRender);
    connect(&holdTimer_, &QTimer::timeout, this, [this] { hold(); });
    updateCursor();
}

void LiquifyCanvas::reload()
{
    const ::rust::Vec<int32_t> dims = liquify_geometry();
    if (dims.size() == 2) {
        layerWidth_ = dims[0];
        layerHeight_ = dims[1];
    }
    const ::rust::Vec<int32_t> origin = liquify_origin();
    origin_ = origin.size() == 2 ? QPointF(origin[0], origin[1]) : QPointF(0, 0);
    // CS6 opens Liquify at 100%, centred on the preview frame (the selection's
    // bounding rectangle when one is active).
    zoom_ = 1.0;
    offset_ = QPointF((width() - layerWidth_) / 2.0, (height() - layerHeight_) / 2.0);
    placed_ = width() > 0 && height() > 0;
    viewChanged();
}

void LiquifyCanvas::refreshAll()
{
    invalidateMesh();
    const double dpr = devicePixelRatioF();
    const QSize size(static_cast<int>(std::ceil(width() * dpr)),
                     static_cast<int>(std::ceil(height() * dpr)));
    const QPointF origin = toLayer(QPointF(0, 0));
    const double scale = zoom_ * dpr;
    if (viewportOrigin_ != origin || viewportSize_ != size || viewportScale_ != scale) {
        view_ = QImage();
    }
    viewportOrigin_ = origin;
    viewportSize_ = size;
    viewportScale_ = scale;
    viewportDpr_ = dpr;
    dirtyDevice_ = QRect(QPoint(), size);
    queueRender();
    update();
}

void LiquifyCanvas::queueRender()
{
    if (renderQueued_ || dirtyDevice_.isEmpty()) { return; }
    renderQueued_ = true;
    QTimer::singleShot(0, this, [this] {
        renderQueued_ = false;
        const QPointF origin = toLayer(QPointF(dirtyDevice_.topLeft()) / viewportDpr_);
        if (liquify_render_start(origin.x(), origin.y(), viewportScale_,
                                 dirtyDevice_.width(), dirtyDevice_.height())) {
            renderPoll_.start();
        }
    });
}

void LiquifyCanvas::pollRender()
{
    if (renderQueued_) { return; }
    QImage frame = liquify_render_take();
    if (!frame.isNull()) {
        const QRect device = dirtyDevice_;
        dirtyDevice_ = QRect();
        if (device == QRect(QPoint(), viewportSize_)) {
            frame.setDevicePixelRatio(viewportDpr_);
            view_ = std::move(frame);
        } else if (!view_.isNull()) {
            view_.setDevicePixelRatio(1.0);
            QPainter painter(&view_);
            painter.setCompositionMode(QPainter::CompositionMode_Source);
            painter.drawImage(device.topLeft(), frame);
            painter.end();
            view_.setDevicePixelRatio(viewportDpr_);
        }
        if (showMesh_) {
            startMesh();
            update();
        } else {
            update(QRectF(QPointF(device.topLeft()) / viewportDpr_,
                          QSizeF(device.size()) / viewportDpr_)
                       .toAlignedRect().adjusted(-1, -1, 1, 1));
        }
    }
    if (!liquify_render_busy()) { renderPoll_.stop(); }
}

void LiquifyCanvas::setMode(Mode mode, bool actsWhileHeld)
{
    mode_ = mode;
    actsWhileHeld_ = actsWhileHeld;
    updateCursor();
    update();
}

void LiquifyCanvas::setBrushSize(double size)
{
    brushSize_ = size;
    update();
}

void LiquifyCanvas::setStylusPressure(bool on)
{
    stylus_ = on;
}

void LiquifyCanvas::setShowImage(bool show)
{
    showImage_ = show;
    update();
}

void LiquifyCanvas::setMesh(bool show, double spacing, const QColor& color)
{
    const bool retrace = show != showMesh_ || spacing != meshSpacing_;
    showMesh_ = show;
    meshSpacing_ = spacing;
    meshColor_ = color;
    if (retrace) {
        invalidateMesh();
        if (showMesh_ && !renderQueued_ && !renderPoll_.isActive()) { startMesh(); }
    }
    update();
}

void LiquifyCanvas::setBackdrop(const QImage& image, BackdropMode mode, double opacity)
{
    backdrop_ = image;
    backdropMode_ = mode;
    backdropOpacity_ = std::clamp(opacity, 0.0, 1.0);
    update();
}

void LiquifyCanvas::setGuides(const QList<Guide>& guides, const QColor& color, bool dashed)
{
    guides_ = guides;
    guideColor_ = color;
    guidesDashed_ = dashed;
    update();
}

QPainterPath LiquifyCanvas::meshPathForTest()
{
    return QTransform::fromTranslate(offset_.x(), offset_.y())
        .scale(zoom_, zoom_)
        .translate(-origin_.x(), -origin_.y())
        .map(meshPath_);
}

void LiquifyCanvas::invalidateMesh()
{
    liquify_grid_cancel();
    meshPoll_.stop();
    meshBuilding_ = QPainterPath();
    meshPath_ = QPainterPath();
    meshPoints_ = {};
    meshPoint_ = 0;
    meshStartsLine_ = true;
    meshReceived_ = false;
}

void LiquifyCanvas::startMesh()
{
    const QPointF a = toLayer(QPointF(0, 0));
    const QPointF b = toLayer(QPointF(width(), height()));
    const double step = std::clamp(3.0 / zoom_, 0.5, meshSpacing_ / 2.0);
    if (liquify_grid_start(a.x(), a.y(), b.x(), b.y(), meshSpacing_, step)) {
        meshPoll_.start();
    }
}

void LiquifyCanvas::pollMesh()
{
    if (!meshReceived_) {
        auto points = liquify_grid_take();
        if (liquify_grid_busy()) { return; }
        meshPoints_ = std::move(points);
        meshReceived_ = true;
    }
    const size_t end = std::min(meshPoints_.size(), meshPoint_ + 2048);
    while (meshPoint_ + 1 < end) {
        const double x = meshPoints_[meshPoint_];
        const double y = meshPoints_[meshPoint_ + 1];
        meshPoint_ += 2;
        if (std::isnan(x)) {
            meshStartsLine_ = true;
        } else if (meshStartsLine_) {
            meshBuilding_.moveTo(x, y);
            meshStartsLine_ = false;
        } else {
            meshBuilding_.lineTo(x, y);
        }
    }
    if (meshPoint_ < meshPoints_.size()) { return; }
    meshPath_ = std::move(meshBuilding_);
    meshPoints_ = {};
    meshPoll_.stop();
    update();
}

void LiquifyCanvas::setZoom(double zoom)
{
    zoomAbout(zoom, QPointF(width() / 2.0, height() / 2.0));
}

void LiquifyCanvas::zoomBy(double factor)
{
    setZoom(zoom_ * factor);
}

void LiquifyCanvas::fitInView()
{
    fit(true);
}

void LiquifyCanvas::fitOnScreen()
{
    fit(false);
}

void LiquifyCanvas::fit(bool capAtActualPixels)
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

QList<QAction*> LiquifyCanvas::zoomMenuActions(QObject* owner)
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

void LiquifyCanvas::showZoomMenu(const QPoint& globalPos)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("liquifyZoomMenu"));
    menu.addActions(zoomMenuActions(&menu));
    menu.exec(globalPos);
}

QPointF LiquifyCanvas::toLayer(const QPointF& pos) const
{
    return (pos - offset_) / zoom_ + origin_;
}

QPointF LiquifyCanvas::toWidget(const QPointF& layer) const
{
    return offset_ + (layer - origin_) * zoom_;
}

void LiquifyCanvas::strokeForTest(const QList<QPointF>& layerPoints, bool reverse, int ticks)
{
    if (layerPoints.isEmpty()) {
        return;
    }
    beginStroke(layerPoints.first(), reverse, false);
    for (qsizetype i = 1; i < layerPoints.size(); ++i) {
        strokeTo(layerPoints.at(i));
    }
    for (int i = 0; i < ticks; ++i) {
        hold();
    }
    stroking_ = false;
    holdTimer_.stop();
    hasLastClick_ = true;
}

void LiquifyCanvas::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0xa8, 0xa8, 0xa8));
    if (layerWidth_ <= 0) {
        return;
    }
    const QRectF target(offset_, QSizeF(layerWidth_ * zoom_, layerHeight_ * zoom_));
    painter.save();
    painter.setBrushOrigin(target.topLeft());
    painter.fillRect(target, checkerBrush());
    painter.restore();
    // Only the active layer is distorted; the backdrop is drawn as it is.
    const bool backdrop = !backdrop_.isNull() && backdropOpacity_ > 0.0;
    auto drawBackdrop = [&](QPainter::CompositionMode mode) {
        painter.save();
        painter.setOpacity(backdropOpacity_);
        painter.setCompositionMode(mode);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawImage(target, backdrop_);
        painter.restore();
    };
    if (backdrop && backdropMode_ == BackdropMode::Behind) {
        drawBackdrop(QPainter::CompositionMode_SourceOver);
    }
    if (showImage_ && !view_.isNull()) {
        painter.drawImage(QPointF(0, 0), view_);
    }
    if (backdrop && backdropMode_ == BackdropMode::InFront) {
        drawBackdrop(QPainter::CompositionMode_SourceOver);
    } else if (backdrop && backdropMode_ == BackdropMode::Blend) {
        // ponytail: CS6's Blend formula is unpublished; Difference shows
        // where the two pictures disagree, which is what aligning needs.
        drawBackdrop(QPainter::CompositionMode_Difference);
    }
    if (showMesh_) {
        painter.save();
        painter.translate(offset_);
        painter.scale(zoom_, zoom_);
        painter.translate(-origin_);
        QPen pen(meshColor_, 1.0);
        pen.setCosmetic(true);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPath(meshPath_);
        painter.restore();
    }
    if (!guides_.isEmpty()) {
        painter.setRenderHint(QPainter::Antialiasing, false);
        painter.setPen(QPen(guideColor_, 0, guidesDashed_ ? Qt::DashLine : Qt::SolidLine));
        for (const Guide& guide : std::as_const(guides_)) {
            const QPointF at = toWidget(QPointF(guide.position, guide.position));
            if (guide.vertical) {
                const double x = std::floor(at.x()) + 0.5;
                painter.drawLine(QPointF(x, 0), QPointF(x, height()));
            } else {
                const double y = std::floor(at.y()) + 0.5;
                painter.drawLine(QPointF(0, y), QPointF(width(), y));
            }
        }
    }
    if (effectiveMode() == Mode::Brush && hovering_) {
        const double r = brushSize_ / 2.0 * zoom_;
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(0, 0, 0, 160), 3.0));
        painter.drawEllipse(hover_, r, r);
        painter.setPen(QPen(QColor(255, 255, 255), 1.0));
        painter.drawEllipse(hover_, r, r);
    }
}

void LiquifyCanvas::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (!placed_ && layerWidth_ > 0) {
        reload();
        return;
    }
    viewChanged();
}

void LiquifyCanvas::mousePressEvent(QMouseEvent* event)
{
    setFocus(Qt::MouseFocusReason);
    endLostSizing(event);
    if (sizing_) {
        return;
    }
    setCtrlHeld(event->modifiers() & Qt::ControlModifier);
    if (event->button() == Qt::RightButton && (event->modifiers() & Qt::AltModifier) &&
        effectiveMode() == Mode::Brush && !stroking_) {
        sizing_ = true;
        sizingFrom_ = brushSize_;
        sizingAnchor_ = event->position();
        hover_ = sizingAnchor_;
        hovering_ = true;
        update();
        return;
    }
    if (event->button() == Qt::RightButton && effectiveMode() == Mode::Zoom) {
        showZoomMenu(event->globalPosition().toPoint());
        return;
    }
    const Mode mode = event->button() == Qt::MiddleButton ? Mode::Hand : effectiveMode();
    if (mode == Mode::Hand) {
        panning_ = true;
        panAnchor_ = event->position();
        panOffset_ = offset_;
        setCursor(pictura::cursor(Qt::ClosedHandCursor));
        return;
    }
    if (event->button() != Qt::LeftButton) {
        return;
    }
    if (mode == Mode::Zoom) {
        const bool out = event->modifiers() & Qt::AltModifier;
        zoomAbout(zoom_ * (out ? 0.5 : 2.0), event->position());
        return;
    }
    beginStroke(toLayer(event->position()), event->modifiers() & Qt::AltModifier,
                (event->modifiers() & Qt::ShiftModifier) && hasLastClick_);
}

void LiquifyCanvas::endLostSizing(const QMouseEvent* event)
{
    if (!(event->buttons() & Qt::RightButton)) {
        sizing_ = false;
    }
}

void LiquifyCanvas::mouseMoveEvent(QMouseEvent* event)
{
    endLostSizing(event);
    if (sizing_) {
        // The ring stays where the drag began and its edge follows the pointer.
        const double dragged = (event->position().x() - sizingAnchor_.x()) / zoom_;
        if (brushSizeDragged) {
            brushSizeDragged(std::clamp(sizingFrom_ + 2.0 * dragged, 1.0, kMaxBrush));
        }
        return;
    }
    setCtrlHeld(event->modifiers() & Qt::ControlModifier);
    const QPointF previous = hover_;
    hover_ = event->position();
    hovering_ = true;
    if (panning_) {
        offset_ = panOffset_ + (event->position() - panAnchor_);
        viewChanged();
        return;
    }
    if (stroking_) {
        strokeTo(toLayer(event->position()));
    }
    // Repaint where the brush ring was and where it is now.
    const double r = brushSize_ / 2.0 * zoom_ + 3.0;
    update(QRectF(previous - QPointF(r, r), QSizeF(2 * r, 2 * r)).toAlignedRect());
    update(QRectF(hover_ - QPointF(r, r), QSizeF(2 * r, 2 * r)).toAlignedRect());
}

void LiquifyCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (sizing_) {
        if (event->button() == Qt::RightButton) {
            sizing_ = false;
        }
        return;
    }
    if (panning_) {
        panning_ = false;
        updateCursor();
    }
    if (stroking_) {
        stroking_ = false;
        holdTimer_.stop();
        hasLastClick_ = true;
    }
}

void LiquifyCanvas::wheelEvent(QWheelEvent* event)
{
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

void LiquifyCanvas::tabletEvent(QTabletEvent* event)
{
    if (tabletSeen) {
        tabletSeen();
        tabletSeen = nullptr;
    }
    tabletPressure_ = event->pressure();
    tabletDown_ = event->type() != QEvent::TabletRelease;
    // Qt synthesizes the mouse events the strokes run on.
    event->ignore();
}

void LiquifyCanvas::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = true;
        updateCursor();
        update();
        return;
    }
    if (event->key() == Qt::Key_Control) {
        setCtrlHeld(true);
    }
    QWidget::keyPressEvent(event);
}

void LiquifyCanvas::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Space && !event->isAutoRepeat()) {
        spaceHeld_ = false;
        updateCursor();
        update();
        return;
    }
    if (event->key() == Qt::Key_Control) {
        setCtrlHeld(false);
    }
    QWidget::keyReleaseEvent(event);
}

void LiquifyCanvas::leaveEvent(QEvent* event)
{
    hovering_ = false;
    update();
    QWidget::leaveEvent(event);
}

LiquifyCanvas::Mode LiquifyCanvas::effectiveMode() const
{
    return spaceHeld_ ? Mode::Hand : ctrlHeld_ ? Mode::Zoom : mode_;
}

void LiquifyCanvas::setCtrlHeld(bool held)
{
    if (held == ctrlHeld_ || stroking_ || panning_) {
        return;
    }
    ctrlHeld_ = held;
    updateCursor();
    update();
}

void LiquifyCanvas::updateCursor()
{
    switch (effectiveMode()) {
    case Mode::Hand:
        setCursor(pictura::cursor(Qt::OpenHandCursor));
        break;
    case Mode::Zoom:
    case Mode::Brush:
        setCursor(pictura::cursor(Qt::CrossCursor));
        break;
    }
}

void LiquifyCanvas::zoomAbout(double zoom, const QPointF& anchor)
{
    const double next = std::clamp(zoom, kMinZoom, kMaxZoom);
    const QPointF layer = toLayer(anchor);
    zoom_ = next;
    offset_ = anchor - (layer - origin_) * zoom_;
    viewChanged();
}

void LiquifyCanvas::viewChanged()
{
    clampOffset();
    refreshAll();
    if (zoomChanged) {
        zoomChanged();
    }
}

void LiquifyCanvas::clampOffset()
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
    // Whole device pixels keep a patch aligned with the view it lands in.
    const double dpr = devicePixelRatioF();
    offset_ = QPointF(std::round(offset_.x() * dpr) / dpr, std::round(offset_.y() * dpr) / dpr);
}

double LiquifyCanvas::pressure() const
{
    return stylus_ && tabletDown_ ? tabletPressure_ : 1.0;
}

void LiquifyCanvas::beginStroke(const QPointF& layer, bool reverse, bool straightLine)
{
    if (beforeStroke) {
        beforeStroke(reverse);
    }
    stroking_ = true;
    if (straightLine) {
        // Shift-click: a straight drag from the previous click.
        applyPatch(toList(liquify_stroke_begin(lastLayer_.x(), lastLayer_.y(), pressure())));
        strokeTo(layer);
    } else {
        applyPatch(toList(liquify_stroke_begin(layer.x(), layer.y(), pressure())));
        lastLayer_ = layer;
    }
    if (actsWhileHeld_) {
        holdTimer_.start();
    }
}

void LiquifyCanvas::strokeTo(const QPointF& layer)
{
    applyPatch(toList(liquify_stroke_to(layer.x(), layer.y(), pressure())));
    lastLayer_ = layer;
}

void LiquifyCanvas::hold()
{
    applyPatch(toList(liquify_hold()));
}

void LiquifyCanvas::applyPatch(const QList<int>& rect)
{
    if (rect.size() != 4 || rect.at(2) <= 0 || rect.at(3) <= 0 || viewportSize_.isEmpty()) {
        return;
    }
    const QRectF widgetRect(toWidget(QPointF(rect.at(0), rect.at(1))),
                            QSizeF(rect.at(2) * zoom_, rect.at(3) * zoom_));
    const QRect device = QRectF(widgetRect.topLeft() * viewportDpr_, widgetRect.size() * viewportDpr_)
                             .toAlignedRect().adjusted(-1, -1, 1, 1)
                             .intersected(QRect(QPoint(), viewportSize_));
    if (device.isEmpty()) { return; }
    // Superseding a render carries its still-unpainted region into the next request.
    invalidateMesh();
    dirtyDevice_ = dirtyDevice_.united(device);
    queueRender();
}

} // namespace pictura

#include "moc_liquify_canvas.cpp"
