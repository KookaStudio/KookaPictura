#include "tool_handler.h"

#include "commands.h"
#include "image_view.h"
#include "selection_geometry.h"
#include "tools.h"

#include "api/selection_api.h"
#include "api/selection_bridge.h"
#include "api/view_bridge.h"

#include <QtCore/QElapsedTimer>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QPointF>
#include <QtCore/QRect>
#include <QtCore/Qt>
#include <QtGui/QPainterPath>
#include <QtGui/QPolygonF>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>
#include <QtCore/QtMath>

#include <algorithm>
#include <memory>

namespace pictura {

namespace {

QJsonArray pointArray(const QPolygonF& points)
{
    QJsonArray out;
    for (const QPointF& point : points) {
        out.append(QJsonArray{qRound(point.x()), qRound(point.y())});
    }
    return out;
}

QRect marqueeGeometry(const SelectionOptions& selection, const QPointF& a, const QPointF& b,
                      Qt::KeyboardModifiers mods, bool mirror)
{
    return marqueeDragRect(a, b, mods, mirror, selection.marqueeStyle(),
                           selection.fixedRatioWidth(), selection.fixedRatioHeight(),
                           selection.fixedSizeWidth(), selection.fixedSizeHeight());
}

// A click that encloses no area (no drag, or a lasso outline under three
// points) clears the selection in New mode, as in CS6; a stray click while
// adding, subtracting, or intersecting leaves it alone. Ported from photorust's
// CanvasView release / commitLasso.
bool clickDeselect(ToolServices& ctx, PictureView* v)
{
    if (!v || ctx.dragMode() != SelectionMode::New || !v->has_selection()) {
        return false;
    }
    v->deselect();
    ctx.emitSelectionCommitted();
    return true;
}

// Rectangular and Elliptical Marquee share the drag lifecycle; `elliptical_`
// selects the ellipse preview and the ellipse raster at release.
class MarqueeToolHandler : public ToolHandler {
public:
    MarqueeToolHandler(bool elliptical, std::shared_ptr<SelectionOptions> selection)
        : elliptical_(elliptical)
        , selection_(std::move(selection))
    {
        addOptions(selection_.get());
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        ctx.setDragMode(ctx.resolveSelectionMode(mods, v->has_selection()));
        dragMods_ = mods;
        const bool alt = mods.testFlag(Qt::AltModifier);
        altWasDown_ = alt;
        mirrorAlt_ = alt && !v->has_selection();
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        anchor_ = last_ = ctx.snapTargets().snapPoint(imagePos);
        updateOverlay(ctx, last_);
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        if (!ctx.dragging()) {
            return;
        }
        trackAltEdge(mods);
        last_ = ctx.snapTargets().snapPoint(imagePos);
        updateOverlay(ctx, last_);
    }

    // A modifier edge with no pointer movement still arms subtract or mirror.
    void onModifiers(ToolServices& ctx, Qt::KeyboardModifiers mods) override
    {
        if (!ctx.dragging()) {
            return;
        }
        trackAltEdge(mods);
        updateOverlay(ctx, last_);
    }

    void onRelease(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        PictureView* v = ctx.view();
        const QRect rect = marqueeGeometry(*selection_, anchor_,
                                           ctx.snapTargets().snapPoint(imagePos), dragMods_,
                                           mirrorAlt_);
        const bool shaped = v && rect.width() > 0 && rect.height() > 0;
        const bool committed = shaped
            && (elliptical_
                    ? selection_select_ellipse_aa(*v, rect.x(), rect.y(), rect.width(),
                                                  rect.height(), selectionModeString(ctx.dragMode()),
                                                  selection_->feather(), selection_->antiAlias())
                    : v->select_rect(rect.x(), rect.y(), rect.width(), rect.height(),
                                     selectionModeString(ctx.dragMode()), selection_->feather()));
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSelectionPreview();
            canvas->clearDragSizeHint();
        }
        if (committed) {
            QJsonObject params;
            params.insert(QStringLiteral("shape"), elliptical_ ? 1 : 0);
            params.insert(QStringLiteral("x"), rect.x());
            params.insert(QStringLiteral("y"), rect.y());
            params.insert(QStringLiteral("width"), rect.width());
            params.insert(QStringLiteral("height"), rect.height());
            params.insert(QStringLiteral("mode"),
                          selectionModeString(ctx.dragMode()));
            params.insert(QStringLiteral("feather"), selection_->feather());
            params.insert(QStringLiteral("antialias"), selection_->antiAlias());
            ctx.recordActionCommand(QStringLiteral("tool.marquee"), params);
            ctx.emitSelectionCommitted();
        } else if (!shaped) {
            clickDeselect(ctx, v);
        }
    }

