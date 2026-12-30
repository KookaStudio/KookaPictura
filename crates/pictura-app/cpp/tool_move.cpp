#include "tool_handler.h"
#include "commands.h"

#include "file_drop_router.h"
#include "image_view.h"
#include "memory_refusal.h"
#include "move_drag.h"
#include "panels/layer_drag_mime.h"
#include "smart_guides.h"
#include "tools.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/selection_bridge.h"
#include "api/transform_bridge.h"

#include <QtCore/QDebug>
#include <QtCore/QElapsedTimer>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QObject>
#include <QtCore/QStringList>
#include <QtGui/QAction>
#include <QtGui/QDrag>
#include <QtGui/QImage>
#include <QtWidgets/QMenu>

#include <algorithm>
#include <memory>
#include <optional>

namespace pictura {

namespace {

// The box round `layer`'s non-transparent pixels in its own coordinates; the
// whole image when it has no alpha (or is not a 32-bit format).
QRectF contentBounds(const QImage& layer)
{
    if (layer.isNull()) {
        return QRectF();
    }
    QRect box = layer.rect();
    if (layer.hasAlphaChannel() && layer.depth() == 32) {
        int left = layer.width();
        int right = -1;
        int top = layer.height();
        int bottom = -1;
        for (int y = 0; y < layer.height(); ++y) {
            const auto* row = reinterpret_cast<const QRgb*>(layer.constScanLine(y));
            for (int x = 0; x < layer.width(); ++x) {
                if (qAlpha(row[x]) != 0) {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }
        }
        if (right < 0) {
            return QRectF();
        }
        box = QRect(QPoint(left, top), QPoint(right, bottom));
    }
    return QRectF(box);
}

// Move: whole-layer translate and, when a selection exists, the content move.
// Switching to the tool builds nothing: a press builds the drag preview, from
// the view when the layer is too large to bake whole (#1148).
class MoveToolHandler : public ToolHandler {
public:
    explicit MoveToolHandler(std::shared_ptr<MoveGroup> move)
        : move_(std::move(move))
    {
        addOptions(move_.get());
    }

    void onDeactivate(ToolServices& ctx) override
    {
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSmartGuides();
        }
        pendingDuplicate_ = false;
        duplicated_ = false;
        pressed_ = false;
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        releaseCarriedSelection(ctx, false);
        pressed_ = false;
        pendingDuplicate_ = false;
        duplicated_ = false;
        if (ImageView* canvas = ctx.canvas()) {
            canvas->clearSmartGuides();
        }
        if (PictureView* v = ctx.view()) {
            v->end_move_preview();
        }
    }

    // The Move canvas menu: with Auto Select off, every layer with a pixel under
    // the pointer (topmost first) picks that layer; Isolation Mode is always
    // offered.
    bool hasCanvasContextMenu() const override { return true; }
    QMenu* buildContextMenu(ToolServices& ctx, const QPointF& imagePos) override
    {
        ImageView* canvas = ctx.canvas();
        PictureView* v = ctx.view();
        if (!canvas || !v) {
            return nullptr;
        }
        auto* menu = new QMenu(canvas);
        ToolServices* services = &ctx;
        if (!move_->get().autoSelectOn) {
            const QStringList paths =
                layers_under_layer(*v, qRound(imagePos.x()), qRound(imagePos.y()));
            for (const QString& path : paths) {
                const QString name = layer_name_for_path(*v, path);
                QAction* action = menu->addAction(escapeMnemonics(name.isEmpty() ? path : name));
                QObject::connect(action, &QAction::triggered, menu,
                        [services, path]() { services->selectLayer(path); });
            }
            if (!paths.isEmpty()) {
                menu->addSeparator();
            }
        }
        QAction* isolate = menu->addAction(QObject::tr("Isolation Mode"));
        QObject::connect(isolate, &QAction::triggered, menu,
                [services]() { services->requestIsolationMode(); });
        return menu;
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        grab_ = imagePos;
        const bool alt = mods.testFlag(Qt::AltModifier);
        // A selection reaching every pixel the layer shows (a fill made
        // through a feathered selection) moves the whole layer and carries the
        // selection along; a cut would leave the fringe behind (#1778).
        carrySelection_ = !alt && v->has_selection() && pictura::move_carries_selection(*v);
        if (v->has_selection() && !carrySelection_
            && pictura::selection_content_movable(*v, alt)) {
            ctx.beginContentMove(v, imagePos, alt);
            return true;
        }
        // A type or shape layer, or a locked target, cannot move its selected
        // pixels: fall through to the whole-layer move, which moves the type
        // content with its box and refuses a position lock cleanly instead of
        // previewing a content move the engine would then refuse.
        const MoveOptions moveOptions = move_->get();
        // A held Ctrl flips Auto-Select for this press, as CS6 does.
        const bool autoSelect = moveOptions.autoSelectOn != mods.testFlag(Qt::ControlModifier);
        if (autoSelect) {
            const QString hit = auto_select_layer(
                *v, qRound(imagePos.x()), qRound(imagePos.y()), moveOptions.autoSelect == 0);
            if (!hit.isEmpty() && hit != layer_selection_anchor(*v)) {
                ctx.selectLayer(hit);
                carrySelection_ =
                    !alt && v->has_selection() && pictura::move_carries_selection(*v);
            }
        }
        QElapsedTimer pressClock;
        pressClock.start();
        sourcePath_ = layer_selection_anchor(*v);
        const bool prepared = v->begin_move_preview();
        pendingDuplicate_ = alt;
        duplicated_ = false;
        // A layer the move preview cannot take (a group or a nested layer)
        // still leaves for another document.
        pressed_ = true;
        const qint64 pressNs = pressClock.nsecsElapsed();
        if (qEnvironmentVariableIsSet("PICTURA_PRESS_TRACE") || pressNs > 8000000) {
            qWarning("[move-press] begin_move_preview hit=%d work=%.1fms",
                     (prepared && v->move_preview_cache_hit()) ? 1 : 0, pressNs / 1e6);
        }
        if (!prepared) {
            if (edit_refused_for_memory()) {
                ctx.refused(moveMemoryRefusalMessage());
            }
            return true;
        }
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        last_ = imagePos;
        pressPos_ = imagePos;
        totalDelta_ = QPointF();
        rawDelta_ = QPointF();
        ImageView* canvas = ctx.canvas();
        snapQuery_ = SnapQuery{};
        snapQuery_.excludeLayers = pictura::move_group_paths(*v);
        // A drag of the anchor's unlinked mask, or of the anchor alone, stays a
        // one-layer step whatever else is selected.
        sourcePaths_ = snapQuery_.excludeLayers == QStringList{sourcePath_}
            ? QStringList()
            : selected_layer_paths(*v);
        referenceRects_ = canvas && canvas->smartGuidesEnabled()
            ? smartGuideReferences(*v, snapQuery_.excludeLayers)
            : QList<QRectF>();
        if (canvas) {
            showPreview(*canvas, *v);
        }
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        // ponytail: an Alt clone already inserted into the source stays a local
        // move; CS6 would carry it across without the clone.
        if (pressed_ && !duplicated_ && ctx.canvas()
            && FileDropRouter::otherDocumentAt(
                ctx.canvas()->mapToGlobal(ctx.canvas()->imageToWidget(imagePos)).toPoint(),
                ctx.view(), ctx.canvas())) {
            dragToDocument(ctx);
            return;
        }
        if (!ctx.dragging()) {
            return;
        }
        rawDelta_ += imagePos - last_;
        last_ = imagePos;
        // Defer the Alt clone to the first real movement, so a bare Alt press
        // with no movement inserts nothing. The clone appears with the preview
        // rebuilt for the copy, then follows the pointer like the source did.
        if (pendingDuplicate_
            && (qRound(rawDelta_.x()) != 0 || qRound(rawDelta_.y()) != 0)) {
            pendingDuplicate_ = false;
            PictureView* v = ctx.view();
            if (v && v->begin_move_duplicate()) {
                duplicated_ = true;
                if (ImageView* canvas = ctx.canvas()) {
                    showPreview(*canvas, *v);
                }
            }
        }
        PictureView* v = ctx.view();
        ImageView* canvas = ctx.canvas();
        if (v && canvas) {
            const QRectF moving = bounds_.translated(rawDelta_);
            const SmartGuideResult guides = mergeSnap(
                canvas->smartGuidesEnabled()
                    ? smartGuideSnap(moving, referenceRects_,
                                     QSizeF(v->document_width(), v->document_height()),
                                     canvas->zoom(), ctx.smartGuidePullPx())
                    : SmartGuideResult{},
                moving, ctx.snapTargets(snapQuery_));
            totalDelta_ = rawDelta_ + guides.snap;
            canvas->setSmartGuides(guides.lines, guides.gaps);
            if (move_preview_follow(*v, qRound(totalDelta_.x()), qRound(totalDelta_.y()))) {
                canvas->setMovePreviewLayer(v->move_preview_layer(),
                                            QPointF(v->move_preview_x(), v->move_preview_y()));
            }
            canvas->setMovePreviewDelta(totalDelta_);
            if (carrySelection_) {
                canvas->setSelectionContourOffset(
                    QPointF(qRound(totalDelta_.x()), qRound(totalDelta_.y())));
            }
            // ΔX / ΔY in the rulers' unit, by the pointer.
            const QPointF offset(qRound(totalDelta_.x()), qRound(totalDelta_.y()));
            canvas->setDragSizeHint(canvas->offsetReadout(offset), imagePos);
            ctx.setGestureReadout(GestureReadout::line(pressPos_, pressPos_ + offset));
        }
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        pressed_ = false;
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        bool committed = false;
        bool moved = false;
        if (PictureView* v = ctx.view()) {
            v->end_move_preview();
            const int dx = qRound(totalDelta_.x());
            const int dy = qRound(totalDelta_.y());
            if (dx != 0 || dy != 0) {
                // A large commit composites on a worker and keeps the preview
                // until `moveCommitted`; a small one reports it before returning.
                moved = v->commit_move(dx, dy);
                committed = moved && pictura::move_composite_pending(*v);
                if (moved) {
                    QJsonObject params;
                    params.insert(QStringLiteral("dx"), dx);
                    params.insert(QStringLiteral("dy"), dy);
                    params.insert(QStringLiteral("duplicate"), duplicated_);
                    params.insert(QStringLiteral("layerPath"), sourcePath_);
                    if (sourcePaths_.size() > 1) {
                        params.insert(QStringLiteral("layerPaths"),
                                      QJsonArray::fromStringList(sourcePaths_));
                    }
                    ctx.recordActionCommand(QStringLiteral("tool.move"), params);
                }
                if (edit_refused_for_memory()) {
                    ctx.refused(moveMemoryRefusalMessage());
                }
            }
        }
        releaseCarriedSelection(ctx, moved);
        pendingDuplicate_ = false;
        if (ImageView* canvas = ctx.canvas()) {
            if (!committed) {
                canvas->endMovePreview();
            }
            canvas->clearDragSizeHint();
            canvas->clearSmartGuides();
        }
    }

private:
    // Drop the carried outline's drag offset; a committed move translated the
    // selection itself, so the overlay rebuilds from it.
    void releaseCarriedSelection(ToolServices& ctx, bool moved)
    {
        if (!carrySelection_) {
            return;
        }
        carrySelection_ = false;
        if (ImageView* canvas = ctx.canvas()) {
            canvas->setSelectionContourOffset(QPointF());
        }
        if (moved) {
            ctx.emitSelectionCommitted();
        }
    }

    // The pointer reached another document's tab or canvas: drop the in-canvas move and
    // carry the layer on as a Layers-panel drag, which the frame's drop router
    // copies into whichever document takes the drop.
    void dragToDocument(ToolServices& ctx)
    {
        const bool moving = ctx.dragging();
        ctx.setDragging(false);
        // QDrag::exec takes the mouse, so the release that would clear it may never come.
        ctx.setGestureReadout({});
        pressed_ = false;
        pendingDuplicate_ = false;
        releaseCarriedSelection(ctx, false);
        PictureView* v = ctx.view();
        ImageView* canvas = ctx.canvas();
        if (!v || !canvas) {
            return;
        }
        if (moving) {
            canvas->endMovePreview();
            canvas->clearDragSizeHint();
            canvas->clearSmartGuides();
            v->end_move_preview();
        }
        // The target's anchor, so a multi-layer selection can cross as a drag.
        const QString path = layer_selection_anchor(*v);
        if (path.isEmpty()) {
            return;
        }
        auto* drag = new QDrag(canvas);
        QMimeData* mime = makeLayerDragMime(v, QStringList{path});
        // The press point, so a canvas drop lands the copies under the pointer.
        setMoveGrab(mime, grab_);
        drag->setMimeData(mime);
        // Blocks until the drop; the router may switch the active document, so
        // neither `ctx` nor `canvas` is touched afterwards.
        drag->exec(Qt::CopyAction);
    }

    // Hand the prepared preview to the canvas, with the moving layer's content
    // box as marching ants, as CS6 draws.
    void showPreview(ImageView& canvas, PictureView& v)
    {
        const QImage layer = v.move_preview_layer();
        const QPointF origin(v.move_preview_x(), v.move_preview_y());
        const ::rust::Vec<int32_t> aboveOrigin = move_preview_above_origin(v);
        std::optional<QPoint> abovePos;
        if (aboveOrigin.size() == 2) {
            abovePos = QPoint(aboveOrigin[0], aboveOrigin[1]);
        }
        canvas.beginMovePreview(v.move_preview_base(), layer, origin,
                                v.move_preview_opacity() / 255.0,
                                transform_api::previewBaseOrigin(v), move_preview_scale(v),
                                v.move_preview_above(), abovePos,
                                move_preview_above_scale(v), true,
                                move_preview_source_composition(v));
        // A view preview covers part of the layer, so Rust reports its box. A
        // full image is scanned once per image.
        const ::rust::Vec<int32_t> content = move_preview_content_extents(v);
        if (content.size() == 4) {
            bounds_ = QRectF(QPointF(content[0], content[1]), QPointF(content[2], content[3]));
        } else {
            if (layer.cacheKey() != boundsKey_) {
                boundsKey_ = layer.cacheKey();
                localBounds_ = contentBounds(layer);
            }
            bounds_ = localBounds_.translated(origin);
        }
        canvas.setMoveOutline(bounds_);
    }

    QPointF last_;
    QPointF pressPos_;
    // The image point of the press, carried by a drag into another document.
    QPointF grab_;
    // The pointer's travel; `totalDelta_` is that plus the smart-guide snap.
    QPointF rawDelta_;
    QPointF totalDelta_;
    QList<QRectF> referenceRects_;
    // The moving layers, left out of the Snap To layer targets.
    SnapQuery snapQuery_;
    qint64 boundsKey_ = 0;
    QRectF localBounds_;
    // The moving content's box in document space at the press.
    QRectF bounds_;
    // Alt is armed at press; the clone is inserted on the first non-zero move.
    bool pendingDuplicate_ = false;
    bool duplicated_ = false;
    // The button went down with no selection: a drag may leave for a tab.
    bool pressed_ = false;
    // The drag moves the whole layer and the selection with it (#1778).
    bool carrySelection_ = false;
    // The anchor and the whole selection at the press, for a recorded action:
    // an Alt clone retargets the selection to the copies.
    QString sourcePath_;
    QStringList sourcePaths_;
    std::shared_ptr<MoveGroup> move_;
};

} // namespace

std::unique_ptr<ToolHandler> makeMoveToolHandler(std::shared_ptr<MoveGroup> move)
{
    return std::make_unique<MoveToolHandler>(std::move(move));
}

QString moveMemoryRefusalMessage()
{
    const auto limit = memoryLimitRefusal();
    const QString memory = limit
        ? QObject::tr("Could not move: Kooka Pictura's Memory Usage limit (%1 % of memory, %2) is "
                      "reached. Raise Memory Usage in Edit > Preferences > Performance, or close "
                      "other documents, then try again.")
              .arg(limit->percent)
              .arg(limit->ceiling)
        : QObject::tr("Could not move: not enough memory. Close other documents or free memory "
                      "and try again.");
    const QString scratchFull = QObject::tr("Could not move: the scratch disks are full. Free "
                                            "space on the scratch disks, then try again.");
    const QString unreadable = QObject::tr("Could not move: image data could not be read back "
                                           "from the scratch disk. Check the scratch disks, then "
                                           "try again.");
    const QString message = refusalMessage(last_refusal(), memory, scratchFull, unreadable);
    return message.isEmpty() ? memory : message;
}

} // namespace pictura
