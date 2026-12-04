#include "tools.h"

#include "api/paint_bridge.h"
#include "hud_color_picker.h"
#include "image_view.h"
#include "image_view_compare.h"

namespace pictura {

ToolController::~ToolController()
{
    unbindHudColorPicker();
}

void ToolController::bindHudColorPicker()
{
    hudColorPicker_ = new HudColorPicker(*canvas_, *this);
}

void ToolController::unbindHudColorPicker()
{
    delete hudColorPicker_.data();
}

void ToolController::cancelHudColorPicker()
{
    if (hudColorPicker_) {
        hudColorPicker_->cancel();
    }
}

bool ToolController::hudColorPickerAvailable() const
{
    const bool paintingTool = isBrushTool(active_) || active_ == ToolId::PaintBucket
        || active_ == ToolId::Gradient;
    PictureView* document = view();
    return paintingTool && canvas_ && document && document == boundView_
        && document->has_document() && !document->is_painting()
        && !dragging_ && !canvas_->isPanning() && !canvas_->quickCompare()->active()
        && !transformSessionActive() && !puppetWarpActive() && !temporarySampling_
        && !canvasBrush_ && !canvasSampler_;
}

QColor ToolController::sampleHudColor(const QPointF& point) const
{
    PictureView* document = view();
    if (!document || document != boundView_) {
        return {};
    }
    const int x = qRound(point.x());
    const int y = qRound(point.y());
    if (x < 0 || y < 0 || x >= document->document_width() || y >= document->document_height()) {
        return {};
    }
    const auto options = eyedropper_->get();
    const quint32 color = sample_argb_scoped(*document, x, y, options.sampleSize, options.scope);
    return color != 0 ? QColor::fromRgb(color) : QColor();
}

} // namespace pictura