    Qt::KeyboardModifiers dragMods() const override { return dragMods_; }

    bool marqueeMirror() const override { return mirrorAlt_; }

private:
    // Alt at press chooses Subtract (with a selection) or from-centre (without
    // one); any Alt edge after the drag has begun arms the pivot-mirror.
    void trackAltEdge(Qt::KeyboardModifiers mods)
    {
        const bool altNow = mods.testFlag(Qt::AltModifier);
        if (altNow && !altWasDown_) {
            mirrorAlt_ = true;
        }
        altWasDown_ = altNow;
    }

    void updateOverlay(ToolServices& ctx, const QPointF& imagePos)
    {
        ImageView* canvas = ctx.canvas();
        if (!canvas) {
            return;
        }
        const QRect rect = marqueeGeometry(*selection_, anchor_, imagePos, dragMods_, mirrorAlt_);
        ctx.setGestureReadout(GestureReadout::box(QSizeF(qMax(rect.width(), 0), qMax(rect.height(), 0))));
        if (rect.width() <= 0 || rect.height() <= 0) {
            canvas->clearSelectionPreview();
            return;
        }
        if (elliptical_) {
            // Preview the actual ellipse, not its bounding rectangle.
            QPainterPath path;
            path.addEllipse(QRectF(rect));
            canvas->setSelectionShapePreview({path.toFillPolygon()});
        } else {
            canvas->setSelectionShapePreview({QPolygonF(QRectF(rect))});
        }
        canvas->setDragSizeHint(
            QStringLiteral("%1 x %2").arg(rect.width()).arg(rect.height()), imagePos);
    }

    bool hasCanvasContextMenu() const override { return true; }
    QMenu* buildContextMenu(ToolServices& ctx, const QPointF& imagePos) override
    {
        return selectionCanvasMenu(ctx, imagePos);
    }

    bool elliptical_;
    std::shared_ptr<SelectionOptions> selection_;
    Qt::KeyboardModifiers dragMods_ = Qt::NoModifier;
    bool altWasDown_ = false;
    bool mirrorAlt_ = false;
    QPointF anchor_;
    QPointF last_;
};

class SingleLineMarqueeToolHandler : public ToolHandler {
public:
    SingleLineMarqueeToolHandler(bool row, std::shared_ptr<SelectionOptions> selection)
        : row_(row), selection_(std::move(selection))
    {
        addOptions(selection_.get());
    }

    bool onPress(ToolServices& ctx, const QPointF& pos, Qt::KeyboardModifiers mods) override
    {
        PictureView* view = ctx.view();
        if (!view || !view->has_document()) {
            return true;
        }
        size_ = QSize(view->document_width(), view->document_height());
        if (!QRectF(QPointF(), QSizeF(size_)).contains(pos)
            || pos.x() >= size_.width() || pos.y() >= size_.height()) {
            return true;
        }
        target_ = view;
        revision_ = view->selection_revision();
        mode_ = ctx.resolveSelectionMode(mods, view->has_selection());
        feather_ = selection_->feather();
        if (mode_ == SelectionMode::Add || mode_ == SelectionMode::Subtract) {
            committedContour_ = selection_api::committedContourPath(*view);
        }
        gesture_ = &ctx;
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        onMove(ctx, pos, mods);
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& pos, Qt::KeyboardModifiers) override
    {
        if (!gesture_) {
            return;
        }
        if (!targetCurrent(ctx)) {
            onEscape();
            return;
        }
        const QRect band = selection_api::singleLineBand(size_, pos, row_);
        if (band == previewBand_) {
            return;
        }
        previewBand_ = band;
        if (ImageView* canvas = ctx.canvas()) {
            canvas->setSelectionResultPreview(
                selection_api::rectPreviewContour(
                    *target_, band, selectionModeString(mode_), feather_, committedContour_),
                band);
        }
    }

