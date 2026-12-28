// Healing tools: Spot Healing Brush and Healing Brush. Both accumulate a
// coverage mask over the active layer while the pointer is down and run the
// final heal on release. The sampled brush previews temporary repairs from
// an offset source while dragging. Ported from photorust's healing
// tool handling onto the cxx-qt bridge in `cxxqt_object/healing.rs`.

#include "tool_handler.h"

#include "tools.h"
#include "image_view.h"

#include "api/layers_bridge.h"
#include "api/paint_bridge.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtGui/QPolygonF>

#include <memory>

namespace pictura {

PictureView* CloneSource::sampledView(const PictureView* target) const
{
    PictureView* view = sourceView.data();
    if (!view) return nullptr;
    const bool valid = view == target ? clone_source_is_local(*view, sourceGeneration)
                                      : view->document_generation() == sourceGeneration;
    return valid ? view : nullptr;
}

PictureView* CloneSource::healingView() const
{
    // Session cancellation invalidates healing samples even when the document
    // remains open and Clone Stamp can continue using its source.
    return healingSourceValid ? sampledView() : nullptr;
}

void CloneSourceOptions::setSample(PictureView& view, const QPoint& point)
{
    CloneSource source = active();
    source.source = point;
    source.hasSource = true;
    source.healingSourceValid = true;
    source.sourceView = &view;
    source.sourceGeneration = view.document_generation();
    source.hasOffset = false;
    setActive(source);
}

void CloneSourceOptions::invalidateHealingSources(const PictureView& view)
{
    bool invalidated = false;
    for (auto& slot : slots_) {
        if (slot.healingSourceValid && slot.sourceView.data() == &view) {
            slot.healingSourceValid = false;
            invalidated = true;
        }
    }
    if (invalidated && changed) {
        changed();
    }
}

namespace {

QJsonArray pointArray(const QPolygonF& points)
{
    QJsonArray out;
    for (const QPointF& point : points) {
        out.append(QJsonArray{qRound(point.x()), qRound(point.y())});
    }
    return out;
}

// The refusals shared by both healing tools, matching the Brush press path.
void refuseHeal(ToolServices& ctx, PictureView* v)
{
    if (!pictura::mask_edit_target_get(*v).isEmpty()) {
        ctx.refused(QObject::tr("Could not heal: a layer mask is the active target."));
    } else if (activePixelLocked(v)) {
        ctx.refused(QObject::tr("Could not heal: the layer's pixels are locked."));
    } else if (v->active_layer_path().isEmpty()) {
        ctx.refused(QObject::tr("Could not heal: select a single layer first."));
    } else {
        ctx.refused(QObject::tr("Could not heal: select a supported pixel layer and document mode."));
    }
}

// Spot Healing Brush: click or drag over a defect; the engine fills the region
// from its surroundings (Proximity Match / Create Texture / Content-Aware).
class SpotHealingToolHandler : public ToolHandler {
public:
    SpotHealingToolHandler(std::shared_ptr<PaintOptions> paint,
                           std::shared_ptr<HealingGroup> healing)
        : paint_(std::move(paint))
        , healing_(std::move(healing))
    {
        addOptions(paint_.get());
        addOptions(healing_.get());
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        PictureView* v = ctx.view();
        if (!v || !v->has_document()) {
            return true;
        }
        if (v->document_depth_bits() != 8) {
            ctx.refused(QObject::tr("Healing brushes are unavailable at this bit depth."));
            return true;
        }
        points_.clear();
        if (!healing_begin(*v, paint_->size(), paint_->hardness())) {
            refuseHeal(ctx, v);
            return true;
        }
        const HealingOptions options = healing_->get();
        if (options.spotSampleAll && !healing_set_source_current(*v, 2, false)) {
            healing_cancel(*v);
            ctx.refused(QObject::tr("Sample All Layers is unavailable for this document mode or for sources exceeding 4,194,304 pixels."));
            return true;
        }
        if (!healing_set_blend(*v, options.spotMode)) {
            healing_cancel(*v);
            ctx.refused(QObject::tr("This healing blend mode is unavailable for the document mode."));
            return true;
        }
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        healing_dab(*v, imagePos.x(), imagePos.y());
        points_ << imagePos;
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        if (PictureView* v = ctx.view()) {
            healing_dab(*v, imagePos.x(), imagePos.y());
            points_ << imagePos;
        }
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        PictureView* v = ctx.view();
        if (!v) {
            return;
        }
        if (!healing_commit(*v, healing_->get().spotType, false, 0, 0, false)) {
            healing_cancel(*v);
        } else {
            QJsonObject params;
            params.insert(QStringLiteral("size"), paint_->size());
            params.insert(QStringLiteral("hardness"), paint_->hardness());
            params.insert(QStringLiteral("spotType"), healing_->get().spotType);
            params.insert(QStringLiteral("points"), pointArray(points_));
            ctx.recordActionCommand(QStringLiteral("tool.spotHealing"), params);
        }
        points_.clear();
    }

