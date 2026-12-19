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
#include <QtGui/QColor>
#include <QtGui/QKeyEvent>
#include <QtGui/private/qkeymapper_p.h>

#include <memory>
#include <optional>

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
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        if (!v) {
            return true;
        }
        if (mods.testFlag(Qt::AltModifier)) {
            const int size = std::max(1, paint_->size());
            const QImage load = sample_mixer_load(*v, qRound(imagePos.x()),
                                                  qRound(imagePos.y()), size)
                                    .convertToFormat(QImage::Format_ARGB32);
            quint64 alpha = 0, red = 0, green = 0, blue = 0;
            for (int y = 0; y < load.height(); ++y) {
                for (int x = 0; x < load.width(); ++x) {
                    const QColor c = load.pixelColor(x, y);
                    alpha += c.alpha();
                    red += c.red() * c.alpha();
                    green += c.green() * c.alpha();
                    blue += c.blue() * c.alpha();
                }
            }
            if (alpha != 0) {
                MixerOptions options = mixer_->get();
                options.reservoir = QColor(int(red / alpha), int(green / alpha), int(blue / alpha),
                                           int(alpha / (quint64(size) * size)));
                // ponytail: the carried pigment is a 64-pixel approximation;
                // bound repeated wet-dab work for large brush tips.
                options.sampledLoad = options.solidLoad ? QImage()
                    : load.scaled(std::min(size, 64), std::min(size, 64),
                                  Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
                mixer_->set(options);
            }
            return true;
        }
        const MixerOptions o = mixer_->get();
        // The bar has no Mode or Opacity, so a stroke is Normal at 100 % rather
        // than inheriting what the Brush last set on the shared options.
        {
            pictura::ScopedTimer beginTimer("cxx_begin_mixer_brush (call)");
            stroke_.emplace(*v, [&] {
                return begin_mixer_brush(*v, o.reservoir.rgba(), o.sampledLoad, paintTip(*paint_),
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
        ctx.setDragging(true);
        ctx.setDragCommitted(false);
        {
            pictura::ScopedTimer t("cxx_paint_dab (call)");
            stroke_->dab(imagePos.x(), imagePos.y(), ctx.pressure(), ctx.tiltX(), ctx.tiltY(),
                         ctx.pointerRotation(), ctx.stylusWheel());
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
    }

    void onRelease(ToolServices& ctx, const QPointF&, Qt::KeyboardModifiers) override
    {
        if (!ctx.dragging()) {
            return;
        }
        ctx.setDragging(false);
        PictureView* v = ctx.view();
        if (!v || !stroke_) {
            return;
        }
        const QColor carried = QColor::fromRgba(mixer_reservoir(*v));
        const QImage carriedLoad = mixer_sampled_load(*v);
        {
            pictura::ScopedTimer t("cxx_end_paint (call)");
            stroke_->finish();
            stroke_.reset();
        }
        // Clean wins over Load when both are on: a cleaned brush is not then
        // reloaded.
        const MixerOptions o = mixer_->get();
        if (o.cleanAfterStroke) {
            setReservoir(QColor(Qt::transparent));
        } else if (o.loadAfterStroke) {
            setReservoir(ctx.foreground());
        } else {
            MixerOptions options = mixer_->get();
            options.reservoir = carried;
            options.sampledLoad = carriedLoad;
            mixer_->set(options);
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
    void setReservoir(const QColor& color)
    {
        MixerOptions options = mixer_->get();
        options.reservoir = color;
        options.sampledLoad = QImage();
        mixer_->set(options);
    }

    std::optional<paint_api::Stroke> stroke_;
    std::shared_ptr<PaintOptions> paint_;
    std::shared_ptr<MixerGroup> mixer_;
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