    void onRelease(ToolServices& ctx, const QPointF& pos, Qt::KeyboardModifiers) override
    {
        if (!gesture_) {
            return;
        }
        if (!targetCurrent(ctx)) {
            onEscape();
            return;
        }
        PictureView* view = target_;
        const QRect band = selection_api::singleLineBand(size_, pos, row_);
        clearGesture();
        if (view->select_rect(band.x(), band.y(), band.width(), band.height(),
                              selectionModeString(mode_), feather_)) {
            QJsonObject params;
            params.insert(QStringLiteral("shape"), row_ ? 2 : 3);
            params.insert(QStringLiteral("x"), band.x());
            params.insert(QStringLiteral("y"), band.y());
            params.insert(QStringLiteral("width"), band.width());
            params.insert(QStringLiteral("height"), band.height());
            params.insert(QStringLiteral("mode"), selectionModeString(mode_));
            params.insert(QStringLiteral("feather"), feather_);
            params.insert(QStringLiteral("antialias"), true);
            ctx.recordActionCommand(QStringLiteral("tool.marquee"), params);
            ctx.emitSelectionCommitted();
            if (selection_below_half(*view)) {
                QMessageBox::warning(ctx.canvas(), QObject::tr("Warning"),
                                     QObject::tr("No pixels are more than 50% selected"));
            }
        }
    }

    bool onEscape() override
    {
        if (!gesture_) {
            return false;
        }
        gesture_->ignoreReleaseUntilPress();
        clearGesture();
        return true;
    }

    void onDeactivate(ToolServices&) override { onEscape(); }
    void onSessionCancelled(ToolServices&) override { onEscape(); }

    void onDocumentRefreshed(ToolServices& ctx) override
    {
        if (gesture_ && !targetCurrent(ctx)) {
            onEscape();
        }
    }

    bool hasCanvasContextMenu() const override { return true; }
    QMenu* buildContextMenu(ToolServices& ctx, const QPointF& imagePos) override
    {
        return selectionCanvasMenu(ctx, imagePos);
    }

private:
    bool targetCurrent(const ToolServices& ctx) const
    {
        PictureView* view = ctx.view();
        return view && view == target_ && view->selection_revision() == revision_
            && QSize(view->document_width(), view->document_height()) == size_;
    }

    void clearGesture()
    {
        if (ImageView* canvas = gesture_->canvas()) {
            canvas->clearSelectionPreview();
        }
        gesture_->setDragging(false);
        gesture_ = nullptr;
        target_ = nullptr;
        previewBand_ = {};
        committedContour_ = {};
    }

    bool row_;
    std::shared_ptr<SelectionOptions> selection_;
    ToolServices* gesture_ = nullptr;
    PictureView* target_ = nullptr;
    quint64 revision_ = 0;
    QSize size_;
    QRect previewBand_;
    QPainterPath committedContour_;
    SelectionMode mode_ = SelectionMode::New;
    double feather_ = 0.0;
};

// Freehand Lasso: the mask grows with each move until release.
class LassoToolHandler : public ToolHandler {
public:
    explicit LassoToolHandler(std::shared_ptr<SelectionOptions> selection)
        : selection_(std::move(selection))
    {
        addOptions(selection_.get());
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        ctx.setDragMode(ctx.resolveSelectionMode(mods, v->has_selection()));
        if (!v->begin_lasso(selectionModeString(ctx.dragMode()))) {
            return true;
        }
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        last_ = imagePos;
        lassoPolygon_.clear();
        lassoPolygon_ << imagePos;
        if (ImageView* canvas = ctx.canvas()) {
            canvas->setLassoShapePreview({lassoPolygon_});
        }
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        PictureView* v = ctx.view();
        if (!v) {
            return;
        }
        v->lasso_add_point(qRound(imagePos.x()), qRound(imagePos.y()));
        lassoPolygon_ << imagePos;
        if (ImageView* canvas = ctx.canvas()) {
            canvas->setLassoShapePreview({lassoPolygon_});
        }
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        PictureView* v = ctx.view();
        const bool click = lassoPolygon_.size() < 3;
        const bool committed =
            !click && v
            && selection_end_lasso_aa(*v, selection_->feather(), selection_->antiAlias());
        if (click && v) {
            v->cancel_lasso();
            clickDeselect(ctx, v);
        }
        if (committed) {
            QJsonObject params;
            params.insert(QStringLiteral("points"), pointArray(lassoPolygon_));
            params.insert(QStringLiteral("mode"), selectionModeString(ctx.dragMode()));
            params.insert(QStringLiteral("feather"), selection_->feather());
            params.insert(QStringLiteral("antialias"), selection_->antiAlias());
            ctx.recordActionCommand(QStringLiteral("tool.lasso"), params);
        }
        lassoPolygon_.clear();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSelectionPreview();
        }
        if (committed) {
            ctx.emitSelectionCommitted();
        }
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        if (PictureView* v = ctx.view()) {
            v->cancel_lasso();
        }
        lassoPolygon_.clear();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSelectionPreview();
        }
    }

    bool hasCanvasContextMenu() const override { return true; }
    QMenu* buildContextMenu(ToolServices& ctx, const QPointF& imagePos) override
    {
        return selectionCanvasMenu(ctx, imagePos);
    }

