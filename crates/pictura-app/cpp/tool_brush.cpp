#include "tool_handler.h"

#include "api/paint_api.h"
#include "api/paint_bridge.h"
#include "memory_refusal.h"
#include "paint_tip.h"
#include "pictura_debug_timing.h"
#include "tools.h"

#include "api/view_bridge.h"

#include <QtCore/QObject>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QGuiApplication>

#include <memory>
#include <optional>

namespace pictura {

namespace {

// Brush and Pencil share this handler; `aliased_` selects the hard-edged
// Pencil rasterisation.
class BrushToolHandler : public ToolHandler {
public:
    BrushToolHandler(bool aliased, std::shared_ptr<PaintOptions> paint)
        : aliased_(aliased)
        , paint_(std::move(paint))
    {
        addOptions(paint_.get());
        holdTimer_.setInterval(kAirbrushHoldDabMs);
        QObject::connect(&holdTimer_, &QTimer::timeout, &holdTimer_, [this] {
            if (stroke_) {
                stroke_->hold();
                updateTipWear();
            }
        });
        // A release can be lost with the focus; the stroke then waits for the
        // next release or tool switch, but stops painting now.
        QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, &holdTimer_,
                         [this](Qt::ApplicationState state) {
                             if (state != Qt::ApplicationActive) {
                                 holdTimer_.stop();
                             }
                         });
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        // Transient Alt eyedropper: sample the pointer without starting a
        // stroke, leaving the active tool unchanged.
        if (mods.testFlag(Qt::AltModifier)) {
            const QPoint pixel = pixelAt(imagePos);
            const quint32 argb = v->sample_argb(pixel.x(), pixel.y());
            if (argb != 0) {
                ctx.sampledForeground(QColor::fromRgb(argb));
            }
            return true;
        }
        {
            pictura::ScopedTimer t("cxx_begin_brush (call)");
            stroke_ = paint_api::beginBrush(*v, quint32(ctx.foreground().rgba()),
                                            quint32(ctx.background().rgba()), paintTip(*paint_),
                                            paint_->opacity(), paint_->flow(), paint_->mode(),
                                            aliased_ || paint_->aliased(),
                                            aliased_ && paint_->autoErase(),
                                            paint_->pressureSize(), paint_->pressureOpacity(),
                                            paint_->sampledPreset());
        }
        if (!stroke_) {
            if (edit_refused_for_memory()) {
                ctx.refused(memoryRefusalMessage(QObject::tr("paint")));
            } else if (activePixelLocked(v)) {
                ctx.refused(QObject::tr("Could not paint: the layer's pixels are locked."));
            } else if (!v->active_layer_visible()) {
                ctx.refused(QObject::tr("Could not paint: the active layer is invisible."));
            } else if (v->active_layer_path().isEmpty()) {
                ctx.refused(QObject::tr("Could not paint: select a single layer first."));
            }
            return true;
        }
        openingWear_ = paint_->media().wear;
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        {
            pictura::ScopedTimer t("cxx_paint_dab (call)");
            stroke_->dab(imagePos.x(), imagePos.y(), ctx.pressure(), ctx.tiltX(), ctx.tiltY(),
                         ctx.pointerRotation(), ctx.stylusWheel());
            updateTipWear();
        }
        // The Pencil has no Airbrush option even though it shares PaintOptions.
        if (!aliased_ && paint_->airbrush()) {
            holdTimer_.start();
        }
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging() || !stroke_) {
            return;
        }
        pictura::ScopedTimer t("cxx_paint_dab (call)");
        stroke_->dab(imagePos.x(), imagePos.y(), ctx.pressure(), ctx.tiltX(), ctx.tiltY(),
                         ctx.pointerRotation(), ctx.stylusWheel());
        updateTipWear();
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        holdTimer_.stop();
        if (stroke_) {
            pictura::ScopedTimer t("cxx_end_paint (call)");
            finishStroke();
        }
    }

    // The paint tool's canvas menu is the options-bar Brush Preset picker; the
    // frame owns it.
    bool hasCanvasContextMenu() const override { return true; }
    void onContextMenu(ToolServices& ctx, const QPointF& imagePos,
                       const QPoint& globalPos) override
    {
        (void)imagePos;
        ctx.requestBrushPicker(globalPos);
    }

    // Finish any open stroke before the handler stops owning the canvas, so a
    // tool switch mid-drag commits it instead of leaving the Stroke to be torn
    // down later (its destructor calls back into the view).
    void onDeactivate(ToolServices& ctx) override
    {
        holdTimer_.stop();
        if (stroke_) {
            finishStroke();
        }
        ctx.setDragging(false);
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        holdTimer_.stop();
        if (stroke_) {
            stroke_->abandon();
            stroke_.reset();
            paint_->setErodibleWear(openingWear_);
        }
        ctx.setDragging(false);
    }

private:
    void updateTipWear()
    {
        if (paint_->media().kind == 1) {
            const double wear = stroke_->erodibleWear();
            if (wear >= 0.0) {
                paint_->setErodibleWear(wear);
            }
        }
    }

    void finishStroke()
    {
        updateTipWear();
        if (!stroke_->finish()) {
            paint_->setErodibleWear(openingWear_);
        }
        stroke_.reset();
    }

    double openingWear_ = 0.0;
    bool aliased_;
    std::optional<paint_api::Stroke> stroke_;
    std::shared_ptr<PaintOptions> paint_;
    QTimer holdTimer_;
};

}

std::unique_ptr<ToolHandler> makeBrushToolHandler(bool aliased, std::shared_ptr<PaintOptions> paint)
{
    return std::make_unique<BrushToolHandler>(aliased, std::move(paint));
}

} // namespace pictura
