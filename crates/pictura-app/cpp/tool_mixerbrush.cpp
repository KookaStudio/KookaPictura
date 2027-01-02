// Mixer Brush: wet paint that mixes the brush's reservoir with the canvas under
// it (Wet / Load / Mix / Flow). The stroke is the Brush's live stroke begun
// with `begin_mixer_brush` (`cxxqt_object/paint_tools.rs`); the reservoir lives
// on the controller so it carries from one stroke to the next unless the bar's
// Load / Clean after-stroke toggles say otherwise. Alt-click loads the brush
// from the image. Ported from photorust's mixer stroke handling.

#include "tool_handler.h"

#include "api/paint_api.h"
#include "paint_tip.h"
#include "pictura_debug_timing.h"
#include "tools.h"

#include "api/paint_bridge.h"

#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QGuiApplication>
#include <QtGui/QKeyEvent>
#include <QtGui/private/qkeymapper_p.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

namespace pictura {

namespace {

class MixerBrushToolHandler : public ToolHandler {
public:
    MixerBrushToolHandler(std::shared_ptr<PaintOptions> paint, std::shared_ptr<MixerGroup> mixer)
        : paint_(std::move(paint))
        , mixer_(std::move(mixer))
    {
        addOptions(paint_.get());
        addOptions(mixer_.get());
        holdTimer_.setInterval(kAirbrushHoldDabMs);
        QObject::connect(&holdTimer_, &QTimer::timeout, &holdTimer_, [this] {
            if (stroke_ && strokeView_) {
                stroke_->hold();
            }
        });
        QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, &holdTimer_,
                         [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive) {
                holdTimer_.stop();
            }
        });
    }

    ~MixerBrushToolHandler() override
    {
        if (stroke_ && !strokeView_) {
            stroke_->abandon();
        }
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        if (stroke_) {
            finishStroke(ctx);
        }
        if (mods.testFlag(Qt::AltModifier)) {
            MixerOptions options = mixer_->get();
            std::uint32_t reservoir = 0;
            const QPoint pixel = pixelAt(imagePos);
            QImage load = sample_mixer_load(*v, pixel.x(), pixel.y(),
                                            paintTip(*paint_), options.solidLoad, reservoir);
            if (reservoir != 0) {
                options.reservoir = QColor::fromRgba(reservoir);
                options.sampledLoad = std::move(load);
                mixer_->set(options);
            }
            return true;
        }
        const MixerOptions o = mixer_->get();
        PaintTip tip = paintTip(*paint_);
        if (paint_->pressureSize()) {
            // PaintDynamics uses the engine Control indices: 2 is Pen Pressure.
            tip.dynamics.shape_enabled = true;
            tip.dynamics.size_control = 2;
        }
        // The bar has no Mode or Opacity, so a stroke is Normal at 100 % rather
        // than inheriting what the Brush last set on the shared options.
        {
            pictura::ScopedTimer beginTimer("cxx_begin_mixer_brush (call)");
            stroke_.emplace(*v, [&] {
                return begin_mixer_brush(*v, o.reservoir.rgba(), o.sampledLoad, tip,
                                         o.wet, o.load, o.mix, o.flow, o.sampleAllLayers, 100,
                                         QStringLiteral("normal"));
            });
        }
        if (!stroke_->open()) {
            stroke_.reset();
            if (activePixelLocked(v)) {
                ctx.refused(QObject::tr("Could not paint: the layer's pixels are locked."));
            } else if (!v->active_layer_visible()) {
                ctx.refused(QObject::tr("Could not paint: the active layer is invisible."));
            } else if (v->active_layer_path().isEmpty()) {
                ctx.refused(QObject::tr("Could not paint: select a single layer first."));
            }
            return true;
        }
        strokeView_ = v;
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        {
            pictura::ScopedTimer t("cxx_paint_dab (call)");
            stroke_->dab(imagePos.x(), imagePos.y(), ctx.pressure(), ctx.tiltX(), ctx.tiltY(),
                         ctx.pointerRotation(), ctx.stylusWheel());
        }
        if (paint_->airbrush()) {
            holdTimer_.start();
        }
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging() || !stroke_ || !strokeView_) {
            return;
        }
        pictura::ScopedTimer t("cxx_paint_dab (call)");
        stroke_->dab(imagePos.x(), imagePos.y(), ctx.pressure(), ctx.tiltX(), ctx.tiltY(),
                     ctx.pointerRotation(), ctx.stylusWheel());
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        finishStroke(ctx);
    }

    void onDeactivate(ToolServices& ctx) override
    {
        finishStroke(ctx);
    }

    void onDocumentRefreshed(ToolServices& ctx) override
    {
        if (stroke_ && strokeView_.data() != ctx.view()) {
            finishStroke(ctx);
        }
    }

    void onSessionCancelled(ToolServices& ctx) override
    {
        holdTimer_.stop();
        if (stroke_) {
            stroke_->abandon();
            stroke_.reset();
            strokeView_.clear();
            ctx.setDragging(false);
        }
    }

    // The Mixer Brush shares the paint tools' brush popup on a canvas right-click.
    bool hasCanvasContextMenu() const override { return true; }
    void onContextMenu(ToolServices& ctx, const QPointF& imagePos,
                       const QPoint& globalPos) override
    {
        (void)imagePos;
        ctx.requestBrushPicker(globalPos);
    }