private:
    QPointF last_;
    QPolygonF lassoPolygon_;
    std::shared_ptr<SelectionOptions> selection_;
};

// Polygonal Lasso: click to add vertices, close on the first vertex or a rapid
// second click near the last one, commit on Enter, discard on Escape.
class PolygonalLassoToolHandler : public ToolHandler {
public:
    explicit PolygonalLassoToolHandler(std::shared_ptr<SelectionOptions> selection)
        : selection_(std::move(selection))
    {
        addOptions(selection_.get());
    }

    void onActivate(ToolServices& ctx) override { ctx_ = &ctx; }

    void onDeactivate(ToolServices& ctx) override
    {
        if (polygonInProgress_) {
            cancel(ctx);
        }
        ctx_ = nullptr;
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        if (polygonInProgress_) {
            cancel(ctx);
        }
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        ctx_ = &ctx;
        const double zoom = ctx.canvas() ? std::max(ctx.canvas()->zoom(), 1e-6) : 1.0;
        const double closeRadius = kPolygonCloseRadius / zoom;
        const bool nearFirst = !polygonPoints_.isEmpty()
            && within_radius(imagePos, polygonPoints_.first(), closeRadius);
        const bool nearLast = polygonClock_.isValid()
            && within_radius(imagePos, lastPolygonPress_, closeRadius);
        const bool closeClick = polygonInProgress_ && nearFirst;
        const bool doubleClick = polygonInProgress_ && polygonClock_.isValid()
            && polygonClock_.elapsed() <= QApplication::doubleClickInterval() && nearLast;
        if (closeClick || doubleClick) {
            close(ctx);
            return true;
        }
        if (!polygonInProgress_) {
            ctx.setDragMode(ctx.resolveSelectionMode(mods, v->has_selection()));
            if (!v->begin_lasso(selectionModeString(ctx.dragMode()))) {
                return true;
            }
            polygonInProgress_ = true;
            polygonPoints_.clear();
        }
        // ponytail: CS6's Shift 45-degree segment snap is deferred; a plain
        // click adds the vertex at the pointer.
        polygonPoints_ << imagePos;
        lastPolygonPress_ = imagePos;
        polygonClock_.restart();
        v->lasso_add_point(qRound(imagePos.x()), qRound(imagePos.y()));
        if (ImageView* canvas = ctx.canvas()) {
            canvas->setLassoPreview({polygonPoints_}, false, /*solid=*/true);
        }
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (polygonInProgress_) {
            if (ImageView* canvas = ctx.canvas()) {
                QPolygonF preview = polygonPoints_;
                preview << imagePos;
                canvas->setLassoPreview({preview}, false, /*solid=*/true);
            }
        }
    }

    bool onFinishPath() override
    {
        if (!polygonInProgress_) {
            return false;
        }
        if (ctx_) {
            close(*ctx_);
        }
        return true;
    }

