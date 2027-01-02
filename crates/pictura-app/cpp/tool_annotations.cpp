#include "tool_handler.h"
#include "tools.h"

#include "image_view.h"

#include "api/paint_bridge.h"

#include <QtCore/QObject>

#include <memory>

namespace pictura {

namespace {

constexpr int kSampler = 0;
constexpr int kNote = 1;

// Color Sampler and Note: click to place a marker, drag one to move it (one
// state on release), Alt-click or drag it off the canvas to delete it. A note
// click also makes that note current, which opens it in the Notes panel.
// Ported from photorust's CanvasView::annotationPress / annotationDrag.
class MarkerToolHandler : public ToolHandler {
public:
    explicit MarkerToolHandler(int kind)
        : kind_(kind)
    {
    }

    void onActivate(ToolServices& ctx) override { ctx_ = &ctx; }

    void onDeactivate(ToolServices&) override
    {
        dragged_ = -1;
        ctx_ = nullptr;
    }

    bool onPress(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers mods) override
    {
        PictureView* v = ctx.view();
        ctx_ = &ctx;
        dragged_ = -1;
        if (!v || !v->has_document()) {
            return true;
        }
        const double zoom = ctx.canvas() ? ctx.canvas()->zoom() : 1.0;
        // Eight screen pixels, so the grab area keeps its size at any zoom.
        // A sampler is drawn at the middle of its pixel, so grab it from there.
        const QPointF grab = kind_ == kSampler ? imagePos - QPointF(0.5, 0.5) : imagePos;
        const int hit = marker_near(*v, kind_, grab.x(), grab.y(), 8.0 / qMax(zoom, 1e-6));
        const bool alt = mods.testFlag(Qt::AltModifier);
        if (hit >= 0 && alt) {
            remove_marker(*v, kind_, hit);
            return true;
        }
        if (hit >= 0) {
            dragged_ = hit;
        } else if (!alt) {
            const QPoint at = markerPosition(imagePos);
            dragged_ = add_marker(*v, kind_, at.x(), at.y());
            if (dragged_ < 0) {
                ctx.refused(QObject::tr("Color Sampler: all four samplers are placed."));
                return true;
            }
        }
        if (kind_ == kNote && dragged_ >= 0) {
            ctx.setCurrentNote(dragged_);
        }
        const ::rust::Vec<std::int32_t> p = dragged_ >= 0 ? marker_at(*v, kind_, dragged_)
                                                           : ::rust::Vec<std::int32_t>();
        start_ = p.size() == 2 ? QPoint(p[0], p[1]) : QPoint();
        return true;
    }

    void onMove(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        PictureView* v = ctx.view();
        if (dragged_ < 0 || !v) {
            return;
        }
        const QPoint at = markerPosition(imagePos);
        move_marker(*v, kind_, dragged_, at.x(), at.y(), false);
        ctx.refreshAnnotations();
    }

    void onRelease(ToolServices& ctx, const QPointF& imagePos, Qt::KeyboardModifiers) override
    {
        PictureView* v = ctx.view();
        const int index = dragged_;
        dragged_ = -1;
        if (index < 0 || !v) {
            return;
        }
        const QPoint end = markerPosition(imagePos);
        if (end == start_) {
            return;
        }
        // CS6 deletes a marker dragged out of the image.
        if (end.x() < 0 || end.y() < 0 || end.x() >= v->document_width()
            || end.y() >= v->document_height()) {
            remove_marker(*v, kind_, index);
            return;
        }
        move_marker(*v, kind_, index, end.x(), end.y(), true);
        ctx.refreshAnnotations();
    }

    bool clearAnnotations() override
    {
        PictureView* v = ctx_ ? ctx_->view() : nullptr;
        if (!v) {
            return false;
        }
        if (kind_ == kNote) {
            ctx_->setCurrentNote(-1);
        }
        return clear_markers(*v, kind_);
    }

private:
    // A sampler reads a pixel; a note is a point, drawn centred on the nearest
    // grid corner.
    QPoint markerPosition(const QPointF& imagePos) const
    {
        return kind_ == kSampler ? pixelAt(imagePos)
                                 : QPoint(qRound(imagePos.x()), qRound(imagePos.y()));
    }

    const int kind_;
    int dragged_ = -1;
    QPoint start_;
    ToolServices* ctx_ = nullptr;
};

} // namespace

std::unique_ptr<ToolHandler> makeColorSamplerToolHandler()
{
    return std::make_unique<MarkerToolHandler>(kSampler);
}

std::unique_ptr<ToolHandler> makeNoteToolHandler()
{
    return std::make_unique<MarkerToolHandler>(kNote);
}

// Color samplers, notes, and Count marks are shown with every tool, as CS6's
// Extras are.
void ToolController::refreshAnnotations()
{
    if (!canvas_) {
        return;
    }
    PictureView* v = view();
    QList<QPointF> lists[2];
    for (int kind = 0; kind < 2; ++kind) {
        const int count = v && v->has_document() ? marker_count(*v, kind) : 0;
        for (int i = 0; i < count; ++i) {
            const ::rust::Vec<std::int32_t> p = marker_at(*v, kind, i);
            if (p.size() == 2) {
                lists[kind].append(QPointF(p[0], p[1]));
            }
        }
    }
    // Undo can remove the current note.
    if (currentNote_ >= lists[1].size()) {
        setCurrentNote(-1);
    }
    canvas_->setAnnotationOverlay(lists[0], lists[1], currentNote_);
    emit annotationsChanged();

    // Count marks, flattened from the visible groups.
    QList<ImageView::CountOverlayMark> counts;
    if (v && v->has_document()) {
        const int groups = count_group_count(*v);
        for (int g = 0; g < groups; ++g) {
            if (!count_group_visible(*v, g)) {
                continue;
            }
            const QColor color(QRgb(count_group_color(*v, g)));
            const int markerSize = count_group_marker_size(*v, g);
            const int labelSize = count_group_label_size(*v, g);
            const int total = count_group_total(*v, g);
            for (int i = 0; i < total; ++i) {
                const ::rust::Vec<std::int32_t> p = count_group_mark_at(*v, g, i);
                if (p.size() == 2) {
                    counts.append({QPointF(p[0], p[1]), i + 1, color, markerSize, labelSize});
                }
            }
        }
    }
    canvas_->setCountOverlay(counts);
    refreshGuides();
}

void ToolController::setCurrentNote(int index)
{
    if (currentNote_ == index) {
        return;
    }
    currentNote_ = index;
    refreshAnnotations();
    emit noteActivated(index);
}

bool ToolController::clearAnnotations()
{
    ToolHandler* h = registry_.forTool(active_);
    return h && h->clearAnnotations();
}

} // namespace pictura