    void onDeactivate(ToolServices& ctx) override
    {
        if (PictureView* v = ctx.view()) {
            healing_cancel(*v);
        }
        points_.clear();
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        if (PictureView* v = ctx.view()) {
            healing_cancel(*v);
        }
        points_.clear();
    }

    // The healing brushes share the canvas brush picker on right-click.
    bool hasCanvasContextMenu() const override { return true; }
    void onContextMenu(ToolServices& ctx, const QPointF&, const QPoint& globalPos) override
    {
        ctx.requestBrushPicker(globalPos);
    }

private:
    std::shared_ptr<PaintOptions> paint_;
    std::shared_ptr<HealingGroup> healing_;
    QPolygonF points_;
};

// Healing Brush: Alt-click sets a sample point, then paint to transplant that
// source's texture with the destination's lighting. `Aligned` keeps the sample
// offset across strokes; unchecked, each stroke re-anchors it to its own start.
class HealingBrushToolHandler : public ToolHandler {
public:
    HealingBrushToolHandler(std::shared_ptr<PaintOptions> paint,
                            std::shared_ptr<HealingGroup> healing,
                            std::shared_ptr<CloneSourceOptions> clone)
        : paint_(std::move(paint))
        , healing_(std::move(healing))
        , clone_(std::move(clone))
    {
        addOptions(paint_.get());
        addOptions(healing_.get());
        addOptions(clone_.get());
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v || !v->has_document()) {
            return true;
        }
        if (v->document_depth_bits() != 8) {
            ctx.refused(QObject::tr("Healing brushes are unavailable at this bit depth."));
            return true;
        }
        const HealingOptions options = healing_->get();
        if (mods.testFlag(Qt::AltModifier)) {
            if (options.source == 0) {
                clone_->setSample(*v, QPoint(qRound(imagePos.x()), qRound(imagePos.y())));
            }
            return true;
        }
        CloneSource slot = clone_->active();
        PictureView* sourceView = slot.healingView();
        if (options.source == 0) {
            if (!slot.hasSource || !sourceView) {
                ctx.refused(QObject::tr("Healing Brush: Alt-click to set a sample point first."));
                return true;
            }
            if (!options.aligned || !slot.hasOffset) {
                slot.anchor = QPoint(qRound(imagePos.x()), qRound(imagePos.y()));
                slot.offset = slot.source - slot.anchor;
                slot.hasOffset = true;
                clone_->setActive(slot);
            }
        }
        strokeSource_ = slot;
        strokePoints_ = QJsonArray();
        if (!healing_begin(*v, paint_->size(), paint_->hardness())) {
            refuseHeal(ctx, v);
            return true;
        }
        const int diffusion = options.useLegacy ? 0 : options.diffusion;
        strokeTip_ = {{QStringLiteral("size"), paint_->size()},
                      {QStringLiteral("hardness"), paint_->hardness()},
                      {QStringLiteral("spacing"), paint_->spacing()},
                      {QStringLiteral("tipAngle"), paint_->angle()},
                      {QStringLiteral("roundness"), paint_->roundness()},
                      {QStringLiteral("diffusion"), diffusion}};
        healing_configure_tip(*v, paint_->spacing(), paint_->angle(), paint_->roundness(), diffusion);
        sizeInput_ = paint_->pressureSize() ? int(HealingOptions::PenPressure) : options.sizeInput;
        bool sourceReady = true;
        if (options.source == 1) {
            sourceReady = healing_set_pattern(*v, options.pattern,
                {reinterpret_cast<const std::uint8_t*>(options.patternPreset.constData()),
                 size_t(options.patternPreset.size())});
        } else if (sourceView != v) {
            sourceReady = healing_set_source(*v, *sourceView, options.sample, options.ignoreAdjustments);
        } else if (options.sample != 0) {
            sourceReady = healing_set_source_current(*v, options.sample, options.ignoreAdjustments);
        }
        if (!sourceReady) {
            healing_cancel(*v);
            ctx.refused(QObject::tr("The selected healing source is unavailable for this document, has unsupported depth, or exceeds 4,194,304 pixels."));
            return true;
        }
        strokePattern_ = options.source == 1;
        if (!healing_set_blend(*v, options.mode)) {
            healing_cancel(*v);
            ctx.refused(QObject::tr("This healing blend mode is unavailable for the document mode."));
            return true;
        }
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        applyDab(*v, imagePos, ctx);
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        if (PictureView* v = ctx.view()) {
            applyDab(*v, imagePos, ctx);
        }
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        if (ctx.canvas()) {
            ctx.canvas()->clearHealingPreview();
        }
        PictureView* v = ctx.view();
        if (!v) {
            return;
        }
        const CloneSource& slot = strokeSource_;
        const double sx = slot.width / 100.0 * (slot.flipH ? -1.0 : 1.0);
        const double sy = slot.height / 100.0 * (slot.flipV ? -1.0 : 1.0);
        const bool committed = strokePattern_
            ? healing_commit(*v, 0, true, 0, 0, false)
            : healing_commit_transformed(*v, slot.offset.x(), slot.offset.y(),
                                         slot.anchor.x() + 0.5, slot.anchor.y() + 0.5,
                                         sx, sy, slot.angle);
        if (!committed) {
            healing_cancel(*v);
        } else if (!strokePattern_ && slot.healingView() == v) {
            QJsonObject params = strokeTip_;
            params.insert(QStringLiteral("offsetX"), slot.offset.x());
            params.insert(QStringLiteral("offsetY"), slot.offset.y());
            params.insert(QStringLiteral("anchorX"), slot.anchor.x() + 0.5);
            params.insert(QStringLiteral("anchorY"), slot.anchor.y() + 0.5);
            params.insert(QStringLiteral("scaleX"), sx);
            params.insert(QStringLiteral("scaleY"), sy);
            params.insert(QStringLiteral("angle"), slot.angle);
            params.insert(QStringLiteral("points"), strokePoints_);
            ctx.recordActionCommand(QStringLiteral("tool.healing"), params);
        }
        strokePoints_ = QJsonArray();
    }