    bool onEscape() override
    {
        if (!polygonInProgress_) {
            return false;
        }
        if (ctx_) {
            cancel(*ctx_);
        }
        return true;
    }

private:
    void close(ToolServices& ctx)
    {
        PictureView* v = ctx.view();
        const bool enough = polygonPoints_.size() >= 3;
        const bool committed =
            enough && v
            && selection_end_lasso_aa(*v, selection_->feather(), selection_->antiAlias());
        if (v && !committed) {
            v->cancel_lasso();
        }
        if (committed) {
            QJsonObject params;
            params.insert(QStringLiteral("points"), pointArray(polygonPoints_));
            params.insert(QStringLiteral("mode"), selectionModeString(ctx.dragMode()));
            params.insert(QStringLiteral("feather"), selection_->feather());
            params.insert(QStringLiteral("antialias"), selection_->antiAlias());
            ctx.recordActionCommand(QStringLiteral("tool.lasso"), params);
        }
        polygonInProgress_ = false;
        polygonPoints_.clear();
        polygonClock_.invalidate();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSelectionPreview();
        }
        if (committed) {
            ctx.emitSelectionCommitted();
        } else if (!enough) {
            clickDeselect(ctx, v);
        }
    }

    void cancel(ToolServices& ctx)
    {
        polygonInProgress_ = false;
        polygonPoints_.clear();
        polygonClock_.invalidate();
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSelectionPreview();
        }
        if (PictureView* v = ctx.view()) {
            v->cancel_lasso();
        }
    }

    bool hasCanvasContextMenu() const override { return true; }
    QMenu* buildContextMenu(ToolServices& ctx, const QPointF& imagePos) override
    {
        return selectionCanvasMenu(ctx, imagePos);
    }

    QPolygonF polygonPoints_;
    QPointF lastPolygonPress_;
    QElapsedTimer polygonClock_;
    bool polygonInProgress_ = false;
    ToolServices* ctx_ = nullptr;
    std::shared_ptr<SelectionOptions> selection_;
};

} // namespace

QMenu* selectionCanvasMenu(ToolServices& ctx, const QPointF& imagePos)
{
    Q_UNUSED(imagePos);
    QWidget* parent = ctx.canvas();
    if (!parent) {
        return nullptr;
    }
    auto* menu = new QMenu(parent);
    const auto add = [menu, &ctx](const QString& label, const QString& id) {
        QAction* action = menu->addAction(label);
        ToolServices* services = &ctx;
        QObject::connect(action, &QAction::triggered, menu,
                         [services, id]() { services->requestCommand(id); });
    };
    add(QObject::tr("Deselect"), QString::fromLatin1(command_ids::SelectDeselect));
    add(QObject::tr("Inverse"), QString::fromLatin1(command_ids::SelectInverse));
    add(QObject::tr("Feather…"), QString::fromLatin1(command_ids::SelectModifyFeather));
    add(QObject::tr("Refine Edge…"),
        QString::fromLatin1(command_ids::SelectRefineEdge));
    return menu;
}

std::unique_ptr<ToolHandler> makeMarqueeToolHandler(std::shared_ptr<SelectionOptions> selection)
{
    return std::make_unique<MarqueeToolHandler>(false, std::move(selection));
}

std::unique_ptr<ToolHandler> makeEllipticalMarqueeToolHandler(
    std::shared_ptr<SelectionOptions> selection)
{
    return std::make_unique<MarqueeToolHandler>(true, std::move(selection));
}

std::unique_ptr<ToolHandler> makeSingleLineMarqueeToolHandler(
    bool row, std::shared_ptr<SelectionOptions> selection)
{
    return std::make_unique<SingleLineMarqueeToolHandler>(row, std::move(selection));
}

std::unique_ptr<ToolHandler> makeLassoToolHandler(std::shared_ptr<SelectionOptions> selection)
{
    return std::make_unique<LassoToolHandler>(std::move(selection));
}

std::unique_ptr<ToolHandler> makePolygonalLassoToolHandler(
    std::shared_ptr<SelectionOptions> selection)
{
    return std::make_unique<PolygonalLassoToolHandler>(std::move(selection));
}

} // namespace pictura