private:
    void finishStroke(ToolServices& ctx)
    {
        holdTimer_.stop();
        if (!stroke_) {
            return;
        }
        ctx.setDragging(false);
        auto stroke = std::move(*stroke_);
        stroke_.reset();
        PictureView* view = strokeView_.data();
        strokeView_.clear();
        if (!view) {
            stroke.abandon();
            return;
        }
        const QColor carried = QColor::fromRgba(mixer_reservoir(*view));
        const QImage carriedLoad = mixer_sampled_load(*view);
        {
            pictura::ScopedTimer t("cxx_end_paint (call)");
            stroke.finish();
        }
        const MixerOptions o = mixer_->get();
        if (o.cleanAfterStroke) {
            setReservoir(QColor(Qt::transparent));
        } else if (o.loadAfterStroke) {
            setReservoir(ctx.foreground());
        } else {
            MixerOptions options = o;
            options.reservoir = carried;
            options.sampledLoad = carriedLoad;
            mixer_->set(options);
        }
    }

    void setReservoir(const QColor& color)
    {
        MixerOptions options = mixer_->get();
        options.reservoir = color;
        options.sampledLoad = QImage();
        mixer_->set(options);
    }

    std::optional<paint_api::Stroke> stroke_;
    QPointer<PictureView> strokeView_;
    std::shared_ptr<PaintOptions> paint_;
    std::shared_ptr<MixerGroup> mixer_;
    QTimer holdTimer_;
};

} // namespace

bool ToolController::filterMixerNumericShortcut(QKeyEvent* key)
{
    const auto mods = key->modifiers() & ~Qt::KeypadModifier;
    const bool validMods = mods == Qt::NoModifier || mods == Qt::ShiftModifier
        || mods == (Qt::AltModifier | Qt::ShiftModifier);
    int digit = key->key() >= Qt::Key_0 && key->key() <= Qt::Key_9
        ? key->key() - Qt::Key_0 : -1;
    if (digit < 0 && validMods) {
        for (const auto candidate : QKeyMapper::possibleKeys(key)) {
            if ((candidate.keyboardModifiers() & ~Qt::KeypadModifier) == mods
                && candidate.key() >= Qt::Key_0 && candidate.key() <= Qt::Key_9) {
                digit = candidate.key() - Qt::Key_0;
                break;
            }
        }
    }
    if (validMods && digit >= 0) {
        key->accept();
        if (key->type() == QEvent::ShortcutOverride || key->isAutoRepeat()) return true;
        auto* group = optionsFor<MixerGroup>(ToolId::MixerBrush);
        if (!group) return true;
        MixerOptions options = group->get();
        const bool pair = mixerDigitTime_.isValid() && !mixerDigitTime_.hasExpired(500)
            && mixerDigitModifiers_ == mods;
        const int value = pair ? mixerFirstDigit_ * 10 + digit : (digit == 0 ? 100 : digit * 10);
        if (mods == Qt::NoModifier) {
            options.wet = value;
            if (pair && mixerFirstDigit_ == 0 && digit == 0) options.mix = 0;
        } else if (mods == Qt::ShiftModifier) {
            options.flow = value;
        } else {
            options.mix = value;
        }
        group->set(options);
        if (pair) mixerDigitTime_.invalidate();
        else {
            mixerFirstDigit_ = digit;
            mixerDigitModifiers_ = mods;
            mixerDigitTime_.start();
        }
        return true;
    }
    if (key->type() == QEvent::KeyPress && key->key() != Qt::Key_Shift && key->key() != Qt::Key_Alt)
        mixerDigitTime_.invalidate();
    return false;
}

std::unique_ptr<ToolHandler> makeMixerBrushToolHandler(std::shared_ptr<PaintOptions> paint,
                                                       std::shared_ptr<MixerGroup> mixer)
{
    return std::make_unique<MixerBrushToolHandler>(std::move(paint), std::move(mixer));
}

} // namespace pictura