    void onDeactivate(ToolServices& ctx) override
    {
        if (ctx.canvas()) {
            ctx.canvas()->clearHealingPreview();
        }
        if (PictureView* v = ctx.view()) {
            healing_cancel(*v);
        }
        strokePoints_ = QJsonArray();
    }

    void onHistoryRestored(ToolServices& ctx) override
    {
        onDeactivate(ctx);
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        onDeactivate(ctx);
        if (PictureView* v = ctx.view()) {
            clone_->invalidateHealingSources(*v);
        }
    }

    bool hasCanvasContextMenu() const override { return true; }
    void onContextMenu(ToolServices& ctx, const QPointF&, const QPoint& globalPos) override
    {
        ctx.requestBrushPicker(globalPos);
    }

private:
    void applyDab(PictureView& view, const QPointF& point, const ToolServices& ctx)
    {
        const double scale = diameterScale(ctx);
        healing_dab_scaled(view, point.x(), point.y(), scale);
        strokePoints_.append(QJsonArray{point.x(), point.y(), scale});
        if (strokePattern_ || !ctx.canvas()) {
            return;
        }
        const CloneSource& slot = strokeSource_;
        const double sx = slot.width / 100.0 * (slot.flipH ? -1.0 : 1.0);
        const double sy = slot.height / 100.0 * (slot.flipV ? -1.0 : 1.0);
        int x = qRound(point.x());
        int y = qRound(point.y());
        const QImage patch = healing_preview(view, slot.offset.x(), slot.offset.y(),
                                              slot.anchor.x() + 0.5, slot.anchor.y() + 0.5,
                                              sx, sy, slot.angle, x, y);
        if (!patch.isNull()) {
            ctx.canvas()->appendHealingPreview(QRect(QPoint(x, y), patch.size()), patch);
        }
    }

    double diameterScale(const ToolServices& ctx) const
    {
        switch (sizeInput_) {
        case HealingOptions::PenPressure: return ctx.pressure();
        case HealingOptions::StylusWheel: return ctx.backgroundEraserWheel();
        default: return 1.0;
        }
    }

    CloneSource strokeSource_;
    int sizeInput_ = HealingOptions::Off;
    bool strokePattern_ = false;
    std::shared_ptr<PaintOptions> paint_;
    std::shared_ptr<HealingGroup> healing_;
    std::shared_ptr<CloneSourceOptions> clone_;
    QJsonObject strokeTip_;
    QJsonArray strokePoints_;
};

} // namespace

std::unique_ptr<ToolHandler> makeSpotHealingToolHandler(std::shared_ptr<PaintOptions> paint,
                                                        std::shared_ptr<HealingGroup> healing)
{
    return std::make_unique<SpotHealingToolHandler>(std::move(paint), std::move(healing));
}

std::unique_ptr<ToolHandler> makeHealingToolHandler(std::shared_ptr<PaintOptions> paint,
                                                    std::shared_ptr<HealingGroup> healing,
                                                    std::shared_ptr<CloneSourceOptions> clone)
{
    return std::make_unique<HealingBrushToolHandler>(std::move(paint), std::move(healing), std::move(clone));
}

} // namespace pictura
